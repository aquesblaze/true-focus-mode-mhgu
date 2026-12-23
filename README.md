# True Focus Mode (MHGU)

Focus Mode plugin for **Monster Hunter Generations Ultimate (MHGU) Recomp**.

This mod adds a camera-facing focus mode for the local player:
- **Instant Focus**: press the selected button to keep focus on for `DurationMs`.
- **Manual Focus**: use the selected button for focus (with crosshair), with two methods:
  - **Hold**: hold the button to keep focus on while held.
  - **Toggle**: press once to turn focus on, press again to turn it off.

When focus is active, the local player's facing is turned toward camera yaw with a limited turn rate, only when the player is in a hunt and not busy with another action.

## Mod options / settings

- Mod Options rows:
  - `Instant Focus` (On/Off): enable/disable instant focus
  - `Instant Focus Button` (`L` / `ZL`): button used for instant focus (must match the in-game native Focus Lock button)
  - `Manual Focus` (On/Off): enable/disable manual focus
  - `Manual Focus Button` (`ZL` / `ZR` / `L` / `R`): button used for manual focus
  - `Manual Focus Mode` (`Hold` / `Toggle`): hold behavior (`Hold` = aktif saat ditahan, `Toggle` = tekan sekali on/off)
  - `Crosshair` (`Plus` / `Circle`): crosshair style shown while manual focus is active
  - `Crosshair Size` (`50%` - `200%`): crosshair size
- When `Instant Focus` or `Manual Focus` is turned off, its child options are grayed out/disabled in the menu (Purple-lib API v5+).
- Instant and manual focus cannot use the same button at the same time (the other mode is auto-adjusted when a conflict is selected).
- Settings file: `savedata:/focus_mode_merged.ini` (`TimedEnabled`, `TimedButton`, `HoldEnabled`, `HoldButton`, `HoldMode`, `CrosshairStyle`, `CrosshairSize`, `DurationMs`)
- The settings file is created on first start and rewritten when a setting changes.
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
