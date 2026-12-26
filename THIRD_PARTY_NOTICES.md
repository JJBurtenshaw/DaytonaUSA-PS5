# Third-party notices

Daytona PS5 Recomp is released under GPL-3.0-or-later (see `LICENSE`). It includes or links the components below, which keep their own licences. Their full licence texts are in the folders named.

| Component | Used for | Licence | Source in this repo |
| --- | --- | --- | --- |
| daytona-arcade-recomp (commit de1fc57) | Recompiler, generators, i960/TGP/sound runtime | BSD-3-Clause, Copyright (c) 2026 Ben Templeman and contributors | `third_party/daytona-arcade-recomp/` (see its `LICENSE` and `THIRD_PARTY.md`) |
| MAME (code transplanted into the recompiler) | Model 2 hardware behaviour | BSD-3-Clause | as above, `THIRD_PARTY.md` |
| ps5-native-tool (BlackBearRevived ps5-native-app-boilerplate, commit 3aa44e2) | Converting and signing `eboot.bin`, app startup code | GPL-3.0-or-later | `third_party/ps5-native-tool/` |
| LLVM / clang 18.1.3 and LLD 21.1.8 | Compiler and linker that run on the PS5 | Apache-2.0 WITH LLVM-exception | upstream release tarballs, plus `builder/patches/` |
| libc++, libc++abi, libunwind (ps5-payload-sdk) | C++ runtime | Apache-2.0 WITH LLVM-exception | upstream ps5-payload-sdk |
| Mesa RADV | Vulkan renderer | MIT | ps5-payload-dev pacbrew v0.40.2, pinned in `ps5-runtime/runtime/dependencies.lock.json` |
| SDL2 | Audio, input, windowing | zlib | built by `ps5-runtime/sdl-recipe/` |
| libiconv | Character conversion | LGPL-2.1-or-later | ps5-payload-dev pacbrew v0.40.2 (pinned as above; upstream source at https://ftp.gnu.org/pub/gnu/libiconv/) |
| ymfm | Sound chip emulation | BSD-3-Clause | `ps5-runtime/host/extern/ymfm/` |
| Berkeley SoftFloat 3 | i960 floating point | BSD-3-Clause | `ps5-runtime/host/extern/softfloat/` |
| zlib 1.3.2 | ROM preparation | zlib | pinned in `ps5-runtime/runtime/dependencies.lock.json` |
| 7-Zip LZMA SDK (C files) | ROM import | Public domain | `ps5-runtime/host/extern/lzma/` |
| stb_easy_font | Builder progress text | Public domain / MIT | `builder/src/stb_easy_font.h` |
| WheelSupport (Shadow1363, https://github.com/Shadow1363/WheelSupport) and VIVR (thenayr, https://github.com/thenayr/vivr) | How the console reports a G29 wheel; VIVR's USB force feedback, which follows OmniPad-PS5 (https://github.com/diegobarbosaa/OmniPad-PS5) | GPL-3.0-or-later (WheelSupport), GPL-3.0 (VIVR) | `ps5-runtime/snapshots/D06E4/frontend/platform/ps5_wheel.hpp`, `ps5_wheel_usb.hpp`, by way of Supermodel-PS5 |
| OutRunners-PS5 glyphs | Menu font | BSD-3-Clause | `ps5-runtime/snapshots/D06E4/frontend/` |

`sce_module/libc.prx` is built from the ps5-native-tool libc builder (GPL-3.0-or-later). The release copy has its SDK version table zeroed and is then signed; `docs/BUILDING.md` describes that step.

SEGA, Daytona USA and Model 2 are trademarks of SEGA. This project is not affiliated with or endorsed by SEGA, and contains no game code or data.
