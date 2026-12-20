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

- Disconnect the MOC3083 LED from the dropper supply. Drive it from P12V
  through a resistor and a small transistor, switched by an MCU output. The
  triac side, in series with the contactor coil across LT–L2, stays as it is.
  The opto then also isolates logic from mains as intended; today its LED sits
  on the mains-referenced dropper supply.
- Route the signal over the unused PP line between the boards. On the logic
  board, connect it to a free MCU pin, if it is not connected already.
- Add a pull-down on the transistor input so that the bypass stays open while
  the MCU is in reset, in the ROM bootloader, or not yet configured.

### Firmware rules

- **Startup:** works as before. The transformer comes up through the resistor
  and powers the 12 V PSU, the MCU boots and runs its checks, then closes the
  bypass.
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

- **The transformer's no-load current I₀:** use a clamp meter on L1 at idle,
  with the bypass closed. Any long period with the bypass open puts I₀
  through the resistor continuously: a hang before the bypass closes, time in
  the bootloader, or idling with the bypass open. The dissipation is
  P = I₀² × 33 Ω, which is 3 W at 0.3 A and 8 W at 0.5 A. A 10 W resistor
  inside a warm enclosure should not run near its rating continuously.
- **The PP line on the logic board:** whether it is already connected to an
  MCU pin, and to which.

## New design

### Problems with the current design

| Problem | Consequence |
|---------|-------------|
| Autotransformer, with the car's N connected to supply phase L2 | Both car conductors are live relative to PE (L ≈ 120 V, N ≈ 230 V). This is a non-standard supply for the car, and leakage through the car's Y-capacitors is higher |
| Transformer permanently energized | Constant no-load losses (probably tens of W), and the car side is only separated by the output relays |
| Soft-start bypass is autonomous | No MCU control or feedback, and no checks before power-up |
| No RCD or 6 mA DC detection | An external Type B RCD is needed |
| No feedback from the relay contacts | A welded relay cannot be detected |
| Both output relays driven by one transistor | A single driver fault affects both poles, so they are not independent |
| Meter voltage measured before the relays (probably) | It cannot be used to check the relays |
| Temperature sensor location unknown, one sensor | Transformer hot spots may go unseen |
| PE check, RCD and WiFi only as options | Safety depends on which variant you have |

### Requirements

**Power topology**

- Feed the logic, the meter and the PSU from L1–N, so they are independent
  of the transformer. This requires a 5-pin CEE input (3P+N+PE).
- Energize the transformer only while charging. Switch it with an **input
  contactor that breaks both L1 and L2**. Breaking L1 alone leaves the whole
  winding at L2 potential, which is 230 V to PE.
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

- A boot mode pin controlled by the MCU (as PB5/BOOT0 today) for USB DFU,
  plus SWD access.
- An I2C EEPROM, or flash emulation, for serial number, settings and
  calibration.
- Optional: a header for a WiFi module (UART), as in the original WiFi kit.
