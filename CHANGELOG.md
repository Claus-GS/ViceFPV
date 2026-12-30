# Changelog

## 0.15.1

- In the game's own view the drone could still drop to half its speed in the air, when the game left its mods out for a frame.
  Now it keeps its speed there too, as it does in FPV. The same upside down.

## 0.15.0

- **Suicide drone:** a switch on the menu's first page, off by default. A drone you launched in free roam then blows up on whatever it hits,
  and a moment later you are back where you launched it. The center cross is red while it's on. Never in a race.
- **Suicide, radio** on the Controls page puts it on a switch of the radio: it's on for as long as that switch is.

## 0.14.1

- The name is written ViceFPV everywhere now, in the menu too. Nothing else has changed.

## 0.14.0

- The first public version, and a new name: **ViceFPV**. It was called ViceDrone up to 0.13.4. The plugin is `ViceFPV.asi`, its settings are in
  `ViceFPV.ini`. The flight, the camera and the menu are 0.13.4's.
- The drone no longer drops to half its speed now and then with nothing in its way: a frame in which the game leaves its mods out
  isn't taken for a hit any more.
- If you have ViceDrone: take `ViceDrone.asi` out of the mods folder first, the two can't run together. Rename `ViceDrone.ini` to `ViceFPV.ini`
  to keep your settings.

## 0.13.4

- Almost exactly upside down, the drone shakes much less. The game's push swings right round there with the smallest lean,
  and ViceDrone now swings what it takes off along with it. The flight the right way up is unchanged.

## 0.13.3

- Upside down, the drone no longer goes up and down. The game turns a drone that leans past some 60 degrees back by 24
  degrees every frame, and that also pushes it along, by up to 34 m/s, which its speed doesn't show. ViceDrone took this
  for hitting something and flew on that way. It now takes the push off and tells it from a real collision. The flight the
  right way up is unchanged.

## 0.13.2

- A flight recorder for finding faults: `record=1` under `[debug]` in the ini writes each flight to `ViceDrone-flight.csv`. Off by default, and the flight is the same.

## 0.13.1

- The menu opens with **R1 and D-pad down** held, not D-pad right, which Vice Drift Cam and ViceMenu use too. Buttons you picked yourself stay.

## 0.13.0

- **Launch drone:** the menu now opens in free roam too (R1 and D-pad right held), and its first row launches the race's drone from where you stand. **Stop drone** puts you back there. On foot only.
- **Circle and Square on the radio:** bind a button or switch of the radio to each on the Controls page. In a race they are the game's own. In free roam Circle launches and stops the drone, and Square switches between FPV and the game's view while you fly it. Square does nothing out of the drone.
- For the race buttons Tequila's `bindings.ini` needs `B = 0x7C` and `X = 0x7D`. Without them ViceDrone sets the game's controls itself, which may not reach every screen.
- Looking for the radio no longer holds up a frame.

## 0.12.0

- The view turns on every frame the game draws, also in those it lets no mod into. Up to now it stood still in them and then caught up,
  about five times a second: the twitch. The flight's own sums carry it on, so the flight stays 0.2.0's.
- For that ViceDrone now leads one call of the game's camera through itself, from the first drone race on, as ViceUnleashed does for its
  air camera. Both work together, in either order. In another game build than 1.0.2.1 it changes nothing and flies as 0.11.0.

## 0.11.0

- One drone, one flight: 0.2.0's, with its rates. The Rates and Drone pages and the arm switch are gone. Their lines leave the ini, and
  nothing in it can change the flight. Throttle down, then up, flies.
- Frames the game doesn't let mods into are made up for evenly, not in one jerk.
- The log says after ten seconds and after a minute of flight how many of the game's frames ViceDrone got.

## 0.10.0

- Flies at the right pace when the game doesn't let mods into every frame. It lost that time before. With every frame there, nothing changes.
- "Original feel" on the Drone page puts drone, rates and camera back to 0.2.0's with one press.
- The motor simulation and its Tune page are gone, and their lines leave the ini. All drones fly by 0.2.0's sums.
- The log says what was flown, after each change too, and how many of the game's frames ViceDrone got.

## 0.9.0

- The menu's Controls page shows both sticks and all eight channels moving again, and each stick's row has its bar back in the middle.
- Without a radio, the menu says what seems to be wrong: nothing on USB, the wrong USB mode, or that Windows won't open it. The log does too.

## 0.8.0

- All four Kayou Frames drones are in the menu's drone list: the Kayouflip 5", Kayoudur 5" and Kayouloin 7" beside the KayouMini 2.5".

## 0.7.0

- Seven drones to pick from on the menu's Drone page: the original, a 65 mm whoop, the KayouMini 2.5, a 3.5" cinewhoop, a 5" freestyle
  quad, a 5" racer and a 7" long range one. All fly by 0.2.0's sums, which haven't changed. The original stays the default.
- Turn delay and motor delay can be set as well. After each race the log says how fast the drone was asked to be and was.

## 0.6.0

- Flight is direct again, exactly as in 0.2.0, with its power and top speed. That is the default, also for an ini from 0.3.0 to 0.5.0.
- The KayouMini simulation of 0.3.0 is an option on the menu's Drone page ("Flight"). It lost nearly all its lift as soon as it moved,
  so it sank in forward flight and climbed weakly: fixed there.

## 0.5.0

- The menu looks and works like ViceUnleashed's: the sunset, a first page with Rates, Drone, Tune, Camera and Controls, sliders
  and switches, and a line at the foot that says what a row does. Circle goes back a page, and closes it on the first.
- Its pictures and fonts are in the `.asi`, which puts them into a folder `ViceDrone` beside itself.

## 0.4.0

- A small cross in the middle of the FPV picture, on or off on the menu's Camera page (`cross` in the ini).

## 0.3.0

- The drone is a KayouMini 2.5 now: 85 g ready to fly, 7.8 to 1 thrust to weight, and Kayou Frames' Betaflight 4.4 tune.
- The flight is worked out from four motors, the drone's weight and Betaflight's PID loop, no longer from a fixed response.
- In the menu: weight, thrust and a page for the tune. Cross on "Drone" brings the KayouMini back.
- An older `ViceDrone.ini` gets the KayouMini's lines. Rates, camera and controls stay.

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
