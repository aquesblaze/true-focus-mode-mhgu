# True Focus Mode (MHGU)

## Bahasa Indonesia

Plugin Focus Mode untuk **Monster Hunter Generations Ultimate (MHGU) Recomp**.

Mod ini menambahkan mode fokus yang mengarahkan hadap karakter lokal ke arah kamera:
- **Instant Focus**: tekan tombol yang dipilih untuk menjaga fokus aktif selama `DurationMs`.
- **Manual Focus**: gunakan tombol yang dipilih untuk fokus (dengan crosshair), dengan dua metode:
  - **Hold**: tahan tombol untuk menjaga fokus tetap aktif.
  - **Toggle**: tekan sekali untuk aktif, tekan lagi untuk nonaktif.

Saat fokus aktif, arah hadap karakter lokal akan diputar ke arah yaw kamera dengan kecepatan putar terbatas, hanya saat pemain sedang dalam quest/hunt dan tidak sedang melakukan aksi lain.

### Opsi mod / pengaturan

- Baris Mod Options:
  - `Instant Focus` (On/Off): aktif/nonaktifkan instant focus
  - `Instant Focus Button` (`L` / `ZL`): tombol untuk instant focus (harus sama dengan tombol Focus Lock native di dalam game)
  - `Manual Focus` (On/Off): aktif/nonaktifkan manual focus
  - `Manual Focus Button` (`ZL` / `ZR` / `L` / `R`): tombol untuk manual focus
  - `Manual Focus Mode` (`Hold` / `Toggle`): perilaku tombol (`Hold` = aktif saat ditahan, `Toggle` = tekan sekali on/off)
  - `Crosshair` (`Plus` / `Circle`): gaya crosshair yang ditampilkan saat manual focus aktif
  - `Crosshair Size` (`50%` - `200%`): ukuran crosshair
  - `Crosshair Color` (`Cream` / `Red` / `Orange` / `Yellow` / `Green` / `Cyan` / `Blue` / `Purple`): warna crosshair
  - `Crosshair Opacity` (`10%` - `100%`): transparansi crosshair
- Saat `Instant Focus` atau `Manual Focus` dimatikan, opsi turunannya akan abu-abu/disabled di menu (Purple-lib API v5+).
- Instant Focus dan Manual Focus tidak bisa menggunakan tombol yang sama pada waktu bersamaan (mode lain akan otomatis disesuaikan saat terjadi konflik).
- File pengaturan: `savedata:/focus_mode_merged.ini` (`TimedEnabled`, `TimedButton`, `HoldEnabled`, `HoldButton`, `HoldMode`, `CrosshairStyle`, `CrosshairSize`, `CrosshairColor`, `CrosshairOpacity`, `DurationMs`)
- File pengaturan dibuat saat pertama kali dijalankan dan ditulis ulang saat pengaturan berubah.
- Untuk kompatibilitas lama, key `Enabled` (jika ada) akan berlaku untuk kedua mode kecuali dioverride oleh `TimedEnabled`/`HoldEnabled`.

### Kebutuhan

- Pasang mod **PurpleLib** agar bisa mengakses dan mengatur opsi mod di dalam game.

### Diuji pada

- MHGU Recomp Android (oleh Khorne)

---

## English

Focus Mode plugin for **Monster Hunter Generations Ultimate (MHGU) Recomp**.

This mod adds a camera-facing focus mode for the local player:
- **Instant Focus**: press the selected button to keep focus on for `DurationMs`.
- **Manual Focus**: use the selected button for focus (with crosshair), with two methods:
  - **Hold**: hold the button to keep focus on while held.
  - **Toggle**: press once to turn focus on, press again to turn it off.

When focus is active, the local player's facing is turned toward camera yaw with a limited turn rate, only when the player is in a hunt and not busy with another action.

### Mod options / settings

- Mod Options rows:
  - `Instant Focus` (On/Off): enable/disable instant focus
  - `Instant Focus Button` (`L` / `ZL`): button used for instant focus (must match the in-game native Focus Lock button)
  - `Manual Focus` (On/Off): enable/disable manual focus
  - `Manual Focus Button` (`ZL` / `ZR` / `L` / `R`): button used for manual focus
  - `Manual Focus Mode` (`Hold` / `Toggle`): hold behavior (`Hold` = active while held, `Toggle` = press once on/off)
  - `Crosshair` (`Plus` / `Circle`): crosshair style shown while manual focus is active
  - `Crosshair Size` (`50%` - `200%`): crosshair size
  - `Crosshair Color` (`Cream` / `Red` / `Orange` / `Yellow` / `Green` / `Cyan` / `Blue` / `Purple`): crosshair color
  - `Crosshair Opacity` (`10%` - `100%`): crosshair opacity
- When `Instant Focus` or `Manual Focus` is turned off, its child options are grayed out/disabled in the menu (Purple-lib API v5+).
- Instant and manual focus cannot use the same button at the same time (the other mode is auto-adjusted when a conflict is selected).
- Settings file: `savedata:/focus_mode_merged.ini` (`TimedEnabled`, `TimedButton`, `HoldEnabled`, `HoldButton`, `HoldMode`, `CrosshairStyle`, `CrosshairSize`, `CrosshairColor`, `CrosshairOpacity`, `DurationMs`)
- The settings file is created on first start and rewritten when a setting changes.
- For backward compatibility, the old `Enabled` key (if present) applies to both modes unless overridden by `TimedEnabled`/`HoldEnabled`.

### Requirement

- Install the **PurpleLib** mod to access and configure the mod options in-game.

### Tested on

- MHGU Recomp Android (by Khorne)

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
