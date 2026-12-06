<div align="center">
  <!-- Title: -->
  <a href="https://github.com/uwo-fast">
    <img src="https://github.com/uwo-fast/.github/blob/main/branding/FAST%20Logo%20Orange%20on%20White%20Transparent.png" height="100">
  </a>
  <h2><a href="https://github.com/uwo-fast/Slice_RLAY"> Slice RLAY </a></h2>
  <!-- Labels: -->
  <!-- First row: -->
  <a href="https://github.com/uwo-fast/.github/blob/main/collaborating.md">
    <img src="https://img.shields.io/badge/Collaborators-Welcome-lightgreen" alt="Collaborators">
  </a>
  <a href="https://github.com/uwo-fast/.github/blob/main/contributing.md">
    <img src="https://img.shields.io/badge/Contributions-Welcome-lightgreen" alt="Contributions">
  </a>
  <a href="https://www.appropedia.org/Category:FAST_literature_reviews">
    <img src="https://img.shields.io/badge/Appropedia-Lit_Review-white" alt="Appropedia">
  </a>
  <a href="https://certification.oshwa.org/">
    <img src="https://img.shields.io/badge/OSHWA-Incomplete-cc3300?style=flat-square" height="20" alt="OSHWA">
    <!-- img src="https://img.shields.io/badge/OSHWA-Certified-darkgreen?style=flat-square" height="20" alt="OSHWA" -->       <!-- img src="https://img.shields.io/badge/OSHWA-Pending-darkorange?style=flat-square" height="20" alt="OSHWA" -->
  </a>
  <a href="https://osf.io/">
    <img src="https://img.shields.io/badge/OSF-Project-lightblue" alt="OSF">
  </a>
  <a href="https://doi.org">
    <img src="https://img.shields.io/badge/Paper-Unsubmitted-ff0066" alt="Paper">
  </a>
  <!-- Second row: -->
  <br>
  <a href="https://github.com/uwo-fast/Slice_RLAY/blob/main/LICENSE">
    <img src="https://img.shields.io/github/license/uwo-fast/Slice_RLAY" alt="License">
  </a>
  <a href="https://github.com/uwo-fast/Slice_RLAY">
    <img src="https://img.shields.io/github/repo-size/uwo-fast/Slice_RLAY" alt="Repo Size">
  </a>
  <a href="https://github.com/uwo-fast/Slice_RLAY/issues">
    <img src="https://img.shields.io/github/issues/uwo-fast/Slice_RLAY" alt="Issues">
  </a>
  <a href="https://github.com/uwo-fast/Slice_RLAY/network/members">
    <img src="https://img.shields.io/github/forks/uwo-fast/Slice_RLAY?style=social" alt="Forks">
  </a>
  <a href="https://github.com/uwo-fast/Slice_RLAY/stargazers">
    <img src="https://img.shields.io/github/stars/uwo-fast/Slice_RLAY?style=social" alt="Stars">
  </a>
  <!-- Short description: -->
  <h3>4-Channel Relay Slice for BREAD.</h3>
</div>


## Introduction

Four relay channels and four analog inputs on one slice. Each channel
is an Omron G5Q-1 SPDT relay with a 5 VDC coil, driven by a low-side
N-channel MOSFET from the Nano. The relay's own coil-to-contact
insulation is the barrier between mains and the rest of the board;
nothing else on the board is isolated. The bus E-stop cuts every coil
in hardware.

## Ratings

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

## Connections

Mains wiring enters J3-J6 on the right-hand (front) edge. The analog
inputs J2 face the same edge, set back below J6.

| Terminal | Pin | Signal | Use |
|---|---|---|---|
| J3 | 1 / 2 / 3 | IN / NO / NC | relay 1: common, normally open, normally closed |
| J4 | 1 / 2 / 3 | IN / NO / NC | relay 2 |
| J5 | 1 / 2 / 3 | IN / NO / NC | relay 3 |
| J6 | 1 / 2 / 3 | IN / NO / NC | relay 4 |
| J2 | 1 / 2 / 3 / 4 | F_1 / F_2 / F_3 / F_4 | analog inputs 1-4 (SELV only) |
| J7 | 1-4 | GND / +5V / SDA / SCL | 5 V I2C (JST-SH) |

