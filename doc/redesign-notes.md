# Redesign notes

Lessons from reverse-engineering the Accelev 2 (see `hardware.md`), collected
for a possible new board. The first section is the one modification that is
practical on the existing boards; the rest is for a new design with components
chosen for the purpose.

## Mod for the existing boards: MCU control of the soft-start bypass

Today the bypass contactor across the 33 Ω 10 W soft-start resistor is closed
by a stand-alone delay circuit: a capacitive dropper drives the MOC3083 LED
through an RC delay. The MCU neither controls nor sees it.

### Change

Reuse the existing LED drive (560 Ω, BCX56, 1k base resistor), but power it
from the logic side instead of the dropper:

1. **Lift or remove the bridge rectifier.** This disconnects the DC network
   from mains. The dropper capacitor and its bleed resistors can stay; they
   then only connect to the empty bridge pads.
2. **Remove the 47k and the electrolytic capacitor** of the RC delay.
   Otherwise the 47k from DC+ keeps the transistor permanently on, and the
   capacitor slows down MCU control.
3. **Check the zener voltage.** Remove the zener if it is below about 13 V;
   otherwise it would load P12V. The 47 µF 25 V capacitor can stay.
4. **Connect DC+ to P12V and DC− to logic ground (PE).** LED current is then
   about (12 − 1.2 − 0.2) V / 560 Ω ≈ 19 mA. That is well above the
   MOC3083's 5 mA trigger current and below its LED limit.
5. **Wire the PP line** from the board connector to the free end of the 1k
   base resistor. PP is unconnected on both boards, so on the logic board it
   has to be wired to a free MCU output. From 3.3 V through 1k, the base current is about
   2.6 mA, which is plenty for 19 mA collector current.
6. **Add a base–emitter pull-down** (for example 10k), so that the bypass
   stays open while the MCU is in reset, in the ROM bootloader, with the pin
   not yet configured, or with the cable disconnected.

The triac side, in series with the contactor coil across LT–L2, stays as it
is. The MOC3083 then isolates logic from mains as intended; today its LED
sits on the mains-referenced dropper supply.

**Check the creepage and clearance** between the reused network and the
copper that remains at mains potential: the bridge pads, the dropper and the
triac side of the MOC3083. That network was laid out as part of a mains
circuit, so its spacing to other mains copper may not be enough for a
circuit that is now connected to the logic. Cut tracks or add slots where
needed.

### Firmware rules

- **Startup:** works as before. The transformer comes up through the resistor
  and powers the 12 V PSU, and the MCU boots.
- **Close the bypass only while charging.** The idle current through the
  33 Ω resistor dissipates only about 0.1 W or less (see the transformer
  measurements in `hardware.md`), so the bypass can stay open at idle. Close
  it just before closing the output relays, and open it after they have
  released. This also saves the Finder coil's consumption at idle.
- **Checks before closing the bypass:** temperature, a plausible input voltage
  (for example rejecting a 230 V three-phase IT supply), and a self-test of
  the logic.
- **Never open the bypass while the output relays are closed.** The car's
  current would then flow through the 33 Ω resistor and blow the T2A fuse.
  Open the relays first, then the bypass. The one exception is deliberately
  blowing the fuse as a last-resort disconnect, for example after a suspected
  relay weld. Check the fuse's time–current curve first.
- **Reset while charging:** the output relays and the bypass drop out
  together. The resistor sees the car's load only for the relays' release
  time. Verify this.

### To measure first

- **A free MCU output on the logic board** that can be wired to PP.
- **Done:** the transformer's no-load current. It is low enough that the
  33 Ω resistor can carry it continuously (see `hardware.md`).

## New design

### Problems with the current design

| Problem | Consequence |
|---------|-------------|
| Autotransformer, with the car's N connected to supply phase L2 | Both car conductors are live relative to PE (L ≈ 125 V, N ≈ 230 V). This is a non-standard supply for the car, and leakage through the car's Y-capacitors is higher |
| Transformer permanently energized | Constant no-load loss of about 5–7 W (minor), and the car side is only separated by the output relays |
| Soft-start bypass is autonomous | No MCU control or feedback, and no checks before power-up |
| No RCD or 6 mA DC detection | An external Type B RCD is needed |
| No feedback from the relay contacts | A welded relay cannot be detected |
| Both output relays driven by one transistor | A single driver fault affects both poles, so they are not independent |
| Meter voltage measured before the relays | It cannot be used to check the relays |
| Temperature sensor location unknown, one sensor | Transformer hot spots may go unseen |
| PE check, RCD and WiFi only as options | Safety depends on which variant you have |

### Requirements

**Power topology**

- Feed the logic, the meter and the PSU from L1–N, so they are independent
  of the transformer. This requires a 5-pin CEE input (3P+N+PE).
- Energize the transformer only while charging. Switch it with an **input
  contactor that breaks both L1 and L2**. Breaking L1 alone leaves the whole
  winding at L2 potential, which is 230 V to PE.
  The main reason is safety: a second disconnect stage, and a dead car side
  at idle. The saving in no-load loss is minor, about 5–7 W.
- Pre-charge stage for transformer inrush: a small relay plus a resistor,
  then the main contactor, all controlled by the MCU. Avoid relying on
  zero-cross switching, which is the worst case for transformer inrush.
- With this, the car side has two independent disconnect stages in series:
  the input contactor and the output relays.
- Preferably use an **isolating transformer** with the secondary N bonded to
  PE (a TN system on the car side). It is larger, heavier and less efficient
  than an autotransformer of the same throughput, so weigh this against the
  autotransformer with the protections below.

**Protection**

- Built-in residual current monitoring: a 6 mA DC detector (RDC-DD, for
  example per IEC 62955) on the car side, with a self-test. Plan the external
  RCD type around it.
- Weld detection: sense the voltage on the car side of the output relays
  (L–PE and N–PE), and on the transformer side of the input contactor, using
  opto or isolated inputs.
- Independent drivers for each relay and the contactor, with read-back where
  possible.
- PE check (as in the original optional module).
- Temperature sensors on the transformer winding or core, and on the board.
  Optionally a thermal cutoff on the transformer, wired in hardware into the
  contactor coil circuit.
- Hardware watchdog, and safe defaults for every output while in reset or in
  the bootloader: all relays open.
- Current measurement independent of the meter for overcurrent tripping, or
  at least a meter with a known-good self-check.

**Control pilot**

- Generate ±12 V and sample the pilot synchronized to the PWM (as the current
  firmware does with TIM2 and the injected ADC).
- Enough headroom and resolution on the negative side for the diode check.
- Read PP if a detachable cable or connector is used.

**Metering**

- Measure the voltage on the car side of the output relays, or measure both
  sides.
- Measure current on both L and N if the meter supports it, as a rough
  plausibility check alongside the RCD.

**Other**

- A boot mode pin controlled by the MCU (as PB5/BOOT0 with an RC hold
  today) for USB DFU, plus SWD access. Pull BOOT1 (PB2) down: today it is
  left floating.
- An I2C EEPROM, or flash emulation, for serial number, settings and
  calibration.
- Optional: a header for a WiFi module (UART), as in the original WiFi kit.
