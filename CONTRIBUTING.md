# Contributing to Vice FPV

Test reports, ideas and pull requests are all welcome.

## Testing

Fly it, and [open an issue](../../issues/new/choose) for anything that feels wrong or breaks. Please include:

- your radio, and EdgeTX or OpenTX with its version;
- your runner (Tequila, larp, ...) and its version, and your ViceHook version;
- the `ViceFPV.asi` lines from `ViceHook.log` in the mods folder;
- a short clip. For a flight that goes wrong, set `record=1` under `[debug]` in `ViceFPV.ini`, fly it again and add `ViceFPV-flight.csv`.

## Changing the code

[docs/HOW-IT-WORKS.md](docs/HOW-IT-WORKS.md) says which file does what. `scripts/build.sh` tests and builds it all: `plugin/test/pilot_test.cpp`
tests the flight without the game, `plugin/test/whole_test.cpp` the finished plugin under Wine, beside stand-ins for ViceHook and the radio.
GitHub Actions runs the same on every push and pull request.

Two rules: the flight's feel doesn't change by accident, and nothing is added to a frame that doesn't have to be there.

## Releases

The version is in `plugin/version.h` and `CHANGELOG.md`. A maintainer runs the **Release** workflow in the Actions tab, or pushes a
`v<version>` tag: it builds, tests, and publishes the zip with the notes from `CHANGELOG.md`.
