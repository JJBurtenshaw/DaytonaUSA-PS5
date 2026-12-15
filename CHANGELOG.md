# Changelog

## Unreleased (next version)

### Added

- **Main, Music and Sound FX volume** in the pause menu's settings (left and right in 10% steps, with a level bar). Main is the old Volume setting. Music and Sound FX scale the sound board's music and effects voices on its two sample chips. At 100% each, the default, the mix is unchanged and matches MAME's Model 1 sound board levels. The FM chip is not split between music and effects, so it follows only the Main volume. Settings saved by 1.0 load with Music and Sound FX at 100%.

### Fixed

- **Sound broken on firmware 4.50** ([#3](https://github.com/JJBurtenshaw/DaytonaUSA-PS5/issues/3)). `sce_sys/param.json` now carries the attribute, kernel and publishing fields from a working 4.x backport. Fix found and tested on a launch PS5 on 4.50 by [marco79cgn](https://github.com/marco79cgn). The title ID, content ID and creation date are unchanged.

  If you already installed 1.0, you can apply the fix without rebuilding: copy the new `sce_sys/param.json` over `/data/homebrew/PPSA98638/sce_sys/param.json` and start the game again.

### Changed

- The game `eboot.bin` changes with the new frontend (`kit/frontend/auxiliary-objects/main.o`). Its pins in the builder move to `7846c9df9842ed8255f1f63455e1f285c23b426c1eb9aed838db49ce1f17493c` (signed), `55fe18c37c1dfc1aa9db54b1764f4e4bd14eb14fc57ead2b4c822734acffaa19` (converted) and `713091cb2c4576f1a45f5f7972a8ede0258121facbe996c2cf52e3bba6ebc1b5` (version table zeroed). The release needs the rebuilt `main.o` in the installer's kit.
- The builder's pinned SHA-256 for `sce_sys/param.json` is now `765ba47b614dccf5f85141eef06ef4d5f192dd9c414bdc93fce7586be81d6961`. That change on its own does not touch the game `eboot.bin`.

## 1.0

First release.
