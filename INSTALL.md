# Installing StretchCTL

## Requirements

- Windows 10 (64-bit) or Windows 11 (64-bit)
- x64 architecture
- No external runtimes required (static standalone executable)

## Option 1: Portable ZIP Package

1. Extract `StretchCTL-1.1.0-win64.zip` to a folder of your choice, such as `C:\Tools\StretchCTL\`.
2. Add that folder to your user `PATH` environment variable (optional, recommended):
   ```powershell
   $oldPath = [Environment]::GetEnvironmentVariable("Path", "User")
   [Environment]::SetEnvironmentVariable("Path", "$oldPath;C:\Tools\StretchCTL", "User")
   ```
3. Open a new terminal and verify:
   ```powershell
   stretchctl --version
   stretchctl info
   ```

## Option 2: Use Built Release Binary

Copy `build\release\stretchctl.exe` anywhere on your `PATH`.

## Option 3: Short `ctl` Trigger (this repository)

The repository ships a `bin\` folder so the tool can be called as `ctl` from any
directory:

1. `bin\ctl.exe` is a copy of the release build. Refresh it after each rebuild:
   ```powershell
   Copy-Item build\release\stretchctl.exe bin\ctl.exe -Force
   ```
2. Add `D:\stretchCTL\bin` (or your checkout path) to your user `PATH`:
   ```powershell
   $p = [Environment]::GetEnvironmentVariable("Path", "User")
   if ($p -notlike "*\stretchCTL\bin*") {
     [Environment]::SetEnvironmentVariable("Path", "$p;D:\stretchCTL\bin", "User")
   }
   ```
3. Open a **new** terminal, then: `ctl modes`, `ctl set 2`, `ctl info`.

## Application Data Directory

On first run, StretchCTL automatically initializes its workspace under `%LOCALAPPDATA%\StretchCTL\`:

```
%LOCALAPPDATA%\StretchCTL\
├── config\
│   └── config.json       # Selected default monitor, timeout, log settings
├── profiles\             # Saved display profiles (*.json)
├── backups\              # Automatic & manual display snapshots (*.json)
├── logs\
│   └── stretchctl.log    # Rotating diagnostic logs
└── cache\                # Runtime cache directory
```

No Windows registry keys are modified for StretchCTL configuration, and no network access or telemetry is used.

## Uninstalling

1. Restore your desired native display configuration (`stretchctl native --yes`).
2. Remove `stretchctl.exe` from your installation folder / `PATH`.
3. Optionally delete `%LOCALAPPDATA%\StretchCTL\`.
