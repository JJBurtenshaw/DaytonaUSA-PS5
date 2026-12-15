# Changelog

## Unreleased (next version)

### Fixed

- **Sound broken on firmware 4.50** ([#3](https://github.com/JJBurtenshaw/DaytonaUSA-PS5/issues/3)). `sce_sys/param.json` now carries the attribute, kernel and publishing fields from a working 4.x backport. Fix found and tested on a launch PS5 on 4.50 by [marco79cgn](https://github.com/marco79cgn). The title ID, content ID and creation date are unchanged.

  If you already installed 1.0, you can apply the fix without rebuilding: copy the new `sce_sys/param.json` over `/data/homebrew/PPSA98638/sce_sys/param.json` and start the game again.

### Changed

- The builder's pinned SHA-256 for `sce_sys/param.json` is now `765ba47b614dccf5f85141eef06ef4d5f192dd9c414bdc93fce7586be81d6961`. The game `eboot.bin` and its pin do not change.

## 1.0

First release.
