# Accelev 2 hardware description

Reverse-engineered description of the Accelev 2 EVSE hardware. Sources: the
hand-drawn power section schematic (`power-board-schematic.jpg`), the display
and touch notes (`display-touch-notes.jpg`), the CubeMX project
(`lib/cube/accelev.ioc`), and the datasheets in this directory. Items marked
*unverified* are inferred and still need checking on the hardware.

## Overview

The unit charges an EV with single-phase 230 V from a two-phase 400 V supply
(L1 + L2, no neutral), using a large autotransformer. Single-phase charging
current can then exceed what the supply fuses allow per phase: the input
current per phase is about 0.62 times the output current (the measured tap
ratio, see below).

The electronics are split into two boards:

- **Power board:** input soft-start, the autotransformer connections, the 12 V
  PSU, the output relays and the fan driver.
- **Logic board:** STM32F107VC MCU, M90E26 energy meter, control pilot
  circuit, temperature sensor, and the 2.8" TFT display with resistive touch.

## Power path

```
              T2A    33 Ω 10 W
        +----[===]----[===]----+
        |                      |
L1 in --+--- bypass contactor -+-- L1out --> orange (winding top)
                                             |
                                             red (tap) ---> LT --[relay]--[CT]--> car L ("Lline")
                                             |
L2 in ---------------------------------------+ black (winding bottom)
                                             +-----> L2 --[relay]--> car N ("Nline")
```

### Autotransformer

The transformer has a single winding with a tap, so it is an
**autotransformer and gives no galvanic isolation**. Winding colors (Swedish
in the notes):

| Lead   | Color          | Connection                                   |
|--------|----------------|----------------------------------------------|
| Top    | orange (`or`)  | L1out, which is L1 after the soft-start stage |
| Tap    | red (`rö`)     | LT, the 230 V output                          |
| Bottom | black (`sv`)   | L2, direct                                    |

LT–L2 is nominally 230 V. The car side therefore gets:

- **car L = LT**, at roughly 125 V to PE: L2 + 0.622·(L1 − L2) with 232 V
  phase voltage
- **car N = L2**, a supply phase at 230 V to PE

Neither conductor on the car side is near earth potential, so both are live.
Both are switched by the output relays.

#### Measurements (bare transformer, outside the circuit)

The tap section (red–black) was fed with 244 V from a 230 V isolation
transformer. This gives rated flux without access to 400 V.

| Quantity | Value |
|----------|-------|
| Voltage across the full winding (orange–black) | 392 V |
| Tap ratio | 244 / 392 ≈ **0.622** (not the nominal 230/400 = 0.575) |
| No-load current into the tap | 22.5 mA (cheap multimeter, true RMS doubtful) |
| No-load power | 7 W (old plug-in wattmeter, single-digit resolution) |

The two readings disagree: 22.5 mA × 244 V = 5.5 VA, which is less than
7 W. The magnetising current is very peaky, and a meter that is not truly
true-RMS reads it low. Old plug-in wattmeters are also inaccurate at a few
watts. Best estimate:

- **No-load loss:** about 5–7 W, roughly 50–60 kWh per year with the
  transformer permanently energized.
- **No-load current:** probably 30–60 mA on the tap side. Referred to the
  400 V side, multiply by 0.622: about 20–40 mA.

Consequences:

- **No-load output voltage:** with a supply a few volts above 400 V, the
  no-load output is about 250–252 V. That is right at the 253 V upper limit
  of the 230 V +10 % range, and at the original firmware's 252 V
  overvoltage limit. Under load it drops because of winding resistance and
  supply impedance; presumably the higher ratio was chosen to compensate.
  Overvoltage checks must allow for this.
- **The soft-start resistor can stay in circuit at idle.** Even a pessimistic
  100 mA on the tap side means 62 mA on the 400 V side, so
  0.062² × 33 Ω ≈ 0.13 W in the 33 Ω 10 W resistor.
- At 405 V instead of 392 V the core runs about 3 % above the measured flux,
  so I₀ is a few per cent higher. This does not change the conclusions.

### Input soft-start (inrush limiting)

- L1 is **permanently** connected to the transformer through a T2A fuse and a
  33 Ω 10 W resistor. The transformer is always energized whenever mains is
  present.
