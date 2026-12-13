#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Source in a build subprocess; never change system alternatives.
LLVM_CONFIG=$(command -v llvm-config-18 || true)
if [[ -z $LLVM_CONFIG && -x /usr/lib/llvm-18/bin/llvm-config ]]; then LLVM_CONFIG=/usr/lib/llvm-18/bin/llvm-config; fi
[[ -n $LLVM_CONFIG && $("$LLVM_CONFIG" --version) == 18.1.3 ]] || { echo 'Qualified profile requires llvm-config 18.1.3 (Ubuntu llvm-18).' >&2; return 2; }
LLVM_BIN=$("$LLVM_CONFIG" --bindir)
for tool in clang clang++ llvm-ar llvm-ranlib ld.lld; do
    [[ -x "$LLVM_BIN/$tool" ]] || { echo "Missing LLVM 18 tool: $tool" >&2; return 2; }
    v=$("$LLVM_BIN/$tool" --version)
    if [[ $tool == clang* ]]; then
        [[ ${v%%$'\n'*} == 'Ubuntu clang version 18.1.3 (1ubuntu1)' ]] || { echo "Unqualified compiler: $v" >&2; return 2; }
    else
        [[ $v =~ (^|[^0-9])18\.1\.3([^0-9]|$) ]] || { echo "Unqualified tool: $v" >&2; return 2; }
    fi
done
export LLVM_CONFIG LLVM_BIN
export PATH="$LLVM_BIN:$PATH" CC="$LLVM_BIN/clang" CXX="$LLVM_BIN/clang++"
export AR="$LLVM_BIN/llvm-ar" RANLIB="$LLVM_BIN/llvm-ranlib"
verify_ps5_llvm() {
    local sdk=$1 tool v
    for tool in prospero-clang prospero-clang++ prospero-ar prospero-ranlib prospero-lld; do
        v=$(PS5_PAYLOAD_SDK="$sdk" "$sdk/bin/$tool" --version) || return 2
        if [[ $tool == prospero-clang* ]]; then
            [[ ${v%%$'\n'*} == 'Ubuntu clang version 18.1.3 (1ubuntu1)' && $v == *'Target: x86_64-sie-ps5'* ]] || { echo "Unexpected $tool: $v" >&2; return 2; }
        else
            [[ $v =~ (^|[^0-9])18\.1\.3([^0-9]|$) ]] || { echo "Unexpected $tool: $v" >&2; return 2; }
        fi
    done
    echo 'PASS: effective PS5 LLVM 18.1.3 toolchain'
}
