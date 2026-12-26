# Building the installer from source

The installer is one PS5 app (`PPSA98638`). It contains the **builder** (`eboot.bin`), a prebuilt **runtime kit** (renderer, audio, input, startup code) and the files the game needs once it is built. On first launch the builder turns the user's ROMs into the game. No ROM data is in this repository or in the release.

This guide lists what each part is built from and the commands used. The build runs on Ubuntu 24.04 (x86-64), including WSL.

## One command

`builder/build-installer.sh` does every step below and packs the installer zip. The runtime kit isn't in this repository, so it takes the kit from the 1.0 installer and swaps in the rebuilt frontend `main.o` (checked against its expected SHA-256):

```
sudo apt install build-essential cmake ninja-build clang-18 llvm-18 lld clang-tools-18 \
                 zlib1g-dev python3 curl unzip zip xz-utils
builder/build-installer.sh --base /path/to/daytona-installer-1.0.zip --version 1.2b4
```

For 1.1.0 the builder `eboot.bin` comes out as `1d61e5c40ec9c531b3d9ec9471fb8e841cd431b6967c63b3a7db7cbb1a55ec70` with Ubuntu 24.04's clang 18.1.3 and LLD 18.1.3. A different host linker version may give a different hash, which is fine. What matters is the check on the console: the build log must say `QUALIFIED_MATCH YES`.

The first run takes several hours, almost all of it cross-building LLVM; later runs reuse that work (in `~/daytona-build`, or `--work DIR`). The zip is written to `~/daytona-build/out/`. The builder is linked with the same linker script, libc wrappers and startup objects as the game, from the kit's `link.rsp` (see `builder/make-builder-rsp.py`).

## 1. Toolchain

- ps5-payload-sdk v0.42 and the pacbrew repo v0.40.2 (URLs and SHA-256 in `ps5-runtime/runtime/dependencies.lock.json`).
- Host LLVM 18.1.3 and 21.1.8 (`llvm-tblgen` and `clang-tblgen` only, for cross-building).

## 2. clang 18 and LLD 21 for the PS5

Download `llvm-project-18.1.3.src.tar.xz` and `llvm-project-21.1.8.src.tar.xz` from the LLVM releases, then apply:

```
patch -p1 -d llvm-project-18.1.3.src < builder/patches/llvm-18.1.3-ps5.patch
patch -p1 -d llvm-project-21.1.8.src < builder/patches/llvm-21.1.8-ps5.patch
```

The patches fix alignment of empty base classes under the PS ABI (`SmallVector`, `TrailingObjects`), turn off `mmap` in `MemoryBuffer`, and mark the clang version string. Configure each with the SDK toolchain file:

```
cmake -G Ninja ../llvm-project-18.1.3.src/llvm \
  -DCMAKE_TOOLCHAIN_FILE=$PS5_PAYLOAD_SDK/toolchain/prospero.cmake \
  -DCMAKE_BUILD_TYPE=Release -DLLVM_ENABLE_PROJECTS="clang;lld" \
  -DLLVM_TARGETS_TO_BUILD=X86 -DLLVM_HOST_TRIPLE=x86_64-sie-ps5 \
  -DLLVM_DEFAULT_TARGET_TRIPLE=x86_64-sie-ps5 -DLLVM_ENABLE_THREADS=ON \
  -DLLVM_ENABLE_PLUGINS=OFF -DLLVM_ENABLE_TERMINFO=OFF -DLLVM_ENABLE_ZLIB=OFF \
  -DLLVM_ENABLE_ZSTD=OFF -DLLVM_ENABLE_LIBXML2=OFF -DLLVM_ENABLE_BACKTRACES=OFF \
  -DLLVM_TABLEGEN=<host18>/bin/llvm-tblgen -DCLANG_TABLEGEN=<host18>/bin/clang-tblgen
ninja clang lld
```

LLD 21 is built the same way. Its LLD entry point is `builder/src/lld_entry.cpp`.

## 3. Builder app

Sources are in `builder/src/`:

- `builder-main.cpp`: the build pipeline, install, clean-up and verification.
- `progress.c`, `progress.h` and `stb_easy_font.h`: the progress screen.
- `shims.c`, `bump.c` and `sha256.h`: libc shims, the allocator and hashing.
- `cc1_template.inc`: the fixed clang command line.

Compile with the SDK's `prospero-clang`:

```
prospero-clang++ -std=c++17 -O2 -fno-rtti -I<llvm18>/llvm/include -I<ps5-18>/include -c builder-main.cpp
prospero-clang -O2 -c progress.c shims.c
```

Link the result with:

- `cc1_main.cpp.o` and the LLVM and clang static libraries from step 2;
- LLD 21 (as one relocatable object);
- `third_party/ps5-native-tool` (`native_app_builder`, `elf_object`, `sce_module_writer`, `self_container`);
- the generator objects listed in `SOURCE_MAP.md`.

