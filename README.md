# ViceDrone

Fly GTA VI's own drone races with an FPV radio, in acro, or launch the same drone anywhere in free roam. Made for a RadioMaster Pocket; any EdgeTX or OpenTX radio in USB
joystick mode should do. Story mode, game build 1.0.2.1, on [ViceHook](https://github.com/0x000NULL/vicehook) 0.24.0 or newer.

The race stays the game's: its drone, gates, clock, crashes and results. ViceDrone gives that drone the flight of a quad
(rates, thrust, gravity, drag) and puts a tilted camera on its nose.

## Install

1. Close the game. In ViceHook's folder: `install.bat -Mod path\to\ViceDrone-0.13.1.zip`.
   By hand: copy `ViceDrone.asi` from the zip into the mods folder, beside `ViceHook.dll`.
2. Plug the radio in and pick **USB Joystick (HID)** on it.
3. Start a drone race. When the view is the drone's: throttle down, then up.

`install.bat -RemoveMod vicedrone` takes it out again.

## Controls

| Radio | |
|---|---|
| CH1, CH2, CH3, CH4 | Roll, pitch, throttle, yaw (AETR) |
| R1 + D-pad down on the pad (R1 first), held half a second, or F9 | The menu. The drone waits meanwhile. F9 only works in the drone |
| F7 on the keyboard | The radio, or the game's own controls. Only while you are in the drone |
| Circle and Square on the radio | Nothing until you bind them: see below |

Your pad's buttons still work, for restarting or leaving a race. Without a radio the races are as they always were.

## Outside the races

On foot, open the menu and pick **Launch drone**. You fly from where you stand, and **Stop drone** puts you back there. Your character isn't
seen and can't be hurt meanwhile, and the drone is taken away again.

On the Controls page, **Circle, radio** and **Square, radio** each take a button or switch of the radio (Cross, then press or flip it):

| | In a race | Out of a race |
|---|---|---|
| Circle | The game's Circle | Launches the drone, and stops it |
| Square | The game's Square | In the drone: FPV or the game's view. Otherwise nothing |

For the race buttons, Tequila's `bindings.ini` should have `B = 0x7C` and `X = 0x7D`: keys F13 and F14, which ViceDrone presses while the
game's window is in front. Without those lines it sets the game's controls itself, which may not reach every screen. The buttons are also
the game's for eight seconds after a race, and while one of its own cameras shows, for the results.

## The flight

One drone: 7 to 1 thrust to weight, 140 km/h flat out, Betaflight's default rates (Actual, 70 670 0) in acro, with real gravity, momentum
and drag. It is the flight of 0.2.0, and no setting changes it.

## Settings

The menu looks and works like ViceUnleashed's. It has two pages, and what you change counts at once:

- **Camera:** FPV or the game's view, tilt, field of view, the center cross, whether the drone's body is drawn.
- **Controls:** each stick's channel (Cross, then move the stick: that sets its direction too), the radio's Circle and Square, and the buttons
  and keys for the menu and for switching the radio off and on.

D-pad or arrow keys move and change, Cross or Enter opens and chooses, Circle or Esc goes back and closes, Square or Delete puts a
row back to its default. L1/R1 or Page Up/Down go straight to the next page. After closing, the throttle has to come down once
before you fly on.

It is all kept in `ViceDrone.ini` beside the `.asi`, which you can edit too: it is read again at the next race when it has changed.

## What it costs, and other mods

- **Outside the drone:** two natives, twice a second, and a look at the pad and the radio thirty times a second. No drawing. A short-lived
  thread looks for the radio, every five seconds and only when Circle is bound to it or the menu is open.
- **In flight:** about ten natives a frame and a few microseconds of sums. The menu is only drawn while it is open. After each race
  `ViceHook.log` says how smooth it ran and what this mod took.
- The game doesn't let mods into every frame. So the view is turned on in every frame it draws, through one call of the game's camera that
  ViceDrone leads through itself from the first drone race on. Other mods' hooks there (ViceUnleashed's) go on working. Nothing else is hooked.
- **ViceUnleashed:** it takes the race's drone (`dzy200`) for a helicopter, so its air camera is on in the races. That camera only
  moves the game's own view, and ViceDrone shows one of its own, so it stands aside. With F7 or `fpv=0` it is back. Its menu stays on R1 + D-pad up.
- **Vice Wheelie, ViceCircuit, Menyoo DX12 and the worldsmith trainer** have R1 + D-pad down as well. With one of those installed, pick other
  buttons on the Controls page. ViceMenu, ViceShift and Vice Drift Cam are on R1 + D-pad right, ViceUnleashed on R1 + D-pad up.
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
