#!/usr/bin/env bash
# Builds the Daytona USA PS5 installer from this repository on Ubuntu 24.04 (x86-64),
# including WSL. It cross-builds clang 18 and LLD 21 for the PS5, compiles and links
# the builder (eboot.bin), and packs the installer zip.
#
# The runtime kit (the prebuilt renderer, audio and so on) is not in the repository,
# so the script takes it from the 1.0 installer zip and swaps in the rebuilt frontend.
# No ROM data is used or produced.
#
#   builder/build-installer.sh --base /path/to/daytona-installer-1.0.zip [--work DIR] [--version 1.1.0-beta2]
#
# The first run takes several hours, almost all of it building LLVM. Later runs reuse
# that work: delete DIR/stamps to start again. Needs these Ubuntu packages:
#   sudo apt install build-essential cmake ninja-build clang-18 llvm-18 lld clang-tools-18 \
#                    zlib1g-dev python3 curl unzip zip xz-utils
set -euo pipefail

REPO="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
WORK="$HOME/daytona-build"
BASE_ZIP=""
VERSION="1.1.0-beta2"
JOBS="$(nproc)"
while [ $# -gt 0 ]; do
  case "$1" in
    --base) BASE_ZIP="$(realpath "$2")"; shift 2;;
    --work) WORK="$2"; shift 2;;
    --version) VERSION="$2"; shift 2;;
    --jobs) JOBS="$2"; shift 2;;
    *) echo "unknown option: $1" >&2; exit 2;;
  esac
done
[ -n "$BASE_ZIP" ] && [ -f "$BASE_ZIP" ] || { echo "give the 1.0 installer zip with --base" >&2; exit 2; }
mkdir -p "$WORK" && WORK="$(realpath "$WORK")"
DL="$WORK/downloads"; ST="$WORK/stamps"; OBJ="$WORK/obj"; OUT="$WORK/out"
mkdir -p "$DL" "$ST" "$OBJ" "$OUT"
log(){ printf '\n== %s\n' "$*"; }
done_(){ touch "$ST/$1"; }
is_done(){ [ -f "$ST/$1" ]; }

# ---- 0. host tools -----------------------------------------------------------
for t in clang-18 clang++-18 llvm-config-18 ld.lld cmake ninja curl unzip zip python3 xz; do
  command -v "$t" >/dev/null || { echo "missing host tool: $t (see the apt line at the top of this script)" >&2; exit 2; }
done
HOST18="$(llvm-config-18 --bindir)"
[ -x "$HOST18/llvm-tblgen" ] && [ -x "$HOST18/clang-tblgen" ] || { echo "need llvm-tblgen and clang-tblgen 18 (packages llvm-18, clang-tools-18)" >&2; exit 2; }
[ -f /usr/include/zlib.h ] || { echo "need zlib1g-dev" >&2; exit 2; }
# The SDK wrappers pick the newest llvm-config they find; pin them to 18, which the
# release was built with.
export LLVM_CONFIG="$(command -v llvm-config-18)"

# ---- 1. downloads (pinned) ---------------------------------------------------
fetch(){ # url sha256
  local f="$DL/$(basename "$1")"
  if [ ! -f "$f" ] || ! echo "$2  $f" | sha256sum -c --status; then
    echo "downloading $(basename "$1")"; curl -fL --retry 3 -o "$f.part" "$1"; mv "$f.part" "$f"
  fi
  echo "$2  $f" | sha256sum -c --status || { echo "checksum mismatch: $f" >&2; exit 1; }
}
log "1. Downloads"
fetch https://github.com/ps5-payload-dev/sdk/releases/download/v0.42/ps5-payload-sdk.zip 8cfbc7cd5811e719eb4f0c47eea668d3dc7b40bc8ab11c4a5031d40c23ec02da
fetch https://github.com/ps5-payload-dev/pacbrew-repo/releases/download/v0.40.2/ps5-payload-dev.tar.gz a85f65de418a8e6a898c6c3e3c870d50fff7618a200e4dd59ea9692af6ecec4d
fetch https://github.com/llvm/llvm-project/releases/download/llvmorg-18.1.3/llvm-project-18.1.3.src.tar.xz 2929f62d69dec0379e529eb632c40e15191e36f3bd58c2cb2df0413a0dc48651
fetch https://github.com/llvm/llvm-project/releases/download/llvmorg-21.1.8/llvm-project-21.1.8.src.tar.xz 4633a23617fa31a3ea51242586ea7fb1da7140e426bd62fc164261fe036aa142
fetch https://github.com/madler/zlib/releases/download/v1.3.2/zlib-1.3.2.tar.gz bb329a0a2cd0274d05519d61c667c062e06990d72e125ee2dfa8de64f0119d16

