# macOS backend changes and the installers

## 1. macOS backend: what changes
Keep the current mechanism (patched copy of the executable with a slot table, loader dylib, plugin dylibs), because code pages cannot be patched at run time under Rosetta on this machine. Changes:
1. `hooks.tsv` files disappear; the hook list for the build comes from the bindings of the plugins that are enabled for the build (`nf-resolve` writes the merged list: `name`, address, `stolen_bytes` or relocation spec computed with the existing `patch.py` + capstone). Hook names are generated from the logical ids (`ui.fleet_click` -> `ui_fleet_click`).
2. The patch step needs the executable's UUID and the binding for it; `build` aborts with `unsupported build` and the supported list otherwise.
3. The loader library gains the resolver (static phase at load for non-hook ids such as vtables and globals; hook addresses were already resolved at build time and are cross-checked at load: the loader verifies each hook's prologue equals `E.prologue` and refuses otherwise).
4. A prebuilt-patch mode (below) removes the need for capstone and a compiler on the user's machine.

## 2. Installer UX, macOS (engine only; no mods are touched)
User steps: `git clone <repo>; cd hoi4-new-features; ./install`. Result: an icon "HOI4 Native Features" on the Desktop (or Applications). Double click starts the game.

### `./install` flow
1. Environment: macOS version, `uname -m`; Rosetta present (`/usr/bin/pgrep oahd`); on Apple silicon offer `softwareupdate --install-rosetta --agree-to-license`.
2. Find the game: parse `~/Library/Application Support/Steam/steamapps/libraryfolders.vdf`, look for `appmanifest_394360.acf` and the install dir (`common/Hearts of Iron IV`); if not found ask for the path; remember it in `~/Library/Application Support/hoi4-new-features/config.json`.
3. Identify the build: read the Mach-O UUID and the SHA-256 of the executable. Compare with `supported_builds.json`. If unsupported: print detected version and the supported list, stop, make no change.
4. Requirements: APFS volume and the game on the same volume as the build directory (clones need the same volume); free space check (a non-clone fallback needs about 8 GB); if the game is on a non-APFS volume say so and offer the slow copy.
5. Toolchain: two modes.
   - **Prebuilt (default when available):** the repository (or a release asset) carries prebuilt `libmodkit.dylib` and plugin dylibs for the supported build and a binary patch descriptor (list of file offsets and replacement bytes plus the expected original bytes, produced by the maintainer from the patched copy). The installer verifies the original executable hash, applies the descriptor to a copy with Python's standard library only, and verifies the result hash. No compiler, no capstone.
   - **From source:** `xcode-select --install` check, venv with capstone, `./hoi4nf build` and `install`.
6. Mirror: clone the game root (APFS clones) to `<steam library>/steamapps/common/HoI4NativeFeatures-build/` (same volume as the game, not inside the game folder). The original is never written; the script checks the original hash before and after.
7. Write `config.json` (game path, build dir, build id, installed version, plugin forcing choices).
8. Create the app bundle (below), then run `./doctor` and print its result.
9. Print what was done, where logs are, how to uninstall.

### The app bundle (`HOI4 Native Features.app`)
```
HOI4 Native Features.app/Contents/Info.plist
                       /MacOS/launcher           (bash script, executable)
                       /Resources/AppIcon.icns   (generated from a PNG with iconutil)
```
`launcher` does: (1) read `config.json`; (2) ensure Steam is running (`pgrep -x steam_osx`; if not, `open -a Steam` and wait up to 60 s); (3) compare the hash of the installed original executable with the build id; if the game updated: if the new build is supported, rebuild automatically with a progress dialog (`osascript`), else show a dialog "game version X not supported yet" with a button to open the project page; (4) check that no `hoi4` process runs; (5) back up logs; (6) `exec arch -x86_64 <build>/hoi4_mod.app/Contents/MacOS/hoi4`; (7) on non-zero exit within 30 s show a dialog with the log path. The app is created locally by the installer (not downloaded), so Gatekeeper quarantine does not apply; if the bundle is ever distributed prebuilt, `xattr -dr com.apple.quarantine`.

### `./doctor` (macOS)
Static checks without starting the game: game found, build supported, original hash unchanged, mirror complete (`mirror_check`), loader and plugin dylibs present and match the build id, `plugins.runtime` valid, `nf-verify` static summary, Steam present, Rosetta, disk space; prints OK/WARN/FAIL per line and a one-line verdict.

### `./uninstall`
Removes the app bundle, the build directory, `~/Library/Application Support/hoi4-new-features`; leaves the repository and the game untouched; prints what was removed.

### Update
`git pull && ./install` (idempotent; rebuilds only when the build id or engine version changed).

## 3. Installer UX, Windows
User steps: download the release zip (or clone), run `install.ps1` (right-click, Run with PowerShell; or `install.bat` which calls it). Result: engine files in the game folder and nothing else to launch: the user starts the game from Steam as usual. An optional desktop shortcut starts the game through Steam (`steam://rungameid/394360`) for convenience.

### `install.ps1` flow
1. Find the game: registry `HKCU\Software\Valve\Steam\SteamPath`, `libraryfolders.vdf`, `appmanifest_394360.acf`; ask if not found.
2. Identify the build: PE timestamp, size and SHA-256 of `hoi4.exe`; compare with `supported_builds.json`; unsupported: stop with details.
3. Check the game is not running; check write access to the game folder (Program Files needs elevation; the default Steam library is `C:\Program Files (x86)\Steam`: request elevation only for the copy step).
4. Copy the proxy DLL (`xinput1_3.dll` or the chosen candidate; check it does not already exist from another tool; if it does, pick the alternative proxy and record it), `nf.dll`, `plugins\`, `config`. Never overwrite or modify an original game file. Record every file added in `nf-installed.json` (path and SHA-256).
5. Unblock the files (`Unblock-File`) so SmartScreen does not block loading.
6. Run `doctor` (static): hash, signatures resolved, files present.
7. Print result and where `nf.log` is.

### `doctor.ps1` and `uninstall.ps1`
`doctor`: game found and supported, files from `nf-installed.json` present and unchanged, Steam running or not, resolver static summary through `nf-resolve.exe`. `uninstall`: removes exactly the files listed in `nf-installed.json` and the shortcut.

### Update and Steam verification
If Steam's "verify integrity" removes the added files, the next game start runs without the engine and nothing breaks; `doctor` reports it and the installer restores them. After a game update the supported-builds check runs again.

## 4. Prebuilt artifacts and releases
- Per supported build, the release carries: macOS dylibs and the patch descriptor; Windows `nf.dll` and the proxy; `bindings/*.json`; `supported_builds.json`; checksums file; version notes. Built by a script (`tools/release.sh`) on the maintainer's machine or CI; reproducible build flags (`-ffile-prefix-map`, no timestamps).
- Nothing from the game is in a release. The patch descriptor contains only offsets and replacement bytes for the code the engine inserts (jump instructions and a load command), plus the expected original bytes (a few bytes per hook): verify with the maintainer before publishing that this is acceptable (see `../legal-and-distribution.md`); the alternative is the from-source mode, which computes it locally.
- `supported_builds.json`: list of `{os, arch, version, rev, sha256, binding, status}`; `status` in `supported`, `experimental` (some plugins disabled), `unsupported`.

## 5. Files to create (M7)
`install`, `doctor`, `uninstall` (bash), `tools/make_app.sh`, `tools/apply_patch_descriptor.py`, `tools/make_patch_descriptor.py`, `install.ps1`, `doctor.ps1`, `uninstall.ps1`, `supported_builds.json`, `config.schema.json`, `docs/install-macos.md`, `docs/install-windows.md`, `docs/troubleshooting.md`.
