# ViceDrone

Fly GTA VI's own drone races with an FPV radio, in acro. Made for a RadioMaster Pocket; any EdgeTX or OpenTX radio in USB
joystick mode should do. Story mode, game build 1.0.2.1, on [ViceHook](https://github.com/0x000NULL/vicehook) 0.24.0 or newer.

The race stays the game's: its drone, gates, clock, crashes and results. ViceDrone gives that drone the flight of a quad
(rates, thrust, gravity, drag) and puts a tilted camera on its nose.

## Install

1. Close the game. In ViceHook's folder: `install.bat -Mod path\to\ViceDrone-0.12.0.zip`.
   By hand: copy `ViceDrone.asi` from the zip into the mods folder, beside `ViceHook.dll`.
2. Plug the radio in and pick **USB Joystick (HID)** on it.
3. Start a drone race. When the view is the drone's: throttle down, then up.

`install.bat -RemoveMod vicedrone` takes it out again.

## Controls

| Radio | |
|---|---|
| CH1, CH2, CH3, CH4 | Roll, pitch, throttle, yaw (AETR) |
| R1 + D-pad right on the pad, held half a second, or F9 | The menu. Only while you are in the race's drone, which waits meanwhile |
| F7 on the keyboard | The radio, or the game's own controls. Only while you are in the race's drone |

Your pad's buttons still work, for restarting or leaving a race. Without a radio the races are as they always were.

## The flight

One drone: 7 to 1 thrust to weight, 140 km/h flat out, Betaflight's default rates (Actual, 70 670 0) in acro, with real gravity, momentum
and drag. It is the flight of 0.2.0, and no setting changes it.

## Settings

The menu looks and works like ViceUnleashed's. It has two pages, and what you change counts at once:

- **Camera:** FPV or the game's view, tilt, field of view, the center cross, whether the drone's body is drawn.
- **Controls:** each stick's channel (Cross, then move the stick: that sets its direction too), and the buttons
  and keys for the menu and for switching the radio off and on.

D-pad or arrow keys move and change, Cross or Enter opens and chooses, Circle or Esc goes back and closes, Square or Delete puts a
row back to its default. L1/R1 or Page Up/Down go straight to the next page. After closing, the throttle has to come down once
before you fly on.

It is all kept in `ViceDrone.ini` beside the `.asi`, which you can edit too: it is read again at the next race when it has changed.

## What it costs, and other mods

- **Outside the race's drone:** two natives, twice a second. No thread, no drawing.
- **In flight:** about ten natives a frame and a few microseconds of sums. The menu is only drawn while it is open. After each race
  `ViceHook.log` says how smooth it ran and what this mod took.
- The game doesn't let mods into every frame. So the view is turned on in every frame it draws, through one call of the game's camera that
  ViceDrone leads through itself from the first drone race on. Other mods' hooks there (ViceUnleashed's) go on working. Nothing else is hooked.
- **ViceUnleashed:** it takes the race's drone (`dzy200`) for a helicopter, so its air camera is on in the races. That camera only
  moves the game's own view, and ViceDrone shows one of its own, so it stands aside. With F7 or `fpv=0` it is back. Its menu stays on R1 + D-pad up.
- **ViceShift** has its menu on R1 + D-pad right as well. In a drone race both could open: with both installed, pick other buttons here.
- **Other FPV mods** (Grand Theft Drone VI, LeonidaFPV, Vice City FPV) take the same drone. Use one at a time.

## If something's off

`ViceHook.log` has lines that begin with `ViceDrone.asi`.

| You see | Try |
|---|---|
| *FPV: no radio* | Pick USB Joystick on the radio. The log says which USB id it looked for |
| A stick does the wrong thing | `channels` and `reverse` in the ini |
| It never arms | Throttle all the way down. Then up |
| The radio moves your character on foot | Your runner takes it for a pad. That is so without this mod too: plug it in for the races only |

## Building

`scripts/build.sh` on Linux or WSL (g++, MinGW-w64, zip, and Wine for the last test). `plugin/quad.h` is the flight,
`plugin/pilot.h` when it flies and when it lets go, `plugin/radio.h` the radio, `plugin/ViceDrone.cpp` the rest.

MIT, see [LICENSE](LICENSE). What was learned from whom is in [NOTICE.md](NOTICE.md). A fan-made mod, not made by, endorsed by
or affiliated with Rockstar Games or Take-Two Interactive.