- A **Finder 66.22.8.230.1300** power relay bypasses the resistor: two
  normally-open contacts rated 30 A each, wired in parallel, with a 230 V AC
  coil. Distributors list it as 2 NO (DPST-NO), 30 A, 440 V AC. The coil is
  driven by a stand-alone delay circuit across LT–L2:
  - Capacitive dropper from LT (330 in series, a capacitor with 2×120k bleed
    resistors across it), then a bridge rectifier, a zener, and 47 µF 25 V.
  - 560 Ω feeds the LED of a MOC3083 zero-cross optotriac. A BCX56 NPN
    transistor (SOT-89, marked "BH", confirmed NPN by diode test) switches the
    LED current on the low side. Its base is driven through 1k from an RC
    delay: 47k from DC+ charging an electrolytic capacitor to DC−. (The
    hand-drawn notes say PDTA124; that is wrong.)
  - The optotriac switches the contactor coil across LT–L2.
- The bypass closes a short delay after the output voltage has come up.
  **The MCU neither controls nor monitors this contactor.** If the bypass
  failed to close, load current would flow through the 33 Ω resistor until
  the T2A fuse blows.

### Output relays

- Two **Relpol R40N-3021-85-1012** relays: 1 NO, 12 V DC coil, 40 A
  (distributor data: 40 A / 240 V AC). Each has a flyback diode, and both are
  driven together by one transistor (MOSFET or BJT) from the `Relay` signal
  through 1k:
  - LT → Lline (car L), via the current transformer for the meter
  - L2 → Nline (car N)
- **There is no feedback from the relay contacts.** Lline and Nline run
  straight from the power board to the car connector, and the logic board has
  no connection to the car side of the relays (verified). Welded relays
  cannot be detected without a hardware change.

### 12 V PSU

A **Mean Well IRM-15-12** (12 V, 1.25 A, 15 W, encapsulated, isolated)
across LT–L2 provides `P12V`. Series data: no-load consumption under 0.1 W,
leakage current under 0.75 mA. Its 0 V output is logic ground,
and **logic ground is connected to PE**. The control pilot is referenced to
PE as well.

### Fan

`P12V` → fan motor (flyback diode across it) → transistor (marked "BG W45",
possibly a BJT) → ground. The base or gate is driven from `FAN` through 680 Ω.

### Power board ↔ logic board connector

LT, (no pin), L2, (no pin), P12V, Relay, FAN, CP, PP, and GND/PE.

- The empty positions next to LT and L2 are probably there for creepage and
  clearance between the mains conductors.
- PP is not connected to any component on either board. On the power board
  it goes to an empty hole next to the CP/FAN connector, so a 4-pin terminal
  would fit there; that is presumably why it was marked PP. It is a free
  signal between the boards, for example for driving the MOC3083 from the MCU
  (see `redesign-notes.md`). On the logic board it still has to be wired to a
  free MCU pin.

### Car cable

The cable is "semi-tethered": it is not a Type 1/Type 2 socket, but it can be
detached or replaced through a custom connector. There is a PP line on the
connector, but the cable rating was probably a fixed value in the original
firmware rather than read from a PP resistor.

## Protection and safety notes

- **No RCD or DC leakage detection on board.** An external RCD is required.
- **External RCD placement:** because the transformer is an autotransformer,
  its windings conduct DC, and the only conductors back to the source are L1
  and L2. A car-side earth fault, AC or DC, returns through PE to the supply
  star point and shows up as an L1/L2 current imbalance. So a **Type B RCD on
  L1 + L2 upstream of the charger** should detect both AC and DC faults. This
  reasoning would not hold for an isolating transformer. To be confirmed by an
  electrician.
- **Car N at phase potential:** the car's N conductor is 230 V to PE. A car
  that checks the N–PE voltage might refuse to charge.
- The transformer is always energized: there is no way to disconnect it from
  software, and it draws its no-load loss (about 5–7 W) permanently.

## Logic board

MCU: STM32F107VC, 25 MHz HSE, 32.768 kHz LSE, running at 72 MHz.

### Pin map

