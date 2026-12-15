# Changelog

## 1.1.0-beta2 (test build, not for public release)

### Added

- **Main, Music and Sound FX volume** in the pause menu's settings (left and right in 10% steps, with a level bar). Main is the old Volume setting. Music and Sound FX scale the sound board's music and effects voices on its two sample chips. At 100% each, the default, the mix is unchanged and matches MAME's Model 1 sound board levels. The FM chip is not split between music and effects, so it follows only the Main volume. Settings saved by 1.0 load with Music and Sound FX at 100%.

### Fixed

- **Sound broken on firmware 4.50** ([#3](https://github.com/JJBurtenshaw/DaytonaUSA-PS5/issues/3)). `sce_sys/param.json` now carries the attribute, kernel and publishing fields from a working 4.x backport. Fix found and tested on a launch PS5 on 4.50 by [marco79cgn](https://github.com/marco79cgn). The title ID, content ID and creation date are unchanged.

  If you already installed 1.0, you can apply the fix without rebuilding: copy the new `sce_sys/param.json` over `/data/homebrew/PPSA98638/sce_sys/param.json` and start the game again.

### Changed

- The builder shows "1.1.0 beta 2" in its title and writes `DAYTONA BUILDER 1.1.0-beta2` at the top of the build log.
- The builder runs with 1.0's `param.json` and installs the game's new one (`builder/param-game.json`) when the build succeeds. In beta 1 the builder ran under the new file's 298 MiB flexible-memory budget, and creating its compile threads failed (EAGAIN, "Could not prepare the ROMs (code 14)").
- On start, the builder opens up its folder's permissions as far as the PS5 allows. If a folder is still read-only (for example after an FTP upload that copied the PC's file modes), it says so and how to fix it, instead of failing with code 11.
- `builder/build-installer.sh` rebuilds the whole installer (PS5 clang and LLD, the builder, the frontend) with one command. See `docs/BUILDING.md`.
- **ROMs are matched by content, not by name.** The builder now finds each of the 30 required ROMs by size, CRC32 and SHA-256 across every zip and loose file in `roms/` (and one level of subfolders), whatever the files are called. Current MAME sets that split the files between `daytona93.zip` and the parent `daytona.zip`, renamed zips, and folders inside zips all work.
- **The builder lists missing or wrong ROMs.** If any required ROM isn't found, the screen shows "Some ROMs are missing or wrong" with each one's name and the CRC32 it needs, and flags files that have the right name but the wrong CRC or size. The same list is written to the build log.
- The preparer's ROM manifest (`ps5-runtime/preparer/rom-manifest.hpp`) is now in the repository, with the script that generates it from the reference zip. It holds names, sizes and hashes only.
- The game `eboot.bin` changes with the new frontend (`kit/frontend/auxiliary-objects/main.o`). Its pins in the builder move to `7846c9df9842ed8255f1f63455e1f285c23b426c1eb9aed838db49ce1f17493c` (signed), `55fe18c37c1dfc1aa9db54b1764f4e4bd14eb14fc57ead2b4c822734acffaa19` (converted) and `713091cb2c4576f1a45f5f7972a8ede0258121facbe996c2cf52e3bba6ebc1b5` (version table zeroed). The release needs the rebuilt `main.o` in the installer's kit.
- The builder's pinned SHA-256 for `sce_sys/param.json` is now `765ba47b614dccf5f85141eef06ef4d5f192dd9c414bdc93fce7586be81d6961`.

## 1.0

First release.
