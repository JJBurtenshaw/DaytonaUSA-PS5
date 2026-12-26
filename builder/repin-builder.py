#!/usr/bin/env python3
"""Moves a built installer to a new frontend main.o without rebuilding LLVM.

Only the frontend changed: the builder's code is the same, apart from the game's
three hashes and the version it shows. Those are strings of the same length, so they
are replaced in the released builder's eboot.bin (whole, and in the pieces the compiler
made of them), which is then signed again.
Signing the unchanged ELF must first give back the released file exactly.

  repin-builder.py --installer daytona-installer-1.1.0.zip --main-o main.o \\
      --tool ps5-native-tool --replace OLD=NEW [--replace OLD=NEW ...] --out new.zip

The hashes to give are worked out as docs/BUILDING.md describes (section 4). A full
build-installer.sh run gives an equivalent builder, not an identical file: the
linker lays strings out by content.
"""
import argparse, hashlib, os, subprocess, sys, tempfile, zipfile

EBOOT = "PPSA98638/eboot.bin"
MAIN_O = "PPSA98638/builder/kit/frontend/auxiliary-objects/main.o"


def main():
    ap = argparse.ArgumentParser()
    for a in ("installer", "main-o", "tool", "out"):
        ap.add_argument("--" + a, required=True)
    ap.add_argument("--replace", action="append", required=True)
    a = ap.parse_args()
    with tempfile.TemporaryDirectory() as t, zipfile.ZipFile(a.installer) as src:
        path = lambda n: os.path.join(t, n)
        read = lambda n: open(path(n), "rb").read()
        tool = lambda *w: subprocess.run([os.path.abspath(a.tool), "self", *w], check=True, stdout=subprocess.DEVNULL)
        sign = lambda i, o: tool("--sign", "--in", path(i), "--out", path(o), "--magic", "0x1D3D154F")
        released = src.read(EBOOT)
        open(path("released.bin"), "wb").write(released)
        tool("--extract", "--file", path("released.bin"), "--out", path("released.elf"))
        sign("released.elf", "again.bin")
        if read("again.bin") != released:
            sys.exit("signing the released builder again doesn't reproduce it")
        elf = read("released.elf")
        for pair in a.replace:
            old, new = (s.encode() for s in pair.split("=", 1))
            if len(old) != len(new) or elf.count(old) != 1:
                sys.exit(f"{pair}: needs equal lengths and one occurrence, found {elf.count(old)}")
            elf = elf.replace(old, new)
            # The compiler also turns comparisons with a hash into pieces of it, held
            # apart from the string. Missing one makes the builder refuse its own build.
            if len(old) == 64:
                for size in (32, 16, 8):
                    for at in range(0, 64, size):
                        elf = elf.replace(old[at:at + size], new[at:at + size])
                left = [at for at in range(57) if old[at:at + 8] in elf]
                if left:
                    sys.exit(f"{pair}: pieces of the old hash are left, from offsets {left}")
        open(path("new.elf"), "wb").write(elf)
        sign("new.elf", "new.bin")
        swap = {EBOOT: read("new.bin"), MAIN_O: open(a.main_o, "rb").read()}
        with zipfile.ZipFile(a.out, "w", zipfile.ZIP_DEFLATED) as dst:
            for i in src.infolist():  # same order, dates and permissions
                dst.writestr(i, b"" if i.is_dir() else swap.pop(i.filename, None) or src.read(i))
        if swap:
            sys.exit(f"not in the installer: {list(swap)}")
    print(hashlib.sha256(open(a.out, "rb").read()).hexdigest(), a.out)


if __name__ == "__main__":
    main()
