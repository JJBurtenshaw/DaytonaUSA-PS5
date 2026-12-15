#!/usr/bin/env python3
"""Writes the LLD response file that links the builder app (eboot.bin).

The builder links like the game: same linker script, libc wrappers and startup
objects, all taken from the game's link.rsp in the installer kit. Only the inputs
differ: the builder's own objects, clang 18's libraries and LLD 21 as one object,
and just the nine system modules the builder imports.
"""
import argparse

DEV_ROOT = "/data/daytona-cc/kit"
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

    words = open(a.game_rsp).read().split()
    flags = words[:words.index("--Map")]
    # Drop the Vulkan driver's symbol map: it is for the game's renderer only.
    keep = []
    i = 0
    while i < len(flags):
        if flags[i] == "--version-script" and flags[i + 1].endswith("radv-platform-local.map"):
            i += 2
            continue
        keep.append(flags[i].replace(DEV_ROOT, a.kit))
        i += 1

    lib = a.kit + "/sdk/sdk/target/lib"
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