SDK="$WORK/sdk/ps5-payload-sdk"; PACBREW="$WORK/pacbrew"
if ! is_done unpack; then
  log "Unpacking"
  rm -rf "$WORK/sdk" "$PACBREW" "$WORK/llvm-18" "$WORK/llvm-21" "$WORK/zlib"
  mkdir -p "$WORK/sdk" "$PACBREW" "$WORK/zlib"
  unzip -q "$DL/ps5-payload-sdk.zip" -d "$WORK/sdk"
  tar xzf "$DL/ps5-payload-dev.tar.gz" -C "$PACBREW"
  tar xzf "$DL/zlib-1.3.2.tar.gz" -C "$WORK/zlib" --strip-components=1
  mkdir -p "$WORK/llvm-18" "$WORK/llvm-21"
  tar xJf "$DL/llvm-project-18.1.3.src.tar.xz" -C "$WORK/llvm-18" --strip-components=1
  tar xJf "$DL/llvm-project-21.1.8.src.tar.xz" -C "$WORK/llvm-21" --strip-components=1
  patch -s -p1 -d "$WORK/llvm-18" < "$REPO/builder/patches/llvm-18.1.3-ps5.patch"
  patch -s -p1 -d "$WORK/llvm-21" < "$REPO/builder/patches/llvm-21.1.8-ps5.patch"
  done_ unpack
fi
CC="$SDK/bin/prospero-clang"; CXX="$SDK/bin/prospero-clang++"
# The SDK has no libm or libatomic (both live in its libc); CMake's checks ask for them.
FAKE="$WORK/fakelibs"; mkdir -p "$FAKE"
[ -f "$FAKE/libm.a" ] || { "$SDK/bin/prospero-ar" rc "$FAKE/libm.a"; cp "$FAKE/libm.a" "$FAKE/libatomic.a"; }

# ---- 2. clang 18 and LLD 21 for the PS5 -------------------------------------
PS5_CMAKE=(-G Ninja -DCMAKE_TOOLCHAIN_FILE="$SDK/toolchain/prospero.cmake" -DCMAKE_BUILD_TYPE=Release
  -DLLVM_TARGETS_TO_BUILD=X86 -DLLVM_HOST_TRIPLE=x86_64-sie-ps5 -DLLVM_DEFAULT_TARGET_TRIPLE=x86_64-sie-ps5
  -DLLVM_ENABLE_THREADS=ON -DLLVM_ENABLE_PLUGINS=OFF -DLLVM_ENABLE_TERMINFO=OFF -DLLVM_ENABLE_ZLIB=OFF
  -DLLVM_ENABLE_ZSTD=OFF -DLLVM_ENABLE_LIBXML2=OFF -DLLVM_ENABLE_BACKTRACES=OFF
  -DCMAKE_EXE_LINKER_FLAGS="-L$FAKE" -DLLVM_INCLUDE_TESTS=OFF -DLLVM_INCLUDE_BENCHMARKS=OFF
  -DLLVM_INCLUDE_EXAMPLES=OFF -DCMAKE_VERBOSE_MAKEFILE=OFF)
