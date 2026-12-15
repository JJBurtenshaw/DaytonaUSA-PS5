# Changelog

## Unreleased (next version)

### Fixed

- **Sound broken on firmware 4.50** ([#3](https://github.com/JJBurtenshaw/DaytonaUSA-PS5/issues/3)). `sce_sys/param.json` now carries the attribute, kernel and publishing fields from a working 4.x backport. Fix found and tested on a launch PS5 on 4.50 by [marco79cgn](https://github.com/marco79cgn). The title ID, content ID and creation date are unchanged.

  If you already installed 1.0, you can apply the fix without rebuilding: copy the new `sce_sys/param.json` over `/data/homebrew/PPSA98638/sce_sys/param.json` and start the game again.

### Changed

- **ROMs are matched by content, not by name.** The builder now finds each of the 30 required ROMs by size, CRC32 and SHA-256 across every zip and loose file in `roms/` (and one level of subfolders), whatever the files are called. Current MAME sets that split the files between `daytona93.zip` and the parent `daytona.zip`, renamed zips, and folders inside zips all work.
- **The builder lists missing or wrong ROMs.** If any required ROM isn't found, the screen shows "Some ROMs are missing or wrong" with each one's name and the CRC32 it needs, and flags files that have the right name but the wrong CRC or size. The same list is written to the build log.
- The preparer's ROM manifest (`ps5-runtime/preparer/rom-manifest.hpp`) is now in the repository, with the script that generates it from the reference zip. It holds names, sizes and hashes only.
- The builder's pinned SHA-256 for `sce_sys/param.json` is now `765ba47b614dccf5f85141eef06ef4d5f192dd9c414bdc93fce7586be81d6961`. The game `eboot.bin` and its pin do not change.

## 1.0

First release.
