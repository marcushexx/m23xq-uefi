# UEFI, Windows 11 and Linux on the Samsung Galaxy M23 5G

Experimental UEFI port ([Mu-Silicium](https://github.com/Project-Silicium/Mu-Silicium)) and home-made Windows drivers for the **SM-M236B** (`m23xq`, Snapdragon 750G / SM7225, 4 GB RAM). Everything runs on the phone itself, without Android and without an emulator.

> [!CAUTION]
> Installing Windows or Linux erases Android and all data. Back up every partition first and never write to `efs`, `sec_efs`, `modemst1/2`, `persist`, `xbl` or `abl`. Tested on one phone only. No warranty.

## Status (30 December 2026)

| Part | Windows 11 23H2 ARM64 | Notes |
|:--|:--:|:--|
| Display | ✅ | UEFI framebuffer, Microsoft basic driver, no rotation |
| Internal storage | ✅ | |
| CPU | ✅ | 8 cores; `port/m23cpu` raises the clock |
| Touchscreen | ✅ | `port/m23touch`, NT36672C |
| Battery level, charging sign | ✅ | ACPI |
| USB host | ✅ | keyboard tested |
| GPU (Adreno 619) | ⚠️ | `port/m23wddm` + `port/m23d3d`: Direct3D 10 in chosen programs only, the desktop is drawn by the CPU |
| Brightness | ✅ | `port/m23bl`, own slider app; the Windows slider is not available |
| Wi-Fi, Bluetooth, sound, modem, sensors, camera, fingerprint | ❌ | |
| Restart from Windows | ⚠️ | can stop on a black screen; hold Volume Down + Power |

Linux 7.4 with Debian 13 also ran from internal storage: display, touch, GPU acceleration, buttons, battery. Wi-Fi could scan, but the modem kept restarting.

Windows needs test-signing mode for these drivers. UEFI also patches the Windows loader and kernel in memory, see `port/patch_winload.py` and `port/patch_trap.py`.

## What is where

| Folder | Contents |
|:--|:--|
| `uefi/` | `m23xqPkg`, the changes to Mu-Silicium as a patch, and the commit they apply to |
| `port/acpi/` | ACPI tables (DSDT) |
| `port/m23*/` | drivers, each with its simulator (`test.c`) and installer (`pakiet/*.cmd`) |
| `boot/`, `debian/` | Linux device tree, GRUB and Debian setup |
| `tools/` | backup, flashing and image scripts; set `M23_SERIAL` first |
| `PRZEWODNIK.md` | full working notes, in Polish |

## Applying the UEFI part

1. Check out Mu-Silicium at the commit in `uefi/mu-silicium.commit`, with submodules.
2. `git apply uefi/mu-silicium.patch`
3. Copy `uefi/m23xqPkg` to `Platforms/Samsung/`, `port/M23Usb.c` to `Silicon/Silicium/SiliciumPkg/Library/BootManagerLib/` and `port/m23xq.toml` to `Resources/Configs/`.
4. Put the UEFI drivers extracted from your own `xbl` in `Binaries/m23xq` (`tools/extract_drivers.py`).

## Not included

No firmware, drivers or images from Samsung, Qualcomm, Novatek or Microsoft, and no built binaries. You take the firmware from **your own** phone (`tools/extract_drivers.py`, `tools/get_zap.sh`). Drivers must be built and signed with your own test certificate. Some scripts expect local tool folders and are kept as a record of the work, not as a one-click build.

## Credits and licenses

[Project Silicium](https://github.com/Project-Silicium), Mesa (freedreno), the Linux kernel, Samsung's GPL kernel sources. Developed with Claude Code.

- `uefi/` is based on Mu-Silicium: BSD-3-Clause and BSD-2-Clause-Patent, see the file headers.
- Changes to Mesa in `port/m23d3d/patch_mesa.py`: MIT, like Mesa.
- Everything else: GPL-2.0-only, see `LICENSE`.