B18="$WORK/ps5-18"; B21="$WORK/ps5-21"; H21="$WORK/host-21"
CLANG_LIBS=(LLVMX86CodeGen LLVMX86AsmParser LLVMX86Desc LLVMX86Disassembler LLVMX86Info LLVMAnalysis LLVMCodeGen
  LLVMCore LLVMipo LLVMAggressiveInstCombine LLVMInstCombine LLVMInstrumentation LLVMMC LLVMMCParser LLVMObjCARCOpts
  LLVMOption LLVMScalarOpts LLVMSupport LLVMTargetParser LLVMTransformUtils LLVMVectorize clangBasic clangCodeGen
  clangDriver clangFrontend clangFrontendTool clangSerialization LLVMAsmPrinter LLVMGlobalISel LLVMSelectionDAG
  LLVMMCDisassembler LLVMCoverage LLVMFrontendDriver LLVMLTO LLVMExtensions LLVMPasses LLVMCodeGenTypes LLVMCFGuard
  LLVMIRPrinter LLVMTarget LLVMCoroutines LLVMBitWriter LLVMLinker LLVMHipStdPar clangExtractAPI clangRewriteFrontend
  clangARCMigrate clangStaticAnalyzerFrontend clangStaticAnalyzerCheckers clangStaticAnalyzerCore clangCrossTU
  clangIndex LLVMWindowsDriver clangParse clangSema clangAnalysis clangASTMatchers LLVMFrontendHLSL clangAPINotes
  clangEdit clangSupport clangAST clangFormat clangToolingInclusions clangToolingCore clangRewrite clangLex
  LLVMFrontendOpenMP LLVMFrontendOffloading LLVMProfileData LLVMSymbolize LLVMDebugInfoDWARF LLVMDebugInfoPDB
  LLVMDebugInfoMSF LLVMDebugInfoBTF LLVMObject LLVMDebugInfoCodeView LLVMIRReader LLVMBitReader LLVMAsmParser
  LLVMTextAPI LLVMRemarks LLVMBitstreamReader LLVMBinaryFormat LLVMDemangle)
LLD_LIBS=(lldELF lldCommon LLVMX86CodeGen LLVMAsmPrinter LLVMX86AsmParser LLVMX86Desc LLVMX86Disassembler
  LLVMMCDisassembler LLVMX86Info LLVMLTO LLVMExtensions LLVMPasses LLVMCFGuard LLVMGlobalISel LLVMSelectionDAG
  LLVMCodeGen LLVMCGData LLVMObjCARCOpts LLVMTarget LLVMCodeGenTypes LLVMIRPrinter LLVMCoroutines LLVMipo
  LLVMBitWriter LLVMInstrumentation LLVMLinker LLVMFrontendOpenMP LLVMScalarOpts LLVMAggressiveInstCombine
  LLVMInstCombine LLVMFrontendOffloading LLVMObjectYAML LLVMFrontendAtomic LLVMFrontendDirective LLVMHipStdPar
  LLVMVectorize LLVMTransformUtils LLVMSandboxIR LLVMAnalysis LLVMProfileData LLVMSymbolize LLVMDebugInfoPDB
  LLVMDebugInfoCodeView LLVMDebugInfoMSF LLVMDebugInfoGSYM LLVMDebugInfoDWARF LLVMDebugInfoDWARFLowLevel LLVMObject
  LLVMTextAPI LLVMMCParser LLVMMC LLVMIRReader LLVMBitReader LLVMAsmParser LLVMCore LLVMRemarks LLVMBitstreamReader
  LLVMBinaryFormat LLVMTargetParser LLVMDebugInfoBTF LLVMOption LLVMSupport LLVMDemangle)

if ! is_done clang18; then
  log "2a. clang 18 for the PS5 (the longest step)"
  mkdir -p "$B18"
  (cd "$B18" && cmake "$WORK/llvm-18/llvm" "${PS5_CMAKE[@]}" -DLLVM_ENABLE_PROJECTS=clang -DCLANG_INCLUDE_TESTS=OFF \
      -DLLVM_TABLEGEN="$HOST18/llvm-tblgen" -DCLANG_TABLEGEN="$HOST18/clang-tblgen" >/dev/null \
   && ninja -j"$JOBS" "${CLANG_LIBS[@]}" tools/clang/tools/driver/CMakeFiles/clang.dir/cc1_main.cpp.o)
  done_ clang18
