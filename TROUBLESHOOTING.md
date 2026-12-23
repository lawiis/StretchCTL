# Troubleshooting & Known Hardware Limitations

## 1. `stretchctl scaling full` Reports `[UNSUPPORTED]`

**Cause:**
Windows CCD (`SetDisplayConfig`) exposes `DISPLAYCONFIG_SCALING_STRETCHED`, `ASPECTRATIOCENTEREDMAX`, `CENTERED`, and `IDENTITY`, but WDDM GPU drivers enforce two restrictions:
1. When your desktop is at native resolution (e.g., `1920x1080` on a `1920x1080` panel), the driver normally locks scaling to `Identity` or `Driver Preferred`.
2. Vendor control panels (especially NVIDIA Control Panel's *"Perform scaling on: GPU"* and *"Override the scaling mode set by games and programs"*) can override Windows CCD scaling.

**Fix:**
1. First switch to a non-native resolution (e.g., `stretchctl set 1280x960 --scaling full`).
2. If black bars remain, configure your GPU Control Panel:
   - **NVIDIA:** NVIDIA Control Panel -> *Display* -> *Adjust desktop size and position* -> Scaling: *Full-screen* -> Perform scaling on: *GPU* -> check *Override the scaling mode set by games and programs* -> *Apply*.
   - **AMD:** AMD Software: Adrenalin Edition -> *Settings* -> *Display* -> enable *GPU Scaling* -> *Scaling Mode: Full panel*.
   - **Intel:** Intel Graphics Command Center -> *Display* -> *General* -> *Scale: Stretched*.

## 2. Desired Resolution (e.g. `1440x1080`) Is Not Listed in `stretchctl modes`

**Cause:**
`stretchctl modes` queries `EnumDisplaySettingsExW`, which returns only resolutions exposed by your monitor's EDID and graphics driver. StretchCTL will never force an unlisted mode or falsely report creating a custom resolution.

**Fix:**
- **NVIDIA:** NVIDIA Control Panel -> *Display* -> *Change resolution* -> *Customize...* -> enable *Enable resolutions not exposed by the display* -> *Create Custom Resolution...* -> add `1440x1080` -> Test & Save.
- **AMD:** AMD Software -> *Settings* -> *Display* -> *Custom Resolutions* -> *Create New*.
- **Intel:** Intel Graphics Command Center -> *Display* -> *Custom Resolutions*.

After saving in the driver control panel, re-run `stretchctl modes` and `stretchctl set 1440x1080`.

## 3. Screen Went Black or Unusable After Changing Resolution

Wait up to 15 seconds (or your configured `--timeout`) without pressing `Y` or `Enter`. StretchCTL automatically restores the snapshot taken before the change.

If you passed `--yes` and want to revert immediately:
- Run `stretchctl restore --latest` (or press `Win+Ctrl+Shift+B` to reset the graphics driver, or reboot into safe mode if needed).

## 4. Previously Selected Monitor Disconnected

If you ran `stretchctl monitor select 1` and later unplugged that monitor, StretchCTL detects the disconnection, logs a warning, and safely falls back to the primary monitor instead of failing or modifying the wrong display.

## 5. Logs and Diagnostics

Run any command with `--verbose` or inspect `%LOCALAPPDATA%\StretchCTL\logs\stretchctl.log` for full details.

## 6. Windows Hardware Verification Procedure

To manually verify real hardware behavior on a Windows 10/11 PC:
1. Run `stretchctl info` and confirm GPU model, monitor friendly name, native resolution, and scaling match Windows Display Settings.
2. Run `stretchctl backup --note "pre-test"` and confirm a JSON file is created under `%LOCALAPPDATA%\StretchCTL\backups\`.
3. Run `stretchctl set 1280x960` **without** `--yes`, observe the desktop resolution change, and wait for the timeout (or press `N`) to confirm automatic rollback restores your native resolution.
4. Run `stretchctl set 1280x960 --scaling full --yes`, verify with `stretchctl info` and `stretchctl scaling status`, then run `stretchctl native --yes` (or `stretchctl restore --latest`) to return to native.
