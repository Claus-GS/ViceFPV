# ViceDrone

Fly GTA VI's own drone races with an FPV radio, in acro. Made for a RadioMaster Pocket; any EdgeTX or OpenTX radio in USB
joystick mode should do. Story mode, game build 1.0.2.1, on [ViceHook](https://github.com/0x000NULL/vicehook) 0.24.0 or newer.

The race stays the game's: its drone, gates, clock, crashes and results. ViceDrone gives that drone the flight of a quad
(rates, thrust, gravity, drag) and puts a tilted camera on its nose.

**0.1.0 has not been flown in the game yet.** It passes its tests outside it.

## Install

1. Close the game. In ViceHook's folder: `install.bat -Mod path\to\ViceDrone-0.1.0.zip`.
   By hand: copy `ViceDrone.asi` from the zip into the mods folder, beside `ViceHook.dll`.
2. Plug the radio in and pick **USB Joystick (HID)** on it.
3. Start a drone race. When the view is the drone's: throttle down, then up.

`install.bat -RemoveMod vicedrone` takes it out again.

## Controls

| Radio | |
|---|---|
| CH1, CH2, CH3, CH4 | Roll, pitch, throttle, yaw (AETR) |
| F7 on the keyboard | The radio, or the game's own controls. Only while you are in the race's drone |

Your pad's buttons still work, for restarting or leaving a race. Without a radio the races are as they always were.

## Settings

`ViceDrone.ini` appears beside the `.asi` the first time the game runs with it. It is read each time you get into the race's
drone, so changes need no restart. In it: channel order and reversed channels, an arm switch, your Betaflight Actual rates,
acro or angle, thrust to weight, top speed, gravity, camera tilt and field of view.

## What it costs, and other mods

- **Outside the race's drone:** two natives, twice a second. No thread, no drawing.
- **In flight:** about ten natives a frame and under a microsecond of sums.
- It hooks nothing and changes nothing in the game's code or memory.
- **ViceUnleashed:** it takes the race's drone (`dzy200`) for a helicopter, so its air camera is on in the races. That camera only
  moves the game's own view, and ViceDrone shows one of its own, so it stands aside. With F7 or `fpv=0` it is back.
- **Other FPV mods** (Grand Theft Drone VI, LeonidaFPV, Vice City FPV) take the same drone. Use one at a time.

## If something's off

`ViceHook.log` has lines that begin with `ViceDrone.asi`.

| You see | Try |
|---|---|
| *FPV: no radio* | Pick USB Joystick on the radio. The log says which USB id it looked for |
| A stick does the wrong thing | `channels` and `reverse` in the ini |
| It never arms | Throttle all the way down. With `arm_channel` set, the switch on too |
| The radio moves your character on foot | Your runner takes it for a pad. That is so without this mod too: plug it in for the races only |

## Building

`scripts/build.sh` on Linux or WSL (g++, MinGW-w64, zip, and Wine for the last test). `plugin/quad.h` is the flight,
`plugin/pilot.h` when it flies and when it lets go, `plugin/radio.h` the radio, `plugin/ViceDrone.cpp` the rest.

MIT, see [LICENSE](LICENSE). What was learned from whom is in [NOTICE.md](NOTICE.md). A fan-made mod, not made by, endorsed by
or affiliated with Rockstar Games or Take-Two Interactive.
