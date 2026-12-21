# True Focus Mode (MHGU)

Focus Mode plugin for **Monster Hunter Generations Ultimate (MHGU) Recomp**.

This mod adds a camera-facing focus mode for the local player:
- **Timed mode**: press the mapped button (pad bit `0x100`, L) to keep focus on for `DurationMs`.
- **Hold mode**: hold the mapped button (pad bit `0x400`, ZL) to keep focus on while held (with crosshair).

When focus is active, the local player's facing is turned toward camera yaw with a limited turn rate, only when the player is in a hunt and not busy with another action.

## Mod options / settings

- Mod Options rows:
  - `Focus (L)` (On/Off): timed focus (press L)
  - `Focus (ZL)` (On/Off): hold focus (hold ZL)
- Settings file: `savedata:/focus_mode_merged.ini` (`TimedEnabled`, `HoldEnabled`, `DurationMs`)
- The settings file is created on first start and rewritten when a toggle changes.
- For backward compatibility, the old `Enabled` key (if present) applies to both modes unless overridden by `TimedEnabled`/`HoldEnabled`.

## Project structure

```text
.
├── README.md
└── source/
    ├── build.sh
    ├── exports.map
    ├── focus_plugin.c
    ├── header.s
    ├── host_test.c
    ├── make_nro.py
    └── nro.ld
```

## Build

Requirements:
- Python 3
- Zig (`zig` binary), or the `ziglang` Python package

Build from the `source/` directory:

```sh
cd source
sh build.sh
```

The script compiles with Zig (`arm-linux-musleabi`, Cortex-A15/NEON) and packs the ELF into an NRO using `make_nro.py`.

Output:
- `source/obj/focus_mode.elf`
- `source/focus_mode_merged_src.nro`

If `zig` is not installed but `ziglang` is available in a Python environment:

```sh
cd source
Z="/path/to/python -m ziglang" sh build.sh
```

## Notes

- Source reconstructed/merged from the shipped `focus_mode_merged6_ini.nro` behavior (see comments in `source/focus_plugin.c`).
- The custom R3 lock-on hook, lock-hint icon drawing, and old ZL/R3 remap leftovers from the original binary are intentionally not carried over.
