---
title: "Testing Instructions"
description: "First power-up and first checks for the relay slice."
---

# Testing

The board is not built, so nothing has been measured. Values marked "calculated" are mine.

- **Sketch:** `firmware/rlay_gen1`. It exists, but it has not run on a board.
- **Tools:** a bench supply with a current limit and a second output (up to 24 V and 5 A), a multimeter, an
  oscilloscope, a thermometer, a 1 kΩ and a 100 Ω (3 W) resistor, and a Loaf with an
  [e-stop chain](https://github.com/feastorg/Loaf_x004/blob/main/docs/controller-wiring/index.md#e-stop).
  The chain needs its own 5 V: a Pi, or a third output at 5.0 V, limit 20 mA, minus to the Loaf's GND.
- **No mains:** there is no mains case. Here J3 to J6 get 12 V DC at most, and J2 24 V.
- **"Switch on"** means: 12 V, then USB, then any other supply. **"Switch off"** means: the other supplies,
  USB out, 12 V off, then wait until C6 reads below 1 V. The chain's 5 V may stay on.
- **If something smokes, gets hot, or a relay does not release: the 12 V first, at the supply's output
  switch, then USB.** The 100 Ω in step 13, and the relays and terminals in steps 17 and 18, do get hot. In
  steps 17 and 18 the 3 V supply goes off before the 12 V.

## Before power

1. Take the Nano out of its socket. Look at the board:
   - U1, U2 and Q1 to Q6: no solder bridges. U1's pin 1, at the `*` on the back, is wetted to its pad: with
     that joint open, +5V can rise far above 5 V.
   - D6 to D9, on the back beside the relays' coil pins: the stripe is at the round pin, not the square one.
     Turned round, one shorts +5V when its relay switches on.
   - D1: it shines out over the nearest board edge, and its pin 1 (DIN) is at the end nearer the Nano.
   - JP1 (OPEN IN LOAF) is open, and stays open. Closed, it makes an open e-stop line read as run.
2. Measure resistance, the red lead on the first point:
   - J1 pin 2 (12V) to pin 1 (GND), and the end of C6 nearer J1 (+5V) to its other end (GND): both climb
     while the capacitors charge, and end well above 100 Ω. Near 0 is a short: find it before any power.
   - U1 pin 1 to the +5V end of C6: below 1 Ω. If not: solder it again. A probe can hide an open joint.
   - J3 to J6, each: IN to NC below 1 Ω, IN to NO open. If not: that relay or terminal is soldered badly.
   - J3 to J6, each terminal to GND and to the other three blocks: open. If not: do not use the board.
3. Turn RV1 to RV4 fully clockwise, 12 turns or more: they have no hard stop. The bottom one is input 1.
   Then, to GND: each pin of J2 reads 9 to 11 kΩ, and the end of R9 to R12 (between the trimmers and the
   Nano) nearer the USB edge 0.1 kΩ or less. About 10 kΩ: turn that trimmer the other way.
4. Plug the Nano, still out of the board, into USB, and run `pio run -t upload` and
   `pio device monitor --echo` in `firmware/`. It prints `READY`. `ERR: ESTOP` may come too: D2 is open. If
   there is no `READY`: do not fit this Nano. Either way close the monitor and unplug USB.

## First power

5. Nano out, nothing on J2 to J7, the board not in the Loaf. Lay the board on something that does not
   conduct: its back is bare. Bench supply at 12 V, limit 0.1 A, output off: plus to J1 pin 2 or 9 (12V),
   minus to J1 pin 1, 5 or 10 (GND). Pin 3, beside pin 2, is the bus clock: 12 V must not touch it. Pin 1 is
   the one at the top, by the gear logo. **Check the polarity twice: nothing protects this board from a
   reversed supply.**
6. Output on. The supply shows less than 10 mA (calculated), and C6 reads 4.9 to 5.1 V.
   - If it shows 0.1 A, or C6 reads below 4.9 V or above 5.3 V (D1's limit): output off, back to step 1.
   - From 5.1 to 5.3 V: write it down and go on. U1's sheet gives no limit for so small a load.
7. The e-stop line is open now, so the coils must have no supply. Put the 1 kΩ across the meter's leads, and
   measure VCOIL to GND: below 0.1 V. VCOIL is on the back: of K1's two coil pins, the pair with a diode
   between them, it is the round one, nearer the DANGER text. C6 must still read 5 V against the same GND.
   If VCOIL reads near 5 V, the hardware e-stop does not work: output off, and check JP1, U2, Q6 and Q5. In
   both cases take the resistor off again. Output off, and take the leads off J1.

## USB and 12 V together

8. Fit the Nano, its USB socket at the edge with D1, over the USB outline: turned round, it puts +5V on the
   wrong pin. Seat the board in the Loaf with the Loaf's supply off, no other Slice in it, and the slot
   guide on. Connect the e-stop chain, switch its 5 V on, and press the stop.
   - Oscilloscope tip on +5V (the end of C6 nearer J1), its ground on the other end of C6, with the probe's
     ground spring. That ground is earthed: never put it on +5V or 12 V.
   - Loaf supply 12 V, 0.5 A limit, plug centre positive (measure). **This once** USB in first, then 12 V.
   - The peak on +5V stays under 5.5 V. If not: 12 V off, USB out, and do not go on. Either way switch off
     and take the oscilloscope off.

## Functions

Opening the serial port resets the Nano. All relays then release, and REF goes back to its default.

9. Release the stop, then switch on. The monitor shows `READY` and `Relays off`, and `GET ALL` shows four
   times `OFF`. C6 reads 4.9 to 5.1 V (up to 5.3 V as in step 6; above that, switch off). If `SET 1 OFF`
   gives no `OK`: check the baud rate, 115200.
10. Nothing on J3 to J6. Send `SET 1 ON`. Relay 1 clicks. On J3, IN to NO is below 1 Ω and IN to NC open.
    The other blocks do not change. `SET 1 OFF` turns it back. Repeat with 2 to 4 on J4 to J6.
    - The wrong relay clicks: the Nano has an old sketch. Switch off, take the Nano out, and repeat step 4.
    - `ERR: ESTOP`: check the chain. `OK` but no click: VCOIL, without the resistor, should read +5V.
11. All four ON. The Loaf's supply shows about 0.15 A more than before (calculated). VCOIL is within 0.1 V
    of +5V, and +5V is still 4.9 V or more.
    - If not: switch off, and check Q5 and U1.
    - Then press the Nano's reset button: all relays open, and stay open after `READY`. If one stays closed
      or closes again: switch off, and do not use this sketch.
12. The inputs, one at a time. Switch off first. Check that the trimmer is fully clockwise. A 24 V supply,
    limit 20 mA: minus to the minus of the Loaf's supply, plus to J2 pin 1 (the end marked 1).
    - Switch on, the 24 V last. Measure +5V and send it, for example `REF 5.02`, again after every
      switch-on. `READ 1` shows 0.00 to 0.30 V.
    - Turn RV1 anticlockwise until the end of R9 nearer the USB edge reads 4.5 V. `READ 1` agrees within 0.1
      V, and `READ ALL` shows inputs 2 to 4 near 0. Set the supply to 12 V: 2.25 V, again within 0.1 V. If
      the reading does not follow: switch off, and check the trimmer, resistor and diode.
    - Turn the trimmer fully clockwise again, then switch off. Repeat at 24 V for pins 2 to 4. Then take the
      wires off J2.
13. A small load. Switch off. Set the second supply back from 24 V to 12 V, limit 0.3 A, before you connect
    it: plus to J3 IN, J3 NO to the 100 Ω, and the 100 Ω to minus. Switch on. Relay 1 OFF: 0 A. `SET 1 ON`:
    0.11 to 0.13 A (calculated). `SET 1 OFF`: 0 A. If not: check the wiring at IN and NO. Leave the load on
    for the e-stop steps.

## E-stop

14. Switch on, the load of step 13 on J3, and `SET` all four ON. Press the stop.
    - All four relays release, the load goes off, and the monitor shows `ERR: ESTOP, all relays off`. IN to
      NO is open on J4 to J6, and IN to NC is closed: **a load on NC goes on in a stop.**
    - Still pressed: `SET 1 ON` answers `ERR: ESTOP`, and VCOIL, with the 1 kΩ as in step 7, is below 0.1 V.
      So the hardware alone cuts the coils. Take the resistor off again.
    - If a relay stays closed, or VCOIL does not fall: 12 V off, USB out. Do not use the board.
15. Release the stop. Nothing clicks, the load stays off, and `GET ALL` shows four times `OFF`. `SET 1 ON`
    works again. If a relay closes by itself: press the stop, and do not use the sketch.
16. Relay 1 ON. USB out: relay 1 stays closed (no link timeout). If it releases, the computer reset the
    Nano: write it down. Now the 12 V off: relay 1 releases and the load goes off. Turn the 12 V on again:
    nothing closes. If a relay closes: do not use the board. Either way switch off and take the load off.

## At its limits

17. Switch off first. Use wire of 1.5 mm², and tighten J3 to J6 to 0.5 to 0.6 Nm. All four NO contacts in
    series: supply plus to J3 IN, J3 NO to J4 IN, J4 NO to J5 IN, J5 NO to J6 IN, J6 NO to supply minus.
    Supply at 3 V, limit 5 A, output off.
    - Switch on, all four relays ON, then this supply's output on. It shows 5 A. IN to NO, at each block's
      screws: 0.55 V or less (calculated). If more: output off, and check that terminal and relay.
    - One hour, in the case if there is one. Read the tops of K1 to K4, J3 to J6 and U1 after 10, 30 and 60
      minutes. **Stop at 85 °C**, my own limit: output off, then switch off, and do not go on to step 18.
    - If it stays below: output off, all four OFF, then ON. All four click, and +5V is 4.9 V or more. If one
      does not click: switch off, and do not use the board.
18. Output off, then switch off, and let the relays and terminals cool before you touch them. The same with
    NC: J3 IN and NC, J4 IN and NC, J5 IN and NC, J6 IN and NC, limit 3 A. Switch on and leave all relays
    OFF, then this supply's output on. Ten minutes, then read IN to NC at each block: 0.35 V or less
    (calculated). If one is higher: check that terminal and relay. In both cases output off, switch off, and
    take the wires off.

**A board that passes this page is still not ready for mains.** There is no mains case, and nothing here
tests the insulation between J3 to J6 and the rest: a meter works at a few volts and does not show a gap
that is too small. Also not tested: switching at 30 V, D1, INT, SYNC, J7 and the watchdog.

## Results

Write the values here, then make a
[bench record](https://github.com/feastorg/bread-infra/blob/main/spec/slice/bench-records.md) with the
board's stamp, the instruments and the sketch's commit.

| What (step first) | Expected | Read | Date |
| --- | --- | --- | --- |
| 2: 12V to GND, +5V to GND | well above 100 Ω | | |
| 2: U1 pin 1 to +5V / IN to NC / IN to NO | below 1 Ω / below 1 Ω / open | | |
| 3: J2 pins 1 to 4 to GND / wiper ends | 9 to 11 kΩ / 0.1 kΩ or less | | |
| 6: supply current, no Nano | below 10 mA | | |
| 6 / 9: +5V without / with the Nano | 4.9 to 5.1 V (5.3 V at most) | | |
| 7 / 14: VCOIL, line open / stop pressed | below 0.1 V | | |
| 8: peak on +5V | under 5.5 V | | |
| 11: +5V / VCOIL, all ON | 4.9 V or more / within 0.1 V of +5V | | |
| 12: inputs 1 to 4 at 24 V / input 1 at 12 V | 4.5 V / 2.25 V, within 0.1 V | | |
| 13: load on relay 1, ON / OFF | 0.11 to 0.13 A / 0 A | | |
| 17 / 18: highest drop, NO at 5 A / NC at 3 A | 0.55 V / 0.35 V or less | | |
| 17: hottest part | below 85 °C | | |
| 4, 10, 11 (reset), 14, 15 and 16: as written | yes | | |
