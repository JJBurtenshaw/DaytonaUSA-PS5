#!/usr/bin/env python3
"""Writes the LLD response file that links the builder app (eboot.bin).

The builder links like the game: same linker script, startup objects and
platform library, taken from the game's link.rsp in the installer kit. It differs in:
- its inputs: the builder's own objects, clang 18's libraries and LLD 21 as one object;
- its libc redirections: only the allocator (libps5platform's heap, falling back to
  libc) and getline/getdelim are wrapped, not the game's stdio and thread wrappers.
  The game's --defsym redirections are kept except the ones in LIBC_DIRECT, which the 1.0
  builder calls in libc directly (and which would pull in libps5platform's
  regex and memstream code, which the builder doesn't use);
- the system modules: just the nine the builder imports.
With these rules the builder imports the same system functions as the 1.0 builder.
"""
import argparse

DEV_ROOT = "/data/daytona-cc/kit"
WRAPS = ["malloc", "calloc", "realloc", "free", "posix_memalign", "aligned_alloc", "memalign",
         "malloc_usable_size", "reallocf", "reallocarray", "getline", "getdelim"]
LIBC_DIRECT = {"fchmodat", "fdopendir", "openat", "unlinkat", "statvfs", "fstatvfs", "fstatat", "mkdirat",
               "renameat", "regcomp", "regexec", "regfree", "regerror", "open_memstream"}
# The system modules the 1.0 builder imports (libc.prx comes in through libc_stub_weak).
MODULES = ["libSceLibcInternal.so", "libScePad.so", "libScePosixForWebKit.so", "libSceSystemService.so",
           "libSceUserService.so", "libSceVideoOut.so", "libc_stub_weak.so", "libkernel.so", "libkernel_sys.so"]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--game-rsp", required=True)
    ap.add_argument("--kit", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--objects", nargs="+", required=True)
    ap.add_argument("--libs", nargs="*", default=[])
    a = ap.parse_args()

    lib = a.kit + "/sdk/sdk/target/lib"
    words = open(a.game_rsp).read().split()
    flags = words[:words.index("--Map")]
    # Keep the game's flags, minus its --wrap list, LIBC_DIRECT and the Vulkan driver's symbol map.
    keep = []
    i = 0
    while i < len(flags):
        if flags[i] == "--defsym" and flags[i + 1].split("=")[0] not in LIBC_DIRECT:
            keep += flags[i:i + 2]
            i += 2
            continue
        if flags[i] in ("--wrap", "--defsym") or (
                flags[i] == "--version-script" and flags[i + 1].endswith("radv-platform-local.map")):
            i += 2
            continue
        keep.append(flags[i].replace(DEV_ROOT, a.kit))
        i += 1

    for w in WRAPS:
        keep += ["--wrap", w]
    out = keep + ["--Map", a.out + ".map", "-o", a.out, "-L", lib, "--as-needed",
                  a.kit + "/app/auxiliary-objects/app_crt.o",
                  a.kit + "/app/auxiliary-objects/app_cpp_runtime.o"]
    out += a.objects
    out += ["--start-group"] + a.libs + [
        a.kit + "/app/auxiliary-objects/mb-cur-max-only.o",
        lib + "/libc++.a", lib + "/libc++abi.a", lib + "/libunwind.a",
        a.kit + "/sdk/libclang_rt.builtins-x86_64.a", lib + "/libps5platform.a", "--end-group"]
    out += [lib + "/" + m for m in MODULES]
    out += ["--hash-style", "gnu"]
    print("\n".join(out))


if __name__ == "__main__":
    main()
