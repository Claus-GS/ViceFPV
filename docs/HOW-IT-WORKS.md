# How it works

One native ViceHook plugin, `ViceFPV.asi`, with its pictures and fonts inside.

| File | |
|---|---|
| `plugin/quad.h` | The flight: rates, thrust, gravity, drag |
| `plugin/pilot.h` | When it flies, when it lets go, and what the game made of the last frame |
| `plugin/between.h`, `plugin/eachframe.h` | The view on the frames the game doesn't let mods into |
| `plugin/radio.h` | The radio's USB joystick report |
| `plugin/menu.h`, `plugin/panel.h`, `plugin/settings.h` | The menu, how it looks, and what is set |
| `plugin/ViceFPV.cpp` | The rest: the game, the ini, the log |

**The flight.** The race's drone stays the game's. Each frame ViceFPV works out where a quad with these sticks would be heading, and gives the
drone that speed and rotation. The game still moves it and lets it hit things. When what the game made of a frame is clearly different from what
it was told, that is taken for a collision and the flight goes on from there.

**Suicide drone.** While it's on, the game is asked each frame whether the drone touches anything. At more than 4 m/s that sets off one of the
game's own explosions (type 43) where the drone is. Off, it costs nothing. The player can't be hurt in the drone, and is put back as by Stop
drone, 1.5 seconds later.

**Upside down.** The game turns a drone that leans past some 60 degrees back by 24 degrees every frame, which also pushes it along. ViceFPV takes
that push off, and doesn't take it for a collision.

**The view.** The game doesn't let mods into every frame. So one call of the game's camera is led through the plugin, from the first flight on, and
the view is turned there on every frame drawn. Other mods' hooks on that call go on working. Nothing else is hooked. In a game build it doesn't
know, it leaves that call alone.

## What it costs

- **Not flying:** two natives, twice a second, and a look at the pad and the radio thirty times a second. No drawing. A short-lived thread looks
  for the radio every five seconds, only when Circle is bound to it or the menu is open.
- **Flying:** about ten natives a frame and a few microseconds of sums. After each flight `ViceHook.log` says how smooth it ran and what this
  mod took: 0.1 to 0.2 ms a frame in the test flights.

## Finding faults

`record=1` under `[debug]` in `ViceFPV.ini` writes each flight, frame by frame, to `ViceFPV-flight.csv` in the mods folder. It's off by default.
