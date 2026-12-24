# 4-Channel Relay (RLAY)

Four relay channels and four analog inputs on one slice. Each channel
is an Omron G5Q-1 SPDT relay with a 5 VDC coil, driven by a low-side
N-channel MOSFET from the Nano. The relay's own coil-to-contact
insulation is the barrier between mains and the rest of the board;
nothing else on the board is isolated. The bus E-stop cuts every coil
in hardware.

**Board:** S, 70 × 100 mm · **MCU:** Arduino Nano, socketed ·
**Generation:** G3 · details in [`slice.yaml`](slice.yaml)

**Site:** [schematic, board renders, fab outputs and case](https://feastorg.github.io/hardware/Slice_RLAY/)

**Safety:** J3–J6 switch up to 250 VAC, 5 A per channel on NO and 3 A
on NC (resistive); read [the warnings](#warnings) before wiring.

## Connections

Mains wiring enters J3–J6 on the right-hand (front) edge. The analog
inputs J2 face the same edge, set back below J6. J7 is on the bottom
side.

| Ref | Label on the board | What it carries |
| --- | --- | --- |
| J3 | Relay 1: NC / NO / IN | pin 1 IN (common), pin 2 NO, pin 3 NC |
| J4 | Relay 2: NC / NO / IN | as J3, relay 2 |
| J5 | Relay 3: NC / NO / IN | as J3, relay 3 |
| J6 | Relay 4: NC / NO / IN | as J3, relay 4 |
| J2 | IN, 1–4 | analog inputs F_1–F_4 on pins 1–4 (SELV only) |
| J7 | 5V BUS, NOT QWIIC (back) | pin 1 GND, pin 2 +5V, pin 3 SDA, pin 4 SCL (JST-SH) |

**A stop closes NC.** An e-stop, or lost power, drops every coil, so each NC
contact closes. Wire anything that must stop to NO.

J7 is a 4-pin JST-SH with the Qwiic pin order, but it is not 3.3 V
Qwiic: its supply pin is +5V and SDA/SCL swing to 5 V. Plug in only
5 V I2C devices, or put a level shifter between J7 and a 3.3 V module.

Each analog input runs F_n -> trimmer RV1-RV4 (10 k, the divider) ->
1 k (R9-R12) -> Nano A0-A3, with a BAT54S at the Nano pin clamping it
to GND and +5V. Set the trimmer so full scale reads below 5 V.

## Nano pin map

| Pin | Net | Purpose |
| --- | --- | --- |
| D2 | ESTOP_SNS | E-stop input, LOW = stop (buffered, see below) |
| D3 | INT | bus interrupt |
| D4 | SYNC | bus sync |
| D5 | LED | WS2812B status LED (D1) |
| D9 / D8 / D7 / D6 | SW1 / SW2 / SW3 / SW4 | relay 1–4 coil driver gates (high = on) |
| A0 / A1 / A2 / A3 | A_IN1 / A_IN2 / A_IN3 / A_IN4 | analog inputs 1–4 |
| A4 / A5 | I2C_DAT / I2C_CLK | bus I2C, also J7 |

## Status

- Built: not yet built. The silkscreen title reads "BREAD Slice /
  4-Channel Relay / SLC_RLAY / G3 r1 11-2026".
- Assembly: snap the JLC panel's rails off and sand the edge before soldering the
  hand parts; a break-off tab sits partly in front of D1.
  Hold J7 while snapping: the other tab sits in front of its mounting pad next
  to pin 4 (SCL).
- Tested: none recorded.
- Known issues: none open. The firmware has not run on a board.

## Use

Firmware: `firmware/rlay_gen1`, a serial sketch that drives the four relays and
reads the four analog inputs. `firmware/rlay_gen2` is empty. Build the sketch with
`pio run` in `firmware/`; `make -C test/host` there runs its host tests, after
`pio pkg install`.

Versions of the sketch from before the pin map was corrected switch the wrong
relays: `SET 1` closed relay 4, `SET 2` closed relay 1, and `SET 3` and `SET 4` did
nothing.

`rlay_gen1` takes one command per line on serial, 115200 baud; `HELP` lists them.
Wait for each reply before the next command, otherwise bytes are lost: the
receive buffer holds 63. When it has been full, the sketch releases all four
relays, prints `ERR: OVERRUN, all relays off`, and drops everything it receives
until the line has been idle for 100 ms. The lost bytes may have been a
`SET 1 OFF`, and what is left can join up into a `SET ... ON` that was never sent.
Released is the state the relays are in at reset and in an e-stop, so a load has to
be safe in it anyway. A load on NC is on whenever its relay is released, so it also
runs during an e-stop: never wire a load there that an e-stop has to stop.

Watchdog: a 250 ms hardware watchdog resets the Nano if the loop hangs. Its pins then
float, which releases all four relays, and they stay off until a new `SET`; `REF` and
`STREAM` go back to their defaults. After each start the sketch prints `READY` and
what reset the Nano, for example `Relays off. Reset: watchdog`; optiboot hides that
from the sketch, and it then usually says `unknown`. Recovery works with the "New
Bootloader" (optiboot) and with no bootloader. With the old one (ATmegaBOOT) the Nano
may keep resetting before it reaches the sketch, until its power is cycled: I read
that in the bootloader's source and have not tested it.

E-stop: the sketch reads D2 on every loop pass, with no internal pull-up, and an
interrupt catches a stop shorter than a pass. The
hardware releases the relays by itself while the line is LOW; the sketch turns all
four off too, so none closes again on release. `SET ... ON` answers `ERR: ESTOP`
until D2 has been HIGH for 25 ms, and each relay then takes a new `SET`. A line begun
before the release does not count: it answers `ERR: STALE, send it again`.

### Ratings

- Contacts: up to 250 VAC (overvoltage category III, pollution
  degree 2). Per channel, resistive load: 5 A at 250 VAC on NO, 3 A
  at 250 VAC on NC (Omron G5Q, Cat. No. J155-E1-14, p.2). Derate for
  inductive and lamp loads per the same datasheet.
- Terminal blocks J3-J6: Phoenix Contact MKDS 1,5/3-5,08 (1715734);
  terminal rating per Phoenix 1715734 datasheet.
- Spacing (rules in `hardware/BREAD_Slice.kicad_dru`, with sources):
  5.6 mm from any contact copper to everything else on the board, the
  board edge and the mounting-hole keep-outs (reinforced); 3.0 mm
  between channels (basic), so the four channels may sit on different
  circuits or legs; 1.5 mm within a channel.
- Contact tracks: each contact path is two 1.5 mm tracks in parallel,
  one on each copper layer, joined at the relay and terminal pins. On
  1 oz outer copper (IPC-2221B, 6.2, Figure 6-4), 5 A at a 10 C rise
  needs 2.77 mm; the 3.0 mm pair carries the 5 A NO current at about
  an 8.7 C rise. One 1.5 mm track alone carries 3.2 A at 10 C, so the
  3 A NC path needs only one layer (8.6 C).
- Channel 4: K4 stands upright beside the Nano, contacts toward K3, so
  its NC and NO paths cross. NC runs on the bottom layer only (one
  1.5 mm track) and NO on the top layer only, 2.8 mm wide (2.6 mm for
  the last 1 mm into J6). At the relay's maximum size its body clears
  the Nano by 5.8 mm and J6 by 5.2 mm.

### Coil drivers and E-stop

- Q1-Q4 (AO3400A) sink each coil (80 mA at 5 V); 180 ohm gate
  resistors R1-R4, 100 k pull-downs R5-R8, flyback diodes D6-D9
  (CD4148WP, 75 V 150 mA switching diode).
- All four coils take their supply (VCOIL) through Q5 (AO3401A), which
  conducts only while the bus E_STOP line (J1.6) is high: E_STOP feeds
  U2 (74LVC1G17 Schmitt buffer) through R13 (1 k), with R14 (100 k)
  pulling it low. U2's output drives Q6 (AO3400A), which pulls Q5's gate
  low against R16 (10 k) to +5V; with U2 low, Q6 and Q5 are off. With
  JP1 open, E_STOP low or unwired turns every coil off, whatever the
  firmware does.
- D2 reads the buffered line (ESTOP_SNS, high = run) through R15. It
  is an input only: do not enable INPUT_PULLUP, and the firmware
  cannot drive the bus line.
- JP1 (BENCH, open by default) pulls the line high through R17 (10 k)
  for use off the loaf; leave it open in a loaf (the silk beside it
  reads OPEN IN LOAF). Closed, it pulls the shared bus E_STOP line up
  through R17 and R13 (11 k), so one bridged slice makes an open bus
  line read high on every slice in the loaf.

### Using a relay channel with a heater

Two BREAD slices drive heaters. Slice_HEAT switches DC heaters with
MOSFETs. Slice_RLHT (G3) switches AC heaters on the board. RLAY and RLHT
are the only slices that carry mains, and both need the printed mains
case variant: a tool-secured cover, strain relief and a warning label.

An RLAY channel fits in series with a heater as the enable and E-stop
disconnect:

    L (fused) -> RLAY IN (COM) -> RLAY NO -> heater switch -> heater -> N

- Use the NO contact (5 A at 250 VAC). For a heater above 5 A, let the
  RLAY contact switch the coil of a contactor rated for the heater.
- The heater switch (an RLHT channel or an external SSR) switches the
  heater under PID. The RLAY contact opens the line when the bus
  E-stop drops or the firmware releases the channel, and it is the
  disconnect that still works if the heater switch fails short.
- Switch the line (L), not neutral, and fuse it ahead of the relay.
- Close the RLAY channel before the heater switch starts and open it
  only after it has stopped, so the relay makes and breaks no load
  current in normal use.
- Give every heater its own thermal cutoff in its power path, and use
  ungrounded-junction thermocouples on a mains heater.

### Warnings

- Mains: J3-J6 can carry 250 VAC. Wire them with power off, inside an
  enclosure, with ferrules, and keep mains wiring away from J2 and the
  bus side of the board.
- J2 is SELV only. Never connect it to mains.
- Mounting screws H3 and H4 sit next to the mains area: use the
  standard slice hardware, and nothing larger than the 5 mm keep-out.

---

<div align="center">
  <p>
    <img src="https://img.shields.io/badge/Developed_by-UWO--FAST-orange" alt="Developed by UWO-FAST">
    <img src="https://img.shields.io/badge/Powered_by-Open_Source-blue" alt="Powered by Open Source">
  </p>
</div>
