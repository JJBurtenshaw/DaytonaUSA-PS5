# Changelog

## 1.2.0

### Added

- **Logitech G29 steering wheel** (its switch on PS4/PS5). Press its PS button, sign in and turn it a little; the game then finds it by itself, before or during a race. It steers as well as the DualSense: 270 degrees lock to lock at full resolution, without the stick's dead zone and sensitivity. The pedals are analogue, the paddles shift, Cross, Circle, Square and Triangle are the four view buttons, Options is START, and L3 or R3 opens the pause menu. Pushing the DualSense's stick more than half way takes the steering over; turning the wheel takes it back.
- **Force feedback** on the wheel, from the commands the game sends its cabinet's drive board: centring, the pull of a crash or a wall, and the shake of rough ground. It is sent to the wheel over USB, and the wheel's RPM lights come on for a second when it starts. Confirmed on a console.
- Wheel settings in the pause menu, under Settings, Controls: use the wheel or not, rotation (180 to 900 degrees), force feedback strength (0 to 100%, 70% by default), reverse force, and whether the wheel was found and takes force feedback.
- `daytona-wheel-last.txt` in the game's folder logs what the console said about the wheel, for bug reports.

### Changed

- **The settings menu is split into Graphics, Sound and Controls.** Controls has the stick's sensitivity (which was called Steering), its dead zone and the wheel's settings. Reset Defaults still resets everything.
- Settings move to format v7 (22 bytes). Older settings files load with the wheel's defaults.
- The game's pins move to `65406289dccd80acc767a0ba550d2aecf49ab8659e92fc788dc1441b37b7152d` (signed), `6fac883f9a9f2c022a7e82e60c9aaf4eda4e07ddea7366c25009f9793779efd6` (converted) and `0d5921af2d1675422ce219e805fcb09e42529f0ae47916eed893b6a4bdb952bc` (version table zeroed), with the frontend `main.o` `21a22ef1ad25b03ceff7609a0e7197f88bc2c11cb53ab3cd46927c05b544f6f6`.
- `builder/repin-builder.py` makes an installer for a frontend-only change without rebuilding LLVM.

## 1.1.0

### Added

- **Steering dead zone** in the pause menu's settings, under Steering. Left and right step through 0, 5, 8, 10, 15, 20, 25 and 30%. The default, 8%, is the dead zone 1.0 always used. Raise it if the car keeps turning with the stick centred (stick drift). It applies to steering only; the triggers keep 8%. Settings move to format v6 (19 bytes); older settings files load with 8%. The settings rows are 17 px apart so the 14 rows fit.
- **Main, Music and Sound FX volume** in the pause menu's settings (left and right in 10% steps, with a level bar). Main is the old Volume setting. Music and Sound FX scale the sound board's music and effects voices on its two sample chips. At 100% each, the default, the mix is unchanged and matches MAME's Model 1 sound board levels. The FM chip is not split between music and effects, so it follows only the Main volume. Settings saved by 1.0 load with Music and Sound FX at 100%.

### Fixed

- **Sound broken on firmware 4.50** ([#3](https://github.com/JJBurtenshaw/DaytonaUSA-PS5/issues/3)). The game's `sce_sys/param.json` sets `attribute3` to `171966544` (0x0A400050). Everything else is as in 1.0. Fix found and narrowed down to this one value on a launch PS5 on 4.50 by [marco79cgn](https://github.com/marco79cgn). 

  If you already installed 1.0, you can apply the fix without rebuilding: set `"attribute3": 171966544` in `/data/homebrew/PPSA98638/sce_sys/param.json`, or copy the new file over it, and start the game again.

### Changed

- The builder shows "1.1.0" in its title and writes `DAYTONA BUILDER 1.1.0` at the top of the build log.
- The builder runs with 1.0's `param.json` and installs the game's new one (`builder/param-game.json`) when the build succeeds. Under a larger param.json's 298 MiB flexible-memory budget the builder can't create its compile threads.
- On start, the builder opens up its folder's permissions as far as the PS5 allows. If a folder is still read-only (for example after an FTP upload that copied the PC's file modes), it says so and how to fix it, instead of failing with code 11.
- `builder/build-installer.sh` rebuilds the whole installer (PS5 clang and LLD, the builder, the frontend) with one command. See `docs/BUILDING.md`.
- **ROMs are matched by content, not by name.** The builder now finds each of the 30 required ROMs by size, CRC32 and SHA-256 across every zip and loose file in `roms/` (and one level of subfolders), whatever the files are called. Current MAME sets that split the files between `daytona93.zip` and the parent `daytona.zip`, renamed zips, and folders inside zips all work.
- **The builder lists missing or wrong ROMs.** If any required ROM isn't found, the screen shows "Some ROMs are missing or wrong" with each one's name and the CRC32 it needs, and flags files that have the right name but the wrong CRC or size. The same list is written to the build log.
- The preparer's ROM manifest (`ps5-runtime/preparer/rom-manifest.hpp`) is now in the repository, with the script that generates it from the reference zip. It holds names, sizes and hashes only.
- The game `eboot.bin` changes with the new frontend (`kit/frontend/auxiliary-objects/main.o`). Its pins in the builder move to `da0c0b5b3468458937d0e5aa38749db3ae36c9024935c64a5ae356ba145c6f62` (signed), `9781727de13543bc1c3d5ba79cb985d243e4747fbb4d7de8447b561b77d0cab9` (converted) and `ce2be756ffe2947c81e958a706d0887886fa1245f9696432567c1e2fa60aae70` (version table zeroed). The release needs the rebuilt `main.o` in the installer's kit.
- The game's `sce_sys/param.json` is pinned as `84eda2ef4669977477c85d48bc02851a1f47cfee957c2720506e39628302b530`. The builder itself runs with 1.0's (`b93916e6…`).

## 1.0

First release.
