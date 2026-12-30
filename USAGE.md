# StretchCTL Usage Guide

## Global Options

Global flags can be placed before or after the command:

| Flag | Description |
| :--- | :--- |
| `-h`, `--help` | Show general help or `stretchctl help <command>` |
| `-v`, `--version` | Show StretchCTL version |
| `-m`, `--monitor <target>` | Target monitor by index (`0`), device (`DISPLAY1` / `\\.\DISPLAY1`), or name |
| `-y`, `--yes`, `--no-confirm` | Skip confirmation prompt (for non-interactive scripts) |
| `--timeout <sec>` | Override confirmation rollback timeout (1–300 seconds; default: 15) |
| `--json` | Emit structured JSON output |
| `--verbose` | Print diagnostic log lines to stderr |

## Commands

### Display Information

```powershell
stretchctl info
stretchctl info --json
stretchctl info --monitor 1
```

### Resolution Manager

```powershell
# List grouped resolutions and supported refresh rates
stretchctl modes            # also the default when run with no arguments
stretchctl modes --aspect 4:3
stretchctl modes --all

# Set resolution BY NUMBER from the modes list (fastest)
stretchctl modes            # shows [1] 1920x1080, [2] 1440x1080, ...
stretchctl set 2            # applies 1440x1080
stretchctl set 2 60         # ...at 60 Hz
stretchctl set 1 --aspect 4:3   # numbering follows the filtered list

# Set resolution by exact size (manual form)
stretchctl set 1280x960
stretchctl set 1440x1080@60 --scaling full
stretchctl set 1024x768 75 --yes

# Restore native resolution
stretchctl native
stretchctl native --yes
```

### Desktop Stretch Scaling

```powershell
stretchctl scaling status
stretchctl scaling full
stretchctl scaling aspect
stretchctl scaling center
stretchctl scaling identity
```

Notes on scaling behavior:
- StretchCTL applies Windows CCD scaling via `QueryDisplayConfig` / `SetDisplayConfig` and re-queries CCD afterward to verify whether the driver accepted and retained the requested mode.
- At native resolution (for example, `1920x1080` on a `1920x1080` monitor), GPU drivers commonly lock CCD scaling to `Identity` or `Driver Preferred` until a lower non-native resolution is active.
- Driver-level "Perform scaling on: GPU vs Display" and "Override the scaling mode set by games and programs" are not exposed by standard Windows CCD APIs; when unsupported, StretchCTL reports the limitation honestly and prints vendor control-panel steps.

### Profiles

```powershell
stretchctl profile list
stretchctl profile save gaming --description "1280x960 stretched"
stretchctl profile save gaming --overwrite
stretchctl profile apply gaming
stretchctl profile apply gaming --yes
stretchctl profile export gaming .\gaming.json
stretchctl profile import .\gaming.json
stretchctl profile delete gaming
```

### Backup & Restore

Every resolution, native, scaling, or profile-apply operation creates an automatic snapshot in `%LOCALAPPDATA%\StretchCTL\backups\` when `auto_backup` is enabled.

```powershell
stretchctl backup --note "Before testing 4:3"
stretchctl restore --list
stretchctl restore --latest
stretchctl restore bkp_20261207_120000_001_1
```

Every `restore` also snapshots the CURRENT state first (pre-restore backup) and
asks for confirmation, so a wrong restore can itself be undone. Use `--yes` in
scripts.

### Multi-Monitor Management

```powershell
stretchctl monitor list
stretchctl monitor select 0
stretchctl monitor select DISPLAY2
stretchctl monitor status
stretchctl monitor status 1
```

### Web GUI

```powershell
stretchctl gui                    # starts a localhost server and opens the browser
stretchctl gui --port 9000        # custom port (default 8765; auto-increments if busy)
stretchctl gui --no-browser       # server only, open the URL manually
```

The GUI binds to `127.0.0.1` only (never exposed to the network) and provides the same
safety model as the CLI: every change creates an automatic backup and starts a
keep/revert countdown that reverts the display if not confirmed.

## Exit Codes

| Code | Meaning |
| :--- | :--- |
| `0` | Success |
| `1` | General runtime or Windows API error |
| `2` | Invalid CLI syntax or validation failure |
| `3` | Unsupported hardware or driver operation |
| `4` | Monitor, profile, or backup not found |
| `5` | Display change reverted / rolled back (not confirmed or timed out) |
