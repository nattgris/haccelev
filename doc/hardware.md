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
current per phase is about 230/400 of the output current.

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

LT–L2 is 230 V. The car side therefore gets:

- **car L = LT**, at roughly 120 V to PE (assuming a 230/400 ratio:
  L2 + 0.575·(L1 − L2) ≈ 119 V at −45°)
- **car N = L2**, a supply phase at 230 V to PE

Neither conductor on the car side is near earth potential, so both are live.
Both are switched by the output relays.

### Input soft-start (inrush limiting)

- L1 is **permanently** connected to the transformer through a T2A fuse and a
  33 Ω 10 W resistor. The transformer is always energized whenever mains is
  present.
- A contactor with two contacts in parallel bypasses the resistor. Its AC
  coil is driven by a stand-alone delay circuit across LT–L2:
  - Capacitive dropper from LT (330 in series, a capacitor with 2×120k bleed
    resistors across it), then a bridge rectifier, a zener, and 47 µF 25 V.
  - 560 Ω feeds the LED of a MOC3083 zero-cross optotriac. The LED current is
    switched by a PDTA124 digital transistor, which is turned on via 1k from
    an RC delay (47k + electrolytic capacitor). The notes say PDTA124 (PNP),
    but the circuit reads more naturally with an NPN PDTC124 (*unverified*).
  - The optotriac switches the contactor coil across LT–L2.
- The bypass closes a short delay after the output voltage has come up.
  **The MCU neither controls nor monitors this contactor.** If the bypass
  failed to close, load current would flow through the 33 Ω resistor until
  the T2A fuse blows.

### Output relays

- Two 12 V relays, each with a flyback diode, driven together by one
  transistor (MOSFET or BJT) from the `Relay` signal through 1k:
  - LT → Lline (car L), via the current transformer for the meter
  - L2 → Nline (car N)
- **There is no feedback from the relay contacts.** Lline and Nline most
  likely run straight from the power board to the car connector, so the logic
  board has no connection to the car side of the relays (*unverified*: check
  whether the meter reads 230 V with the relays open). In that case welded
  relays cannot be detected without a hardware change.

### 12 V PSU

An AC/DC module across LT–L2 provides `P12V`. Its 0 V output is logic ground,
and **logic ground is connected to PE**. The control pilot is referenced to
PE as well.

### Fan

`P12V` → fan motor (flyback diode across it) → transistor (marked "BG W45",
possibly a BJT) → ground. The base or gate is driven from `FAN` through 680 Ω.

### Power board ↔ logic board connector

LT, (unused), L2, (unused), P12V, Relay, FAN, CP, PP (*unverified* whether
connected), and GND/PE.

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
  software, and it draws no-load losses permanently.

## Logic board

MCU: STM32F107VC, 25 MHz HSE, 32.768 kHz LSE, running at 72 MHz.

### Pin map

| Pin       | Function           | Notes                                                    |
|-----------|--------------------|----------------------------------------------------------|
| PA0       | CP_OUT             | TIM2_CH1, 1 kHz center-aligned PWM                       |
| PC0       | CP_IN              | ADC1 IN10 (injected, TIM2 TRGO at top and bottom)        |
| PC2       | TEMP (DP8)         | ADC1 IN12, probably an LM60 (6.25 mV/°C + 424 mV)        |
| PB0 / PB1 | TOUCH_MEAS_X / _Y  | ADC2 IN8 / IN9                                           |
| PB8 / PB9 | TOUCH_CTRL_X / _Y  | Touch drive                                              |
| PC9       | M90E26_nCS         | SPI3: PC10 SCK, PC11 MISO, PC12 MOSI                     |
| PC8       | M90E26_WarnOut     | Input                                                    |
| PD1       | RELAY              | Output relays                                            |
| PD0       | FAN                | Fan                                                      |
| PE0–PE7   | DISP_DB0–7         | ILI9341, 8080 8-bit parallel                             |
| PE8–PE12, PE15 | DISP_nRESET, BACKLIGHT, nRD, nWR, DnC, nCS |                         |
| PA4       | DAC1               | Used by the original firmware; purpose unknown           |
| PA2 / PA3 | USART2 TX / RX     | Unknown use                                              |
| PB6 / PB7 | I2C1 SCL / SDA     | Unknown device (see `startup_i2c.txt`)                   |
| PA9, PA11, PA12 | USB OTG FS   |                                                          |
| PB5, PD8, PD14 | outputs       | Driven by the original firmware; purpose unknown         |
| PB10, PD13 | inputs            | Read by the original firmware; purpose unknown           |

### Energy meter

Atmel M90E26 on SPI3. Current is measured on Lline with a current transformer.
Voltage is probably measured on LT–L2, before the relays (*unverified*). The
datasheets in this directory suggest that the meter runs from a non-isolated
LinkSwitch-TN supply, with the SPI passing through an Si86xx digital isolator
(*unverified*). The firmware uses the calibration constants recovered from the
original firmware (`src/meter.c`).

### Control pilot

PWM output from TIM2_CH1, generating ±12 V on CP. The ICL7662 (negative
supply) and DG417/DG419 (analog switch) datasheets suggest how ±12 V is
produced (*unverified*). The sensed CP voltage is sampled in the middle of the
high and low halves of the PWM period.
