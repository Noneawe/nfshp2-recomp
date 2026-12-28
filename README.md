# Need for Speed: Hot Pursuit 2, recompiled for Linux and Android

An unofficial native port of the Xbox version of Need for Speed: Hot Pursuit 2 (USA disc), made by static recompilation: the game's machine code is translated to C and compiled for x86-64 and arm64. No emulator.

![A race on Calypso Coast on Linux](docs/screenshots/linux-race.jpg)

| Linux | Android |
|---|---|
| ![](docs/screenshots/linux-bridge.jpg) | ![](docs/screenshots/android-menu.jpg) |
| ![](docs/screenshots/linux-autumn.jpg) | ![](docs/screenshots/android-drive.jpg) |
| ![](docs/screenshots/linux-split.jpg) | ![](docs/screenshots/android-forest.jpg) |

The red bar shows only during automated tests.

## State

Works on Linux: menus, all 12 tracks (about 30 s of driving on each), Quick Race, the first Hot Pursuit event with police, Single Race, Lap Knockout, Tournament, Free Run, Be the Cop, two players on a split screen, saving a profile, and the settings menu (F1, or Back+Start on a pad). The picture is 16:9 with a wider camera; menus and dials are stretched. 4:3 is in the settings menu.

Works on Android: menus, Quick Race and the first Hot Pursuit event, with touch controls.

Averages over 10 s at render scale 1x; the game's limit is 60 fps:

| Device | In the pack | Alone behind it | Split screen |
|---|---|---|---|
| PC with an Intel Pentium N6000 | 34-50 | 42-59 | 42-47 |
| Redmi Note 11 Pro (Helio G96, Mali-G57) | 53-60 | 59-60 | not tried |

Not checked: a whole race to the finish, the later career, a real pad, real touches, long sessions, other phones, other editions of the disc. There is no online play.

A part of the game not tried yet may reach a function the analysis did not find; the log then has a line `[ICALL] Failed`.

## Install on Android

1. Install the APK from Releases (Android 13 or newer, arm64, Vulkan 1.1).
2. Unpack the disc image of **your own** copy into a folder named `game_files` (`default.xbe` directly inside, 857 MB).
3. **Start the app once first**, so that it makes its own folder, then copy the files:
   `adb push game_files /sdcard/Android/data/local.nfshp2/files/`

No game data is in this repository or in the APK. Saves are in `saves/` beside `game_files`.

Touch: while driving, a stick to steer, GAS, BRAKE, DRIFT (hand brake), HORN (horn, siren), LOOK (behind), RESET, VIEW, UP and DOWN (gears with a manual gearbox) and a cross for the police calls. In menus and in the pause it is an ordinary pad.

## Build

You need your own disc in `game_files/`, Python with `capstone`, CMake and Ninja.

1. `PYTHON=<python with capstone> ./regen.sh --disasm` translates `default.xbe` to C in `src/recomp/gen/`, which is not in the repository.
2. Linux: put SDL2, Vulkan and glslang (static) in `deps/{include,lib}`, then
   `cmake -S . -B build/linux -G Ninja -DCMAKE_BUILD_TYPE=Release && ninja -C build/linux nfshp2`, and run `./build/bin/nfshp2` from this folder.
3. Android: SDL2 and glslang come from Takedawn's `tools/android/fetch-deps.sh`; then `android/build-apk.sh`.

`NFS_PGO=gen` builds a version that records a profile, `use` (the default) compiles after one. The Android profile is `pgo/android.profdata`; the one for GCC belongs to one machine's folders, so make your own.

`run-test.sh` (Linux) plays on a copy of the saves; `android/bench.sh` starts a Quick Race on the phone and measures it, with saves of its own. It needs a saved profile in `build/test/saves/UDATA`.

`NFS_AUTOPILOT=1` lets one of the game's own AI racers drive the player's car, for tests; it is off by default. The game then ends the race after about three minutes, on the first lap, with estimated times.

## What the game needed

- `cvtss2si` rounds to nearest; it used to truncate. The game finds the road's grid cell with it, and with the wrong cell it put the car back every 1.3 s.
- `pushal` and `popal` in the sound code.
- A `CC` byte inside an exception handler's address no longer splits a function in two.
- 16:9 in the game's camera, so the world is not stretched.
- A lock for the game's sound thread, which relied on the console having one processor.
- Speed: the x87 stack behind a pointer, and a profile recorded in play on each platform.
- Functions the analysis does not find (`config/seed_functions.json`).

The game, the renderer, the vertex work and the sound run on separate cores. The renderer sets the pace.

## Thanks to

This port exists because of:

- **[xboxrecomp](https://github.com/sp00nznet/xboxrecomp)** by sp00nznet and its [contributors](xboxrecomp/CONTRIBUTORS.md): the Xbox recompiler and runtime.
- **[Takedawn](https://github.com/xenophobentx/takedawn)** by xenophobentx and contributors: the Burnout 3 port that showed the way, and [its fork of xboxrecomp](https://github.com/xenophobentx/xboxrecomp) with the Vulkan renderer, settings menu, touch controls and Android support used here.
- **[xemu](https://github.com/xemu-project/xemu)**: the sound processor and GPU register code.
- **SDL2, glslang, Dear ImGui**: window, input, shaders and the menu.
- **EA Seattle**: the game.

Written with AI assistance (Claude).

## Licence

MIT, as xboxrecomp ([LICENSE](LICENSE)); the parts from xemu are LGPL-2.1-or-later ([NOTICE](NOTICE)). Not affiliated with or endorsed by Electronic Arts or Microsoft. Need for Speed is a trademark of its owner.
