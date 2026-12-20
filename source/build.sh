#!/bin/sh
# Same toolchain as FocusMode_v2: Zig as the ARM cross compiler. Run from this folder.
#   pip install ziglang     (or use any `zig` binary: set Z="zig")
set -e
cd "$(dirname "$0")"
Z="${Z:-python3 -m ziglang}"
mkdir -p obj
$Z cc -target arm-linux-musleabi -mcpu=cortex_a15-neon -marm -mfloat-abi=softfp -Os -fPIC -fno-builtin \
    -fvisibility=hidden -fno-unwind-tables -fno-asynchronous-unwind-tables -fno-sanitize=undefined -fno-stack-protector \
    -Wall -Wextra -nostdlib -shared -Wl,-T,nro.ld -Wl,--hash-style=sysv -Wl,-Bsymbolic \
    -Wl,--version-script=exports.map \
    -o obj/focus_mode.elf header.s focus_plugin.c
python3 make_nro.py obj/focus_mode.elf focus_mode_merged_src.nro
