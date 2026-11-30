# Plugin submod-loader

Mounts third-party add-on folders stored under `md-expansion/addon/<id>/` directly inside the game's VFS and search path cache, without registering `.mod` entries in `~/Documents/Paradox Interactive/Hearts of Iron IV/mod/` or modifying `dlc_load.json`, and without merging files into the `md-expansion/` root.

## Activation
- `activation: requires_mods`, `requires_mods: ["MD Expansion"]` (`plugins/submod-loader/plugin.json`).
- Config & toggle file: `<repo>/submods.conf` (`[submods]` `<id> = on|off`, plus per-submod `[<id>]` overrides for friendly keys or raw `NDefines.Group.KEY = value`). Unlisted folders default to `on`. Read at startup (including `NF_PROD=1` / `run-prod`); disabled addons stay on disk under `md-expansion/addon/` and are skipped before mounting, and active `[<id>]` overrides are written to `build/game/modkit/submod_conf/common/defines/zzzz_submods_conf.lua` and mounted last.
- Kill switch: set `NF_SL_DISABLE=1` to skip mounting addons while keeping the plugin loaded.
- Override folder: set `NF_SL_ADDON_ROOT=<path>` to load addons from another parent directory instead of `<repo>/md-expansion/addon`.
- Override toggle file (dev/test only, ignored when `NF_PROD=1`): set `NF_SL_TOGGLE_FILE=<path>`.

## How it works (`src/submod_loader.cc`)
1. Hooks `sl_mount_mods` (`0x102667380`, `FUN_102667380`), called once during startup (`1007.c:143178`) and editor startup (`1026.c:71347`).
2. Calls the original `FUN_102667380(self)` first, so the game mounts the base game, DLCs, and every enabled playset mod (`Millennium Dawn`, `MD Expansion`, etc.) and populates `replace_path` entries (`DAT_1037f2f40`).
3. Scans `<repo>/md-expansion/addon/` (resolved from the dylib path via `dladdr`, 6 directory levels up) in sorted order and calls `FUN_102c5ede0(dir)` (`0x102c5ede0`, `FUN_102c650c0`) for each subdirectory.
4. `FUN_102c5ede0` mounts each addon at `"/"` with `append = 0` (head of the PhysFS search path, index `0..N-1`) and refreshes `DAT_1037f2f38` (`FUN_102c7b440`). Because Millennium Dawn declares `replace_path = "common/units"` and `"common/technologies"`, `FUN_102c67040` only accepts files from search-path indices `<= MD_index`; mounting at the head ensures addon files pass the `replace_path` filter while `tools/submod.py` (`keep_base` policy) guarantees no unintended base overrides exist.

## Hooks (`hooks.tsv`)
| Hook | Address (unslid) | Purpose |
|---|---|---|
| `sl_mount_mods` | `0x102667380` | Calls original mod mount, then mounts each `md-expansion/addon/<id>/` via `0x102c5ede0`. |
| `sl_enabled_check` | `0x10266afa0` | Pass-through diagnostic observer (`NF_SL_DIAG=1`). |
| `sl_enabled_load` | `0x102668a30` | Pass-through diagnostic observer (`NF_SL_DIAG=1`); gates legacy `NF_SL_WRITE` / `NF_SL_MOUNT` probes. |
| `sl_mod_add` | `0x10266a560` | Pass-through diagnostic observer (`NF_SL_DIAG=1`). |
| `sl_install` | `0x10266e280` | Pass-through diagnostic observer (`NF_SL_DIAG=1`). |
| `sl_diag_check` | `0x102c737d0` | Pass-through diagnostic observer (`NF_SL_DIAG=1`). |
| `sl_diag_walk` | `0x102c62750` | Pass-through diagnostic observer (`NF_SL_DIAG=1`). |

## Diagnostics (`dev/`)
All diagnostic helpers stay in `dev/` behind manual environment switches (default OFF):
- `NF_SL_DIAG=1`: verbose playset/node/walker logging.
- `NF_SL_LOOKUP=1`: looks up localisation keys (`STATE_772`, `fuel_tanker_company`, `ammunition_company`, `logistics_company`, `water_purification_company`) on tick 300 via shared `on_idle`.
- `NF_SL_WRITE=1`, `NF_SL_MOUNT=1`: earlier investigative probes kept for reference.

## Verified in game
- `2026-11-29` (Mac x86_64 build `C9EFC934-BD4F-38E6-A3B7-366D79A1BD67`):
  - `submod-loader` activated via `MD Expansion` (`requires_mods`), loaded 7 hooks, mounted `md-expansion/addon/md-new-companies` at `search_path[0]`.
  - `setup.log`: `SubUnit loaded 'common/units/Extra_companies.txt' #8` and `SubUnit loaded 'common/units/New_land_units.txt' #22`.
  - `modkit.log` (`NF_SL_LOOKUP=1`): `fuel_tanker_company` -> `"Fuel Tanker Company"`, `ammunition_company` -> `"Ammunition Company"`, `logistics_company` -> `"Logistics Company"`, `water_purification_company` -> `"Water Purification Company"`.
  - Initial run caught 3 data bugs in the submod (`helicopter_chassis_type` -> `heavy_tank_amphibious_chassis`, `cnc_equipment_type = 15` in `essential`, dangling `air_recon_bat` in `air_techs.txt`); re-verified after fixing in `submod.json`.