Then convert and sign:

```
ps5-native-tool link --in app.elf --out eboot.elf --module-sdk 0x02000009 --companion-sdk 0x08050001
ps5-native-tool self --sign --in eboot.elf --out eboot.bin --magic 0x1D3D154F
```

## 4. Runtime kit

The kit's objects come from `ps5-runtime/`:

- `host/`: the recompiler runtime and extern libraries.
- `snapshots/`: the PS5 platform, sound, engine, frontend, Vulkan and app layers, one folder per milestone.
- `sdl-recipe/`: SDL2.
- `stubs/`.

Dependencies are fetched by `ps5-runtime/runtime/tools/setup-native-dependencies.sh` at the versions pinned in `dependencies.lock.json`.

### Frontend (`kit/frontend/auxiliary-objects/main.o`)

The game's frontend (pause menu, settings, audio mix) is `ps5-runtime/snapshots/D06E4/frontend/demo/main.cpp`. It is built with Ubuntu's clang 18.1.3 against ps5-payload-sdk v0.42 and SDL2 from pacbrew v0.40.2 (both pinned in `ps5-runtime/runtime/dependencies.lock.json`). With these flags the 1.0 `main.o` rebuilds byte for byte:

```
S=ps5-runtime/snapshots
clang++-18 -target x86_64-sie-ps5 -fvisibility-nodllstorageclass=default -isysroot $SDK \
  -isystem $SDK/target/include/c++/v1 -isystem $SDK/target/include \
  -fno-stack-protector -fno-plt -femulated-tls \
  -I$S/D06E4/frontend/demo -I$S/D06E4/frontend -I$S/D06E4/frontend/platform -I$S/D05G4G4 \
  -I$S/D06E3/snapshot/source/src -isystem $S/D06E3/snapshot/source/extern/ymfm/src \
  -I$S/D06E3/snapshot/source/extern/softfloat/source/include -isystem $S/D06E3/snapshot/source/extern/lzma/C \
  -I$PACBREW/opt/ps5-payload-sdk/target/user/homebrew/include/SDL2 \
  -std=c++20 -fexceptions -fcxx-exceptions -O3 \
  -fno-fast-math -ffp-contract=off -fdenormal-fp-math=ieee,ieee \
  -DM2_AUDIO_BUFFER_REUSE=1 -DM2_CALLBACK_SLOT_REUSE=1 -DM2_RASTER_ORDER_REUSE=1 -DM2_RASTER_SHADE_CACHE=1 \
  -DLITTLEENDIAN=1 -DSOFTFLOAT_FAST_INT64 -DTHREAD_LOCAL=__thread \
  -c $S/D06E4/frontend/demo/main.cpp -o main.o
```

A change to the frontend changes the game's `eboot.bin`, so its pins in `builder/src/builder-main.cpp` (and the table below) must move with it. They can be worked out off the console: link the kit with the builder's `link.rsp` using stock LLD 21.1.8 and a set of console-compiled `out/*.o`, run `ps5-native-tool link` with `native-convert.args`, zero the version table after the `eboot.elf` PATH record, then `ps5-native-tool self --sign` with `native-sign.args`. Done with the 1.0 kit, this gives exactly the 1.0 pins.

When only the frontend changed, `builder/repin-builder.py` puts the new `main.o` and pins into the last released installer in seconds, with no LLVM build. 1.2 beta 3 was made that way from 1.1.0.

The racing wheel has host tests, which run it against a fake libScePad and USB device: `ps5-runtime/snapshots/D06E4/frontend/tests/run.sh <SDL2 include folder>`.

## 5. libc.prx

`sce_module/libc.prx` is built by `third_party/ps5-native-tool/libc_builder.cpp`. For the release, its SDK version table is zeroed and the module is then signed:

```
ps5-native-tool self --sign --in libc-zeroed.prx --out libc.prx
```

The builder applies the same step to the game's `eboot.elf` on the console.

## Expected hashes (next release)

The builder checks these on the console and refuses to install on a mismatch:

| File | SHA-256 |
| --- | --- |
| Game `eboot.elf` after convert | `937fae701c2a2e30f4b14b5decb1710beb83f8459385e84b5d8df6cc4f0e147d` |
| Game `eboot.elf` after zeroing the version table | `d17050b3af46c7411b44c695c853464b9a8c9d0b90323b7a39d3014cabee69de` |
| Game `eboot.bin` (built on the PS5) | `dee95d8a8572affb62637a95f8774cd82dc81430f11972f1a8c3de567cd6e51d` |
| Game `sce_module/libc.prx` | `8a29784545983fffd7428446912711ec4e269672673e2d281612d3dbf4c39e88` |

## Permissions

The PS5 will only start `eboot.bin` if its execute bit is set. The builder sets the whole title folder to 0777 after installing.
