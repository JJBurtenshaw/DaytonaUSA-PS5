# Building the installer from source

The installer is one PS5 app (`PPSA98638`). It contains the **builder** (`eboot.bin`), a prebuilt **runtime kit** (renderer, audio, input, startup code) and the files the game needs once it is built. On first launch the builder turns the user's ROMs into the game. No ROM data is in this repository or in the release.

This guide lists what each part is built from and the commands used for release 1.0. The build was done on Ubuntu 24.04 (x86-64). It is a manual process, not a one-command script.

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

## 5. libc.prx

`sce_module/libc.prx` is built by `third_party/ps5-native-tool/libc_builder.cpp`. For the release, its SDK version table is zeroed and the module is then signed:

```
ps5-native-tool self --sign --in libc-zeroed.prx --out libc.prx
```

The builder applies the same step to the game's `eboot.elf` on the console.

## Expected hashes (release 1.0)

The builder checks these on the console and refuses to install on a mismatch:

| File | SHA-256 |
| --- | --- |
| Game `eboot.bin` (built on the PS5) | `9397efb68d86a1ee56daff2cd5051d6b5980d295f066bc1e92a29f9691a31f98` |
| Game `sce_module/libc.prx` | `8a29784545983fffd7428446912711ec4e269672673e2d281612d3dbf4c39e88` |

## Permissions

The PS5 will only start `eboot.bin` if its execute bit is set. The builder sets the whole title folder to 0777 after installing.
