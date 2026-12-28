# ViceDrone

Fly GTA VI's own drone races with an FPV radio, in acro. Made for a RadioMaster Pocket; any EdgeTX or OpenTX radio in USB
joystick mode should do. Story mode, game build 1.0.2.1, on [ViceHook](https://github.com/0x000NULL/vicehook) 0.24.0 or newer.

The race stays the game's: its drone, gates, clock, crashes and results. ViceDrone gives that drone the flight of a quad
(rates, thrust, gravity, drag) and puts a tilted camera on its nose.

The flight is the one of 0.2.0, flown in the game. **Not flown yet:** the drones added in 0.7.0 and 0.8.0 and the motor simulation as it is since 0.6.0. They pass their tests outside the game.

## Install

1. Close the game. In ViceHook's folder: `install.bat -Mod path\to\ViceDrone-0.9.0.zip`.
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

**Direct** is the default: it turns as your rates say and pushes as the throttle says, with real gravity, momentum and drag.

The menu's Drone page has these, all flown by the same sums with other numbers. Your rates stay yours.

| | Weight | Thrust to weight | Top speed | After |
|---|---|---|---|---|
| Original | | 7 | 140 km/h | ViceDrone 0.2.0 |
| KayouMini 2.5" | 85 g | 7.8 | 110 km/h * | [its page](https://kayou-frames.com/en/kayoumini-2-5.html) |
| Kayouflip 5" | 715 g * | 9.4 * | 175 km/h * | [its page](https://kayou-frames.com/en/kayouflip-5.html): 650 to 800 g |
| Kayoudur 5" | 760 g * | 8.8 * | 155 km/h * | [its page](https://kayou-frames.com/en/kayoudur-5.html): 650 to 800 g |
| Kayouloin 7" | 1190 g * | 6.4 * | 140 km/h * | [its page](https://kayou-frames.com/en/kayouloin-7.html), [a build of 660 g without battery](https://rotorbuilds.com/build/30610) |
| Tiny whoop 65 mm | 35 g * | 5.2 | 55 km/h * | [BETAFPV Meteor65 Pro II](https://betafpv.com/collections/meteor-whoops/products/meteor65-pro-ii-brushless-whoop-quadcopter) |
| Cinewhoop 3.5" | 515 g * | 5 * | 90 km/h * | [GEPRC CineLog35 V2](https://oscarliang.com/geprc-cinelog35-v2/) |
| Freestyle 5" | 682 g | 9 * | 190 km/h | [iFlight Nazgul5 V3](https://shop.iflight.com/Nazgul5-V3-6S-HD-Pro1891) |
| Racer 5" | 525 g | 13.5 * | 240 km/h | [iFlight Mach R5 Sport](https://shop.iflight.com/Mach-R5-Sport-6S-Pro2178) |
| Long range 7" | 1621 g | 5.5 * | 150 km/h * | [iFlight Chimera7 Pro V2](https://shop.iflight.com/Chimera7-Pro-V2-6S-O4-HD-Pro2259) |

\* an estimate, as are all turn and motor delays. The Kayous' thrust comes from bench tests of motors like theirs
([2207](https://www.miniquadtestbench.com/sunnysky-e-r2207-1800kv.html), [2807](https://rcdrone.top/products/src-mad-622-bsc-2807-fpv-drone-motor)),
less a fifth for the battery's sag. Their Betaflight PIDs don't count here: this flight has no PID loop. The weight counts through the thrust to weight and the delays. The drone you
see in the game stays the race's own.

**Motor simulation**, an experiment on the same page, works it out from motors, weight and Betaflight's PIDs instead. Its drone is a
[KayouMini 2.5](https://kayou-frames.com/en/kayoumini-2-5.html): 1103 8000 kV motors, Gemfan 2520 props, 2S.

| From its page | |
|---|---|
| Thrust to weight | 7.8 : 1 (663 g at 85 g) |
| P, I, D | roll 75 134 50, pitch 78 141 57, yaw 75 134 0 |
| TPA, idle, I-term relax | D 65 % from 1350 us, 7 %, 15 Hz on roll and pitch |

The weight, 85 g with a 2S 420 mAh pack, is [a real build's](https://rotorbuilds.com/build/33471) and within the page's 70 to 100 g.
**Worked out here, not from the page:** the top speed (110 km/h), the motors' response and how the weight is spread. The page has no
rates, so yours are used. Its filters, notch and ESC settings fight the noise of a real gyro and motors. There is none here, so
they are left out, as are throttle boost and anti gravity.

## Settings

The menu looks and works like ViceUnleashed's. It has five pages, and what you change counts at once:

- **Rates:** Betaflight's Actual rates for roll, pitch and yaw, four presets, acro or angle.
- **Drone:** which drone, power, top speed, turn and motor delay, gravity, the motor simulation.
- **Tune:** Betaflight's P, I and D for each axis, TPA, motor idle. For the motor simulation only.
- **Camera:** FPV or the game's view, tilt, field of view, the center cross, whether the drone's body is drawn.
- **Controls:** each stick's channel (Cross, then move the stick: that sets its direction too), the arm switch, and the buttons
  and keys for the menu and for switching the radio off and on.

D-pad or arrow keys move and change, Cross or Enter opens and chooses, Circle or Esc goes back and closes, Square or Delete puts a
row back to its default. L1/R1 or Page Up/Down go straight to the next page. After closing, the throttle has to come down once
before you fly on.

It is all kept in `ViceDrone.ini` beside the `.asi`, which you can edit too: it is read again at the next race when it has changed.

## What it costs, and other mods

- **Outside the race's drone:** two natives, twice a second. No thread, no drawing.
- **In flight:** about ten natives a frame and a few microseconds of sums. The menu is only drawn while it is open. After each race
  `ViceHook.log` says how smooth it ran and what this mod took.
- It hooks nothing and changes nothing in the game's code or memory.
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
| It never arms | Throttle all the way down. With `arm_channel` set, the switch on too |
| The radio moves your character on foot | Your runner takes it for a pad. That is so without this mod too: plug it in for the races only |

## Building

`scripts/build.sh` on Linux or WSL (g++, MinGW-w64, zip, and Wine for the last test). `plugin/quad.h` is the flight,
`plugin/pilot.h` when it flies and when it lets go, `plugin/radio.h` the radio, `plugin/ViceDrone.cpp` the rest.

MIT, see [LICENSE](LICENSE). What was learned from whom is in [NOTICE.md](NOTICE.md). A fan-made mod, not made by, endorsed by
or affiliated with Rockstar Games or Take-Two Interactive.
