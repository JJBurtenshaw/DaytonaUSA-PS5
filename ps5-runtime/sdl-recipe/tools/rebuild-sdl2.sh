#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Reproduce the qualified historical archive in a new, external directory.
set -Eeuo pipefail
umask 077
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 PS5_AUTO_DEPLOY=0
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
[[ $# == 1 || $# == 2 ]] || { echo 'Usage: tools/rebuild-sdl2.sh NEW_OUTPUT_DIRECTORY [LOCAL_UPSTREAM_GIT_REPOSITORY]' >&2; exit 2; }
output=$(realpath -m -- "$1")
[[ $output != "$root" && $output != "$root/"* && ! -e $output && ! -L $output ]] || { echo 'Use a new output directory outside the project.' >&2; exit 2; }
upstream=${2:-https://github.com/ps5-payload-dev/SDL.git}
if [[ $# == 2 ]]; then upstream=$(realpath -e -- "$upstream"); fi
source "$root/tools/llvm18.sh"
[[ $(cmake --version | sed -n '1p') == 'cmake version 3.28.3' ]]
python3 "$root/tools/verify-dependencies.py" --root "$root"
mkdir -- "$output"
trap 'echo "SDL2 reproduction stopped; evidence retained in $output" >&2' ERR
mkdir "$output/tools" "$output/third-party"
cp -a "$root/third-party/sdl2" "$output/third-party/"
cp -p "$root/tools/llvm18.sh" "$root/tools/setup-native-dependencies.sh" "$root/tools/setup-pacbrew-dependencies.sh" "$output/tools/"
for rel in native/ps5-payload-sdk.zip native/zlib/zlib-1.3.2.tar.gz pacbrew/ps5-payload-dev-v0.40.2.tar.gz; do
    if [[ -f "$root/.deps/$rel" ]]; then mkdir -p "$output/.deps/$(dirname "$rel")"; cp -- "$root/.deps/$rel" "$output/.deps/$rel"; fi
done
(cd "$output"; bash tools/setup-native-dependencies.sh; bash tools/setup-pacbrew-dependencies.sh --resolve sdl2)
sdk="$output/.deps/native/ps5-payload-sdk"
ports="$output/.deps/pacbrew/v0.40.2/sysroot/user/homebrew"
ref="$output/third-party/sdl2"
src="$output/.deps/cannonball-sdl2"
build="$src/build-cannonball-release"
verify_ps5_llvm "$sdk"
# Verify clean extracted dependencies before the recipe's deliberate SDK iconv overlay.
python3 - "$root" "$output" <<'PY'
import sys,json
from pathlib import Path
root,out=map(Path,sys.argv[1:]); sys.path.insert(0,str(root/'tools'))
from verify_dependencies_tree import verify_trees
verify_trees(out,json.loads((root/'dependencies.lock.json').read_text()),'all')
PY
(cd "$ports"; sha256sum -c "$ref/iconv-SHA256SUMS.txt")
mkdir -p "$sdk/target/user/homebrew/include" "$sdk/target/user/homebrew/lib"
install -m 644 "$ports/include/iconv.h" "$sdk/target/user/homebrew/include/iconv.h"
install -m 644 "$ports/lib/libiconv.a" "$sdk/target/user/homebrew/lib/libiconv.a"
commit=ee4c47dc0d617b3bc8f35108f9956baf228a1322
[[ $(cat "$ref/upstream-commit.txt") == "$commit" ]]
git clone --no-local --no-checkout -- "$upstream" "$src"
git -C "$src" remote set-url origin https://github.com/ps5-payload-dev/SDL.git
git -C "$src" checkout --detach "$commit"
[[ $(git -C "$src" rev-parse HEAD) == "$commit" ]]
git -C "$src" config core.abbrev 7
git -C "$src" apply --check "$ref/cannonball-ps5.patch"
git -C "$src" apply "$ref/cannonball-ps5.patch"
printf '%s  %s\n' f7b7310daf71284217420b430e1ad73d52eaac481d4b29afd15cea1fdf2dd404 "$src/src/video/ps5/SDL_ps5video.c" | sha256sum -c -
mapfile -t opts < "$ref/cmake-options.txt"
for opt in "${opts[@]}"; do [[ $opt == -D* ]]; done
jobs=${BUILD_JOBS:-4}; [[ $jobs =~ ^[1-9][0-9]*$ ]]
# Exact R3C configure/build flags. Recompile the one path-sensitive source as in R3E.
PS5_PAYLOAD_SDK="$sdk" cmake -S "$src" -B "$build" -G 'Unix Makefiles' \
    "-DCMAKE_TOOLCHAIN_FILE=$sdk/toolchain/prospero.cmake" "-DCMAKE_C_FLAGS=-I$ports/include" "-DCMAKE_EXE_LINKER_FLAGS=-L$ports/lib" "${opts[@]}" > "$output/configure.log" 2>&1 || { tail -80 "$output/configure.log"; exit 1; }
grep -Fq 'set(CMAKE_C_COMPILER_VERSION "18.1.3")' "$build/CMakeFiles/3.28.3/CMakeCCompiler.cmake"
cmp "$ref/reference-SDL_config.h" "$build/include-config-release/SDL2/SDL_config.h"
cmp "$ref/reference-SDL_revision.h" "$build/include/SDL2/SDL_revision.h"
PS5_PAYLOAD_SDK="$sdk" cmake --build "$build" --target SDL2-static --parallel "$jobs" > "$output/build.log" 2>&1 || { tail -80 "$output/build.log"; exit 1; }
python3 - "$root" "$output" "$src" "$build" "$sdk" <<'PY'
import hashlib,json,os,re,shlex,shutil,subprocess,sys
from pathlib import Path
root,out,src,build,sdk=map(Path,sys.argv[1:]); lock=json.loads((root/'dependencies.lock.json').read_text())
legacy=lock['sdl2']['historical_macro_prefix']
flags=(build/'CMakeFiles/SDL2-static.dir/flags.make').read_text(); args=[]
for var in ('C_DEFINES','C_INCLUDES','C_FLAGS'):
    lines=re.findall(r'^'+var+r'\s*=\s*([^\n]*)$',flags,re.M)
    if len(lines)!=1: raise ValueError(var)
    args.extend(shlex.split(lines[0]))
assert all(x in args for x in ('-O3','-DNDEBUG','-fPIC','-DSDL_STATIC_LIB','-DUSING_GENERATED_CONFIG_H'))
assert not any(x.startswith(('-fmacro-prefix-map','-ffile-prefix-map','-fdebug-prefix-map')) for x in args)
obj=out/'SDL_render_sw.c.o'; source=src/'src/render/software/SDL_render_sw.c'
assert hashlib.sha256(source.read_bytes()).hexdigest()=='59d1ba984ec8f22232c97f7fdd5c232058019db05abd6ced9a03e500b696ce37'
cmd=[str(sdk/'bin/prospero-clang'),*args,f'-fmacro-prefix-map={src}={legacy}','-o',str(obj),'-c',str(source)]
(out/'compile-command.json').write_text(json.dumps(cmd,indent=2)+'\n')
with (out/'compile.log').open('wb') as log:
    subprocess.run(cmd,cwd=build,env={**os.environ,'PS5_PAYLOAD_SDK':str(sdk)},stdout=log,stderr=subprocess.STDOUT,check=True)
assert hashlib.sha256(obj.read_bytes()).hexdigest()=='87c84eb6fe652ddc7a4a4f98e34a2ce0b0702803c77824aa6040eda9f3c811e3'
archive=out/'libSDL2.a'; shutil.copyfile(build/'libSDL2.a',archive)
ar=os.environ['AR']; subprocess.run([ar,'rD',str(archive),str(obj)],check=True)
expected=root/'local-libs/libSDL2.a'
if archive.read_bytes()!=expected.read_bytes(): subprocess.run([os.environ['RANLIB'],'-D',str(archive)],check=True)
assert archive.read_bytes()==expected.read_bytes(),'Complete archive mismatch'
print('PASS: exact qualified SDL2 archive reproduced:',hashlib.sha256(archive.read_bytes()).hexdigest())
PY
sha256sum "$output/libSDL2.a"