fi
if ! is_done host21; then
  log "2b. llvm-tblgen 21 for the host"
  mkdir -p "$H21"
  (cd "$H21" && cmake -G Ninja "$WORK/llvm-21/llvm" -DCMAKE_BUILD_TYPE=Release -DLLVM_TARGETS_TO_BUILD=X86 \
      -DLLVM_INCLUDE_TESTS=OFF -DLLVM_INCLUDE_BENCHMARKS=OFF -DCMAKE_C_COMPILER=clang-18 -DCMAKE_CXX_COMPILER=clang++-18 >/dev/null \
   && ninja -j"$JOBS" llvm-tblgen)
  done_ host21
fi
if ! is_done lld21; then
  log "2c. LLD 21 for the PS5"
  mkdir -p "$B21"
  (cd "$B21" && cmake "$WORK/llvm-21/llvm" "${PS5_CMAKE[@]}" -DLLVM_ENABLE_PROJECTS=lld -DLLVM_INCLUDE_UTILS=OFF \
      -DLLVM_TABLEGEN="$H21/bin/llvm-tblgen" -DLLVM_NATIVE_TOOL_DIR="$H21/bin" >/dev/null \
   && ninja -j"$JOBS" "${LLD_LIBS[@]}")
  done_ lld21
fi

# ---- 3. LLD 21 as one object --------------------------------------------------
# Everything in it except ps5_lld_link is made local, and its COMDAT groups are
# dropped, so LLVM 21 cannot clash with the LLVM 18 that clang uses.
if ! is_done lldobj; then
  log "3. LLD 21 as one relocatable object"
  "$CXX" -std=c++17 -O2 -fno-rtti -fno-exceptions -w -I"$WORK/llvm-21/lld/include" -I"$WORK/llvm-21/llvm/include" \
    -I"$B21/include" -I"$B21/tools/lld/include" -c "$REPO/builder/src/lld_entry.cpp" -o "$OBJ/lld_entry.o"
  ld.lld -r -o "$OBJ/lld21-partial.o" "$OBJ/lld_entry.o" --start-group $(printf "$B21/lib/lib%s.a " "${LLD_LIBS[@]}") --end-group
  "$HOST18/llvm-objcopy" --remove-section=.group --keep-global-symbol=ps5_lld_link "$OBJ/lld21-partial.o" "$OBJ/lld21.o"
  rm -f "$OBJ/lld21-partial.o"
  done_ lldobj
fi

# ---- 4. builder objects -------------------------------------------------------
log "4. Compiling the builder"
T="$REPO/third_party/daytona-arcade-recomp"; X="$REPO/ps5-runtime/host/extern"; NT="$REPO/third_party/ps5-native-tool"
EXC=(-fexceptions -fcxx-exceptions)
rm -rf "$OBJ/b" && mkdir -p "$OBJ/b"
cd "$OBJ/b"
"$CXX" -std=c++17 -O2 -fno-rtti -fno-exceptions -w -I"$WORK/llvm-18/llvm/include" -I"$B18/include" \
  -I"$REPO/ps5-runtime/snapshots/D06E4/frontend/demo" -c "$REPO/builder/src/builder-main.cpp" -o builder-main.o
# bump.c (a diagnostic allocator) is not linked: the builder uses libps5platform's heap, as 1.0 did.
for f in progress shims; do "$CC" -O2 -w -c "$REPO/builder/src/$f.c" -o "$f.o"; done
for f in adler32 crc32 deflate infback inffast inflate inftrees trees zutil compress uncompr; do
  "$CC" -O2 -w -DHAVE_UNISTD_H -c "$WORK/zlib/$f.c" -o "zlib_$f.o"; done
"$CXX" -std=c++20 -O2 "${EXC[@]}" -w -I"$WORK/zlib" -I"$NT" -I"$REPO/ps5-runtime/preparer" \
  -Dmain=d08_prepare_standalone_main -c "$REPO/ps5-runtime/preparer/native-prepare.cpp" -o native-prepare.o
