# Changelog

## 0.2.0

- A settings menu in the drone races: R1 and D-pad right held, or F9. Rates, flight mode, drone, camera, and controls that are
  set by moving the stick, flipping the switch or pressing the buttons. The drone waits while it is open.
- The camera is fixed to the drone by the game itself, and the drone's body isn't drawn in the FPV picture, so it no longer
  slips into view at speed or in fast spins.
- The settings file is read when the game starts, not at the start of each race (only again when it has changed).
- After each race `ViceHook.log` says how smooth it ran and what this mod took.
- Disarmed in the air, the drone is levelled and stopped before the game holds it.

## 0.1.0

The first version: the drone races with an EdgeTX radio, in acro or angle. Not flown in the game yet.
