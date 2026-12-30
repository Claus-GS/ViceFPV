# ViceFPV

<p align="center"><img src="docs/media/suicide-drone.webp" width="800" alt="Gameplay: the FPV view takes off, flies down a road at sunset and hits a parked fire truck, which goes up in flames"></p>

Fly an FPV drone in GTA VI with your own radio. ViceFPV gives the drone from the game's **drone races** real acro controls and a
tilted FPV camera, and lets you **launch it anywhere** in free roam. It's for story mode on PC and runs on
[ViceHook](https://github.com/0x000NULL/vicehook).

I fly with a RadioMaster Pocket, and the game's drone races didn't feel like a drone at all. So I made this. **It's not perfect,
and it's still GTA physics**: the drone, the collisions and the world are the game's, so don't expect a simulator like Liftoff or
Velocidrone. What I went for is the smoothest flight with the least impact on performance, and for me that's what this is.

<p align="center"><img src="docs/media/water.webp" width="800" alt="Gameplay: the FPV view low over green harbour water, past a moored barge and up over the quay"></p>

- **Smooth:** the view turns on every single frame the game draws, also on the ones the game doesn't let mods into.
- **Light:** about 0.1 to 0.2 ms a frame in my test flights, and next to nothing while you aren't flying.
- **Stays out of the way:** no radio plugged in, nothing changes. The races, gates, clock and results are the game's own.

## What's in it

<p align="center"><img src="docs/media/alley.webp" width="800" alt="Gameplay: the FPV view through a cement works, between silos and steel, then out over the yard in a roll"></p>

- **Your radio, in acro:** roll, pitch, throttle and yaw over USB, with Betaflight's default rates (Actual, 70 670 0)
- **Drone races** with the radio, or **Launch drone** from where you stand, anywhere in free roam
- **FPV camera** with your own tilt and field of view, a center cross, and the drone's body shown or hidden
- **One flight that feels right:** 7 to 1 thrust to weight, up to 140 km/h, with gravity, momentum and drag. No tuning needed
- **A menu in the game** for the camera and the controls, with your sticks and channels moving live
- **Bind the radio's buttons** to launch the drone and to switch the view
- **Suicide drone:** switch it on, and a drone you launched blows up on whatever it hits

## Requirements

- GTA VI (PC build 1.0.2.1), story mode, under a runner that ViceHook supports. Tested on Tequila 0.7.2.
- [ViceHook](https://github.com/0x000NULL/vicehook/releases) **0.24.0 or newer**.
- **A radio with EdgeTX or OpenTX in USB joystick mode.** Tested with a RadioMaster Pocket; others should work, but nobody has tried
  one yet. You can't fly it with a gamepad or a keyboard.
- A gamepad or F9 for the menu.

## Install

Close the game, get `ViceFPV-<version>.zip` from [Releases](../../releases) or from
[LibertyCity](https://libertycity.net/files/file251761.html), then in ViceHook's folder:

```
install.bat -Mod path\to\ViceFPV-0.15.1.zip
```

Or by hand: copy `asi\ViceFPV.asi` from the zip into the mods folder, the one with `ViceHook.dll` in it.
`install.bat -RemoveMod vicefpv` takes it out again.

## First flight

1. Plug the radio in and pick **USB Joystick (HID)** on it.
2. Start a drone race. Or, on foot, hold **R1 + D-pad down** for half a second and pick **Launch drone**.
3. **Throttle all the way down, then up.** Now you're flying.

It's acro: the drone holds its angle until you correct it. **Stop drone** in the menu puts you back where you launched. Your
character isn't seen and can't be hurt meanwhile.

## Controls

| Radio, pad or keyboard | |
|---|---|
| CH1, CH2, CH3, CH4 | Roll, pitch, throttle, yaw (AETR) |
| R1 + D-pad down on the pad (R1 first), held half a second | The menu. The drone waits meanwhile |
| F9 | The menu, in the drone only |
| F7 | Switch between the radio and the game's own controls, in the drone only |
| Circle and Square on the radio | Nothing until you bind them |

Your pad still works for restarting or leaving a race.

On the menu's Controls page, **Circle, radio** and **Square, radio** each take a button or switch of the radio (Cross, then press or
flip it):

| | In a race | Out of a race |
|---|---|---|
| Circle | The game's Circle | Launches the drone, and stops it |
| Square | The game's Square | In the drone: FPV or the game's view |

**On Tequila, if the race's own screens don't take them:** put `B = 0x7C` and `X = 0x7D` into Tequila's `bindings.ini`. Those are the
keys F13 and F14, which ViceFPV presses for you. This is optional, and your pad always works there.

## Suicide drone

Out of a race, the menu's first page has the switch **Suicide drone**. While it's on, the center cross is red, and the drone blows up on
whatever it hits at more than about 15 km/h. A moment later you stand where you launched it, unhurt, and can launch the next one.

To have it on the radio, set **Suicide, radio** on the Controls page to one of its switches. The drone is then armed for as long as the
switch is on, also with the menu's off. Races are left alone.

## Settings

- **Camera:** FPV or the game's view, tilt, field of view, the center cross, whether the drone's body is drawn.
- **Controls:** each stick's channel (Cross, then move the stick: that sets its direction too), the radio's Circle, Square and
  suicide drone switch, and the buttons and keys for the menu and for switching the radio off and on.

What you change counts at once. After closing the menu, the throttle has to come down once before you fly on. It's all kept in
`ViceFPV.ini` beside the `.asi`, which is read again at the next flight when it has changed, without a restart.

## Known limits

- **It's GTA physics.** Hitting things, sliding along walls and landing are the game's. The game also tries to turn a drone that leans far
  back level; ViceFPV works against that, but you can still feel a small bump when you're almost exactly upside down.
- **One drone, one set of rates.** I tried more drones and a full motor simulation, and they all flew worse.
- **The radio's Circle and Square in a race** may not reach every screen of the game (see Controls).
- **Smooth view in game build 1.0.2.1 only.** In another build it still flies, with small steps in the view.
- **Your frame rate is still the game's.** A race's first seconds can hitch while the runner builds shaders, with or without this mod.
- **On foot, your runner may take the radio for a gamepad** and move your character. Plug it in when you want to fly.

## Other mods

- **Other FPV mods** take the same drone. Use one at a time.
- **ViceUnleashed** runs beside it: its menu is on R1 + D-pad up. Its air camera stands aside while you look through the FPV camera.
- **Vice Wheelie, ViceCircuit, Menyoo DX12 and the worldsmith trainer** use R1 + D-pad down as well. With one of those, pick other
  buttons on the Controls page.

## If something's off

`ViceHook.log` in the mods folder has lines that begin with `ViceFPV.asi`.

| You see | Try |
|---|---|
| *FPV: no radio* | Pick USB Joystick on the radio. The log says which USB id it looked for |
| A stick does the wrong thing | Set it on the menu's Controls page |
| It doesn't take off | Throttle all the way down. Then up |
| The drone twitches, or two cameras fight | Another FPV mod is still installed. Take it out |

## Help wanted

This is a young mod, tested on one PC with one radio. **Testers are very welcome**, most of all with other radios:
[open an issue](../../issues/new/choose) with your radio, your runner and the `ViceFPV.asi` lines from `ViceHook.log`. A short clip says
the most. Pull requests of any size are welcome too, see [CONTRIBUTING.md](CONTRIBUTING.md).

## Building from source

`scripts/build.sh` on Linux or WSL, with g++, MinGW-w64, zip, and Wine for the last test. [docs/HOW-IT-WORKS.md](docs/HOW-IT-WORKS.md)
says how it works. The history is in [CHANGELOG.md](CHANGELOG.md).

## License

MIT, see [LICENSE](LICENSE). What was learned from whom is in [NOTICE.md](NOTICE.md). Built on ViceHook by Ethan Aldrich. A fan-made mod,
not made by, endorsed by or affiliated with Rockstar Games or Take-Two Interactive.