for f in elf_object sce_module_writer self_container; do
  "$CXX" -std=c++20 -O2 "${EXC[@]}" -w -I"$WORK/zlib" -c "$NT/$f.cpp" -o "nt_$f.o"; done
"$CXX" -std=c++20 -O2 "${EXC[@]}" -w -I"$WORK/zlib" -Dmain=ps5_native_tool_main -c "$NT/native_app_builder.cpp" -o nt_native_app_builder.o
GENF=(-std=c++20 -O2 "${EXC[@]}" -w -I"$T/src" -I"$X/softfloat/source/include" -isystem "$X/lzma/C"
  -DSOFTFLOAT_FAST_INT64 -DLITTLEENDIAN=1 -DTHREAD_LOCAL=__thread -DM2_HAVE_7Z)
"$CXX" "${GENF[@]}" -Dmain=d08_import_main -c "$T/tools/m2import/main.cpp" -o gen_m2import.o
"$CXX" "${GENF[@]}" -Dmain=d08_tgp_main -c "$T/tools/m2tgprecomp/main.cpp" -o gen_m2tgprecomp.o
"$CXX" "${GENF[@]}" -Dmain=d08_snd_main -c "$T/tools/m2sndrecomp/main.cpp" -o gen_m2sndrecomp.o
"$CXX" "${GENF[@]}" -Dmain=d08_i960_main -c "$T/tools/m2recomp/main.cpp" -o gen_m2recomp.o
for f in runtime/rom_import runtime/archive runtime/zip i960/isa i960/decode i960/reach i960/fp m68k/decode m68k/reach; do
  "$CXX" "${GENF[@]}" -c "$T/src/$f.cpp" -o "rt_${f//\//_}.o"; done
for s in $(grep -o 'source/[A-Za-z0-9_/-]*\.c' "$T/cmake/softfloat_sources.cmake"); do
  "$CC" -std=c11 -O2 -w -I"$X/softfloat/source/include" -I"$T/cmake/softfloat-portable" -I"$X/softfloat/source/8086-SSE" \
    -DSOFTFLOAT_ROUND_ODD -DSOFTFLOAT_FAST_DIV32TO16 -DSOFTFLOAT_FAST_DIV64TO32 -DSOFTFLOAT_FAST_INT64 -DLITTLEENDIAN=1 \
    -DTHREAD_LOCAL=_Thread_local -c "$X/softfloat/$s" -o "sf_$(basename "$s" .c).o"; done
for f in 7zArcIn 7zDec 7zBuf 7zCrc 7zCrcOpt 7zStream 7zAlloc Alloc LzmaDec Lzma2Dec Bra Bra86 BraIA64 Bcj2 Delta CpuArch Ppmd7 Ppmd7Dec; do
  "$CC" -O2 -w -DZ7_PPMD_SUPPORT -c "$X/lzma/C/$f.c" -o "lz_$f.o"; done

# ---- 5. frontend main.o (the only kit object that changed since 1.0) ---------
log "5. Frontend main.o"
S="$REPO/ps5-runtime/snapshots"
clang++-18 -target x86_64-sie-ps5 -fvisibility-nodllstorageclass=default -isysroot "$SDK" \
  -isystem "$SDK/target/include/c++/v1" -isystem "$SDK/target/include" -fno-stack-protector -fno-plt -femulated-tls \
  -I"$S/D06E4/frontend/demo" -I"$S/D06E4/frontend" -I"$S/D06E4/frontend/platform" -I"$S/D05G4G4" \
  -I"$S/D06E3/snapshot/source/src" -isystem "$S/D06E3/snapshot/source/extern/ymfm/src" \
  -I"$S/D06E3/snapshot/source/extern/softfloat/source/include" -isystem "$S/D06E3/snapshot/source/extern/lzma/C" \
  -I"$PACBREW/opt/ps5-payload-sdk/target/user/homebrew/include/SDL2" \
  -std=c++20 -fexceptions -fcxx-exceptions -O3 -fno-fast-math -ffp-contract=off -fdenormal-fp-math=ieee,ieee \
  -DM2_AUDIO_BUFFER_REUSE=1 -DM2_CALLBACK_SLOT_REUSE=1 -DM2_RASTER_ORDER_REUSE=1 -DM2_RASTER_SHADE_CACHE=1 \
  -DLITTLEENDIAN=1 -DSOFTFLOAT_FAST_INT64 -DTHREAD_LOCAL=__thread \
  -c "$S/D06E4/frontend/demo/main.cpp" -o "$OBJ/frontend-main.o"