| Pin       | Function           | Notes                                                    |
|-----------|--------------------|----------------------------------------------------------|
| PA0       | CP_OUT             | TIM2_CH1, 1 kHz center-aligned PWM                       |
| PC0       | CP_IN              | ADC1 IN10 (injected, TIM2 TRGO at top and bottom)        |
| PC2       | TEMP (DP8)         | ADC1 IN12, probably an LM60 (6.25 mV/°C + 424 mV), see below |
| PB0 / PB1 | TOUCH_MEAS_X / _Y  | ADC2 IN8 / IN9                                           |
| PB8 / PB9 | TOUCH_CTRL_X / _Y  | Touch drive                                              |
| PC9       | M90E26_nCS         | SPI3: PC10 SCK, PC11 MISO, PC12 MOSI                     |
| PC8       | M90E26_WarnOut     | Input                                                    |
| PD1       | RELAY              | Output relays                                            |
| PD0       | FAN                | Fan                                                      |
| PE0–PE7   | DISP_DB0–7         | ILI9341, 8080 8-bit parallel                             |
| PE8–PE12, PE15 | DISP_nRESET, BACKLIGHT, nRD, nWR, DnC, nCS |                         |
| PA4       | DAC1               | Fan speed in the original firmware, together with PD0    |
| PA2 / PA3 | USART2 TX / RX     | WiFi module connector pins 2 / 3, see below              |
| PB6 / PB7 | I2C1 SCL / SDA     | 24Cxx EEPROM at 0x50 (see `startup_i2c.txt`)             |
| PA9, PA11, PA12 | USB OTG FS   |                                                          |
| PB5       | BOOT0_CTRL         | Drives BOOT0 (pin 94) through an RC network, for ROM USB DFU |
| PD8 / PD9 | output / input     | PE check on the optional protection module               |
| PD14 / PD13 | output / input   | RCD self-test / RCD trip on the optional module          |
| PB10      | input              | High blocks charging; physical meaning unknown           |

### Energy meter

Atmel M90E26 on SPI3. Current is measured on Lline with a current transformer.
Voltage is measured on the transformer side of the relays, since the logic
board has no connection to the car side. The meter runs from a non-isolated
LNK304DN (LinkSwitch-TN) supply. Its SPI passes through an Si8652AB digital
isolator, which has 3 forward and 2 reverse channels: SCLK, MOSI and nCS
going out, MISO and WarnOut coming back (verified). The firmware uses the calibration constants recovered from the
original firmware (`src/meter.c`).

### Temperature sensor

The sensor sits on the logic board, which is mounted a few cm in front of
the top half of the toroidal transformer. It measures the enclosure air near
the transformer, not any component directly:

- The transformer windings run hotter than the reading, and the reading lags
  behind them because of the thermal mass of the core.
- The relays, terminals and cable entry are only covered indirectly, through
  the enclosure temperature.

### Control pilot

PWM output from TIM2_CH1, generating ±12 V on CP. The ICL7662 (presumably
generating the negative supply) and a DG419DY analog switch are part of the CP
circuit (verified); the exact circuit has not been traced. The sensed CP voltage is sampled in the middle of the
high and low halves of the PWM period.

## Original firmware

Findings from static disassembly of the original firmware images: v2.20,
dumped from this board, plus v2.72 and the WiFi/WIFIBT v2.51–v2.62
variants. The images are not in the repo. The pin assignments are the same
in every image. The code was compiled with mikroC PRO for ARM.

### Image layout and update path

- There is no bootloader. The application is linked to run from
  0x08000000, and the DFU files load there. The flash dump has no read or
  write protection.
- To update, the firmware opens the relay, sets PB5 high and resets the MCU
  through AIRCR, so the MCU restarts into ST's built-in USB DFU loader. PB5
  (pin 91) is connected to BOOT0 (pin 94). An RC network to GND holds BOOT0
  high while the reset makes PB5 a floating input, until the boot pins have
  been sampled; afterwards it discharges so that the next reset boots
  normally (verified). This firmware does the same for the `usb_update`
  action ("Enter USB update mode" in Home Assistant), after stopping any
  charge the normal way.
