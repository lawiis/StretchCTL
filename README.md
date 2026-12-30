<div align="center">

# StretchCTL

**Lightweight Windows 10/11 CLI for Desktop Resolutions, Stretch Scaling & Display Profiles**

[English](README.md) · [Bahasa Indonesia](README.id.md)

[![Platform](https://img.shields.io/badge/Platform-Windows%2010%2F11%20x64-0078D6?style=flat-square)](#requirements)
[![Language](https://img.shields.io/badge/C%2B%2B-17-00599C?style=flat-square)](CMakeLists.txt)
[![Build](https://img.shields.io/badge/Build-CMake%20%7C%20Ninja-2F855A?style=flat-square)](BUILD.md)
[![Runtime](https://img.shields.io/badge/Dependencies-None%20(Standalone)-4A5568?style=flat-square)](#requirements)
[![Release](https://img.shields.io/github/v/release/lawiis/StretchCTL?style=flat-square&color=E05D44&label=Release)](https://github.com/lawiis/StretchCTL/releases/latest)

</div>

---

**StretchCTL** lets you switch and stretch your entire Windows desktop resolution (such as `1280x960` or `1440x1080` on a `1920x1080` monitor) directly from the command line, with automatic snapshots and timed rollback safety so you never get stuck on a black screen.

## Download

Grab the standalone build from the [latest release](https://github.com/lawiis/StretchCTL/releases/latest):

1. Download `StretchCTL-1.1.0-win64.zip` and extract it anywhere (no runtime needed).
2. Add the folder to your `PATH` — optionally copy `stretchctl.exe` to `ctl.exe`
   for a short trigger usable from any directory (see [INSTALL.md](INSTALL.md)).
3. Run `ctl` — it opens the numbered resolution picker right away.

## Why StretchCTL?

- **Built for Stretched Desktops**: Switch to 4:3 / 16:10 resolutions and configure Windows CCD scaling (`full`, `aspect`, `center`, `identity`) in one command.
- **Rollback Safety Net**: Every display change creates a snapshot first and starts a 15-second confirmation countdown. Don't press `Y`? Windows automatically reverts to your previous working setup.
- **Save & Switch Profiles**: Keep separate JSON profiles (e.g., `native`, `gaming`, `work`) and swap between them instantly.
- **Multi-Monitor Ready**: Target monitors by index, device (`DISPLAY1`), or name—and safely fall back to primary if a monitor is unplugged.
- **Zero Dependencies**: Single static `.exe` compiled with native Win32 & DXGI APIs. No Python, Node.js, or .NET runtime required.
- **Scriptable**: Full `--json`, `--yes`, `--timeout`, and deterministic exit codes for automation.

> **Tip** — copy the release exe to a `bin\ctl.exe` on your `PATH` to trigger
> it as just `ctl` from any directory (see INSTALL.md).

## Quick Start

```powershell
# 0. Beginner-friendly web GUI in your browser (Christmas-themed 🎄)
stretchctl gui

# 1. Inspect GPU, active monitor, current scaling, and highlighted modes
stretchctl info

# 2. List supported modes — run with NO arguments for the numbered picker
stretchctl modes --aspect 4:3

# 3. Apply by list number (no typing!) or by exact size
stretchctl set 2                    # entry #2 from the modes list
stretchctl set 1280x960 --scaling full   # manual form still works

# 4. Apply immediately without prompt (useful in scripts)
stretchctl set 1280x960 --scaling full --yes

# 5. Return to native resolution
stretchctl native --yes
```

## Common Commands

| Task | Command |
| :--- | :--- |
| **Open friendly web GUI (no typing)** | `stretchctl gui` |
| Show system & display info | `stretchctl info` |
| List all supported modes | `stretchctl modes` |
| Filter modes by aspect ratio | `stretchctl modes --aspect 4:3` |
| Set resolution + refresh rate | `stretchctl set 1440x1080@60` |
| Apply a mode by its list number | `stretchctl modes` then `stretchctl set 2` |
| Restore native resolution | `stretchctl native` |
| Check or set scaling | `stretchctl scaling status` / `stretchctl scaling full` |
| Save current setup as profile | `stretchctl profile save gaming` |
| Apply / list / delete profiles | `stretchctl profile apply gaming` / `list` / `delete gaming` |
| Create manual backup | `stretchctl backup --note "before test"` |
| Restore latest backup | `stretchctl restore --latest` |
| List or select monitors | `stretchctl monitor list` / `stretchctl monitor select 1` |

> [!NOTE]
> **GPU Driver Scaling Note:** Windows `SetDisplayConfig` controls CCD path scaling, but GPU drivers (especially NVIDIA Control Panel's *"Perform scaling on: GPU"* and *"Override the scaling mode set by games and programs"*) can override Windows scaling. When the driver rejects or ignores a scaling change, StretchCTL reports the limitation honestly and prints exact control-panel steps.

## Requirements

- Windows 10 or Windows 11 (64-bit)
- No external runtime required
- Must be run from an active interactive Windows desktop session (`WinSta0\Default`)

## Build from Source

```powershell
# Release x64 (MinGW + Ninja)
cmake -S . -B build/release -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/release

# Run automated unit tests
ctest --test-dir build/release --output-on-failure
```

For MSVC instructions, Debug builds, and portable ZIP packaging, see [BUILD.md](BUILD.md).

## Data Directory

StretchCTL stores configs, profiles, backups, and rotating logs cleanly under `%LOCALAPPDATA%\StretchCTL\`:

```text
%LOCALAPPDATA%\StretchCTL\
├── config\config.json
├── profiles\*.json
├── backups\*.json
├── logs\stretchctl.log
└── cache\
```

## Documentation

- [Installation Guide](INSTALL.md)
- [Full Command & Flag Reference](USAGE.md)
- [Build & Test Instructions](BUILD.md)
- [Troubleshooting & Driver Limitations](TROUBLESHOOTING.md)
- [Panduan Bahasa Indonesia](README.id.md)