J7 is a 4-pin JST-SH with the Qwiic pin order, but it is not 3.3 V
Qwiic: its supply pin is +5V and SDA/SCL swing to 5 V. Plug in only
5 V I2C devices, or put a level shifter between J7 and a 3.3 V module.

Each analog input runs F_n -> trimmer RV1-RV4 (10 k, the divider) ->
1 k (R9-R12) -> Nano A0-A3, with a BAT54S at the Nano pin clamping it
to GND and +5V. Set the trimmer so full scale reads below 5 V.

## Coil drivers and E-stop

- Q1-Q4 (AO3400A) sink each coil (80 mA at 5 V); 180 ohm gate
  resistors R1-R4, 100 k pull-downs R5-R8, flyback diodes D6-D9
  (SD1206S100S1R0, 100 V 1 A Schottky).
- All four coils take their supply (VCOIL) through Q5 (AO3401A), which
  conducts only while the bus E_STOP line (J1.6) is high: E_STOP feeds
  U2 (SN74LVC1G17 Schmitt buffer) through R13 (1 k), with R14 (100 k)
  pulling it low. With JP1 open, E_STOP low or unwired turns every coil
  off, whatever the firmware does.
- D2 reads the buffered line (ESTOP_SNS, high = run) through R15. It
  is an input only: do not enable INPUT_PULLUP, and the firmware
  cannot drive the bus line.
- JP1 (BENCH, open by default) pulls the line high through R17 (10 k)
  for use off the loaf; leave it open in a loaf (the silk beside it
  reads OPEN IN LOAF). Closed, it pulls the shared bus E_STOP line up
  through R17 and R13 (11 k), so one bridged slice makes an open bus
  line read high on every slice in the loaf.

## Using a relay channel with a heater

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

## Warnings

- Mains: J3-J6 can carry 250 VAC. Wire them with power off, inside an
  enclosure, with ferrules, and keep mains wiring away from J2 and the
  bus side of the board.
- J2 is SELV only. Never connect it to mains.
- Mounting screws H3 and H4 sit next to the mains area: use the
  standard slice hardware, and nothing larger than the 5 mm keep-out.

## Pin map (Arduino Nano, A1)

| Nano pin | Signal | Function |
|---|---|---|
| D9 / D8 / D7 / D6 | SW1 / SW2 / SW3 / SW4 | relay 1-4 coil driver gates (high = on) |
| A0 / A1 / A2 / A3 | A_IN1 / A_IN2 / A_IN3 / A_IN4 | analog inputs 1-4 |
| D2 | ESTOP_SNS | buffered E-stop, input (high = run) |
| D3 | INT | bus interrupt |
| D4 | SYNC | bus sync |
| D5 | LED | WS2812B status LED (D1) |
| A4 / A5 | I2C | bus I2C, also J7 |

`firmware/rlay_gen1` still drives the relays on D6, D9, D10 and D11, an
older pin map: update it before use.

## Documentation
[Link to the detailed documentation if available. Provide instructions on how to access and navigate the documentation.]

## Contributing
[Explain how others can contribute to the project. Include guidelines for submitting issues, pull requests, and any coding standards.]

### Code of Conduct
[Link to the project's code of conduct if available.]

## License
[State the license under which the project is distributed. Include a link to the full license text.]

## Acknowledgements
[Acknowledge any contributors, collaborators, funding sources, or organizations that supported the project.]

## Contact
[Provide contact information for the project maintainer(s) or lead researcher(s). Include an email address or a link to a contact form.]

---

<div align="center">
  <p>
    <img src="https://img.shields.io/badge/Developed_by-UWO--FAST-orange" alt="Developed by UWO-FAST">
    <img src="https://img.shields.io/badge/Powered_by-Open_Source-blue" alt="Powered by Open Source">
  </p>
</div>