- The ROM bootloader of the F105/F107 listens on USART1 (PA9/PA10), USART2
  on its remapped pins only (PD5/PD6), CAN2 (remapped) and USB DFU (ST
  AN2606/AN2662). It does not use PA2/PA3, so it cannot be reached through
  the WiFi module connector.
- BOOT1 (PB2, pin 37) is pulled to GND by a 100k resistor, through a via
  under the MCU package (verified). The ROM loader needs BOOT1 = 0 together
  with BOOT0 = 1, so entry into the ROM loader is reliable.

### EEPROM (24Cxx on I2C1, address 0x50)

| Address | Contents                                         |
|---------|--------------------------------------------------|
| 0x00–07 | Serial number, shown as "S/N: …". The default in the firmware is `F3610001` |
| 0x0A    | Stored max current, in units of 0.1 A            |
| 0x13    | On/off setting of unknown meaning (see below)    |

Characters in the serial number select hardware options:

- **Character 1** = `A` or `B`: an RCD/PE protection module is fitted.
  This turns on the PE check and the RCD self-test and trip handling. In
  v2.20, `A` and `B` select two variants of the self-test sequence.
- **Character 3**: the model code, which sets the maximum current. `0` =
  24 A, `1` = 32 A, `2` = 16 A, `3` = 32 A, `4` = 15 A (v2.72 adds `5`).
  It also selects which logo is shown.

### Optional protection module

This board does not have the module. The original firmware uses these pins:

- **PE check** (error 06, "PE line fault"): when a charge starts, drive PD8
  high, wait, then read PD9. High means a fault.
- **RCD self-test** (error 07): pulse PD14 and expect PD13 to go high. The
  result is ignored if PB10 is high or there is no mains voltage.
- **RCD trip** (error 08): PD13 going high while charging.

### Original protections and thresholds

| Error | Condition                                                         |
|-------|-------------------------------------------------------------------|
| 01    | Urms > 252 V                                                      |
| 02    | Urms < 180 V                                                      |
| 03    | Current > limit + 1 A. The advertised current is first lowered in 1 A steps; the error trips after about 9 loops |
| 04    | Temperature > 50 °C (70 °C for some model codes in v2.72)         |
| 05    | Temperature < −30 °C                                              |
| 06–08 | PE and RCD, see above                                             |

Every error opens the relay. Other behaviour:

- The fan turns on above about 44 °C or above 2 A of charge current, and
  off below about 41 °C.
- PB10 high prevents charging and is handled like "no mains".
- There is no watchdog, no relay weld detection and no PP reading.

### Original control pilot handling

- The pilot is sampled by software with no synchronisation to the PWM.
  Three matching readings are required, and samples taken during the
  −12 V phase are discarded.
- State A is above about 11 V and state B is 7–11 V. The relay closes
  anywhere from 2 to 7 V, so states C and D are treated the same.
- There is no diode check and no handling of states E or F.
- The relay opens on the next main loop pass after a stop, without first
  waiting for the car to reduce its current.
- When the EEPROM setting at 0x13 is on and the current is below about
  15 A, the relay can close without a valid pilot state (*unverified*
  purpose).

### WiFi module (v2.5x and later)

An optional ESP32 module on USART2. It uses four-character ASCII commands:
`scan`, `conn`, `disc`, `setp`, `sped`, `updt`, `rssi`, `aliv`. The module
forwards these to the vendor's cloud server (`server.evtun.com`). v2.20 has
no UART code.

The connector on the logic board is a 4-pin Molex Mini-SPOX header (2.50 mm
pitch, 5267 series). The mating crimp housing is 5264-04 (50-37-5043) with
5263 terminals (08-70-1039 or 08-70-1040); the USB extension uses the 5-pin
version of the same connector. Pinout (verified by toggling the pins):

| Pin | Signal                         |
|-----|--------------------------------|
| 1   | 3.3 V                          |
| 2   | USART2_TX (PA2), MCU output    |
| 3   | USART2_RX (PA3), MCU input     |
| 4   | GND                            |

The stock module is powered from pin 1. The capacity of the logic board's
3.3 V regulator for an ESP32 (300-400 mA peaks while transmitting) has not
been checked.

This firmware uses the port for the entity link to Home Assistant (see
`link-protocol.md`), at 115200 baud 8N1.
