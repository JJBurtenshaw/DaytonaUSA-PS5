#!/usr/bin/env bash
# Builds and runs the host tests for the racing wheel.
#   tests/run.sh SDL2_INCLUDE_DIR [DIR for menu pictures]
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
SDL="$(realpath "$1")"; T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT
# The same tree with the USB code replaced by the fake.
mkdir "$T/platform"; ln -s "$HERE"/platform/* "$T/platform/"; ln -sf "$HERE/tests/fake/ps5_wheel_usb.hpp" "$T/platform/ps5_wheel_usb.hpp"
cp "$HERE/platform/ps5_wheel.hpp" "$T/platform/ps5_wheel.hpp.copy"; mv -f "$T/platform/ps5_wheel.hpp.copy" "$T/platform/ps5_wheel.hpp"
cp -r "$HERE/demo" "$HERE/tests" "$T/"
"${CXX:-g++}" -std=c++20 -O1 -g -Wall -Wextra -Wno-sign-compare -Wno-misleading-indentation -fsanitize=${SAN:-address,undefined} -DSDL_MAIN_HANDLED -isystem "$SDL" -I"$T/platform" \
  -I"$HERE/../../D06E3/snapshot/source/src" "$T/tests/test_wheel.cpp" -o "$T/test_wheel" -pthread
"$T/test_wheel" ${2:+"$2"}