MAIN_SHA=8f91ff36035905cc84eea7d1bad0277ea34be9a9a2cbab682395df28b8151caf
echo "$MAIN_SHA  $OBJ/frontend-main.o" | sha256sum -c --status \
  || { echo "frontend main.o does not match $MAIN_SHA: the game pins in the builder would not match" >&2; exit 1; }

# ---- 6. installer tree from the 1.0 zip --------------------------------------
log "6. Installer tree"
STAGE="$WORK/stage"; rm -rf "$STAGE"; mkdir -p "$STAGE"
unzip -q "$BASE_ZIP" -d "$STAGE"
P="$STAGE/PPSA98638"; K="$P/builder/kit"
[ -f "$K/sdk/sdk/target/lib/libps5platform.a" ] || { echo "$BASE_ZIP does not look like the 1.0 installer" >&2; exit 1; }
cp "$OBJ/frontend-main.o" "$K/frontend/auxiliary-objects/main.o"
# The builder runs with 1.0's param.json; it installs the game's own (with the 4.50 sound
# fix) when the build succeeds. See install_in_place() in builder-main.cpp.
echo "b93916e68b79403d5d97f7245e8d0319f017513c140de21851e23b9a99af3164  $P/sce_sys/param.json" | sha256sum -c --status \
  || { echo "$BASE_ZIP has an unexpected sce_sys/param.json" >&2; exit 1; }
cp "$REPO/sce_sys/param.json" "$P/builder/param-game.json"

# ---- 7. link, convert, sign ---------------------------------------------------
log "7. Linking the builder"
cd "$WORK"
g++ -std=c++20 -O2 -o "$OBJ/ps5-native-tool" "$NT/native_app_builder.cpp" "$NT/elf_object.cpp" \
  "$NT/sce_module_writer.cpp" "$NT/self_container.cpp" -lz
python3 -I "$REPO/builder/make-builder-rsp.py" --game-rsp "$P/builder/link.rsp" --kit "$K" \
  --objects "$OBJ"/b/*.o "$OBJ/lld21.o" "$B18/tools/clang/tools/driver/CMakeFiles/clang.dir/cc1_main.cpp.o" \
  --libs $(printf "$B18/lib/lib%s.a " "${CLANG_LIBS[@]}") \
  --out "$OBJ/builder.elf" > "$OBJ/builder.rsp"
ld.lld @"$OBJ/builder.rsp" 2>&1 | grep -v 'unknown -z value: nodynamic-undefined-weak' || true
[ -f "$OBJ/builder.elf" ] || { echo "link failed" >&2; exit 1; }
"$OBJ/ps5-native-tool" link --in "$OBJ/builder.elf" --out "$OBJ/eboot.elf" --stub-dir "$K/sdk/sdk/target/lib" \
  --module-sdk 0x02000009 --companion-sdk 0x08050001 --file-name eboot.elf
"$OBJ/ps5-native-tool" self --sign --in "$OBJ/eboot.elf" --out "$P/eboot.bin" --magic 0x1D3D154F

# ---- 8. zip -------------------------------------------------------------------
log "8. Packing"
ZIP="$OUT/daytona-installer-$VERSION.zip"; rm -f "$ZIP"
# Fixed timestamps and file order, so the same inputs give the same zip.
(cd "$STAGE" && find PPSA98638 -exec touch -d '2026-12-15 00:00:00' {} + && find PPSA98638 | LC_ALL=C sort | zip -q -X -@ "$ZIP")
echo
echo "Installer: $ZIP"
echo "Host linker: $(ld.lld --version)"
sha256sum "$ZIP" "$P/eboot.bin" "$P/builder/param-game.json" "$K/frontend/auxiliary-objects/main.o"
