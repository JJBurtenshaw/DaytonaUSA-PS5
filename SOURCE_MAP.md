# Source map

This file maps each binary in the release to its source in this repository.

## Builder (`eboot.bin` in the installer)

| Linked object | Source |
| --- | --- |
| builder pipeline, progress screen, shims, allocator | `builder/src/` |
| app startup (`app_crt`, `app_cpp_runtime`) | `third_party/ps5-native-tool/app_crt.cpp`, `app_cpp_runtime.cpp` |
| generators 00–03 (i960, TGP and sound code generation, unity builds) | `third_party/daytona-arcade-recomp/tools/m2recomp`, `m2tgprecomp`, `m2sndrecomp`, `tools/common` |
| i960 00–04 (`isa`, `decode`, `reach`, `fp`, `gen_table`) | `third_party/daytona-arcade-recomp/src/i960/` |
| i960 SoftFloat library | `ps5-runtime/host/extern/softfloat/` |
| importer and its 7-Zip library | `third_party/daytona-arcade-recomp/tools/m2import`, `ps5-runtime/host/extern/lzma/` |
| preparer (`native-prepare`, zlib) | `ps5-runtime/preparer/native-prepare.cpp`, zlib 1.3.2 |
| clang 18 (`cc1_main` and libraries) | LLVM 18.1.3 + `builder/patches/llvm-18.1.3-ps5.patch` |
| LLD 21 | LLVM 21.1.8 + `builder/patches/llvm-21.1.8-ps5.patch`, `builder/src/lld_entry.cpp` |
| convert and sign | `third_party/ps5-native-tool/` |
| libc++, libunwind, platform library | ps5-payload-sdk v0.42 |

## Runtime kit (`builder/kit/` in the installer)

| Folder | Source |
| --- | --- |
| `kit/thirdparty` | dependencies pinned in `ps5-runtime/runtime/dependencies.lock.json`; SDL2 from `ps5-runtime/sdl-recipe/` |
| `kit/sdk` | ps5-payload-sdk v0.42 |
| `kit/platform`, `kit/sound`, `kit/engine`, `kit/frontend`, `kit/vulkan`, `kit/app`, `kit/sdl` | `ps5-runtime/snapshots/` (one folder per milestone) and `ps5-runtime/host/src/` |

## Other installed files

| File | Source |
| --- | --- |
| `sce_module/libc.prx` | `third_party/ps5-native-tool/libc_builder.cpp`, version table zeroed, then signed |
| `sce_sys/param.json`, icons | made for this project |
