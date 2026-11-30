# Plugin `air-overhaul`

Air combat, mission, and stand-off AWACS overhaul for Millennium Dawn (`MD Expansion`).

## Features
- **Stand-off AWACS (`src/ao_awacs.h` + `md-expansion/`):**
  - Wing size = `1` aircraft per wing (`large_awacs` and `cv_med_awacs` in `md-expansion/common/units/MD_air_units.txt`, plus 2000 OOB wings split 1:1 into 1-plane wings).
  - ~6x production cost (`weap_buff_awacs_1..5` in `md-expansion/common/units/equipment/modules/MD_plane_modules.txt`).
  - 6x air superiority and recon intel bonus per aircraft (configurable in `data/balance.json`).
  - Stand-off orbit selection: AWACS stays assigned to its target strategic region, computes the safest/furthest reachable strategic region within radar range (`500 / 750 / 1000 / 1250 / 1500 km` by level), projects its bonus onto the target region, and only enters air-to-air combat in its orbit region (immune when orbiting outside enemy air coverage; intercepted normally if enemy air operates in its orbit region).

## Hooks (`hooks.tsv`)
| Hook | Address | Role | Evidence |
|---|---|---|---|
| `ao_hourly_update` | `0x100a07960` | `CStrategicAirManager::HourlyUpdate`: sets `g_in_hourly` and cleans up any combat swaps at return. | Confirmed (Ghidra decompile) |
| `ao_air_threads` | `0x100a05450` | Builds region/enemy-air map and plans AWACS stand-off orbits on main thread before worker passes. | Confirmed (Ghidra decompile) |
| `ao_active_planes` | `0x10002c3d0` | Keeps 1-plane AWACS wings airborne down to `min_efficiency` (`0.20`) instead of rounding `<50%` to `0`. | Confirmed (Ghidra decompile) |
| `ao_air_sup` | `0x1000350b0` | Scales AWACS `air_superiority` (`mission+0xe8`) by `air_superiority_multiplier * coverage * efficiency`. | Confirmed (Ghidra decompile) |
| `ao_recon_tick` | `0x1000315e0` | `CAirMission::ProcessAirRecon`: scales AWACS recon intel count by `recon_intel_multiplier * coverage * efficiency`. | Confirmed (Ghidra decompile) |
| `ao_combat_country` | `0x1009fd040` | Swaps `mission+0x30` to `orbit_region` and recomputes `mission+0x58` (`0x1000270a0`) for air-to-air combat resolution. | Confirmed (Ghidra decompile) |
| `ao_combat_resolve` | `0x10002d190` | Filters AWACS missions out of `attackers`/`defenders` in any region != `orbit_region`. | Confirmed (Ghidra decompile) |
| `ao_mission_exec` | `0x10002fe70` | Restores `mission+0x30` to `target_region` before executing recon/ground/naval missions. | Confirmed (Ghidra decompile) |
| `ao_fog_update` | `0x102568f30` | `CFogOfWar::Update`: projects `radar_fog_intel` (`200`) onto covered land provinces in `target_region` while AWACS is active (peace and war). | Confirmed (Ghidra decompile) |

## Activation & Settings
- Activation: `requires_mods`: `["MD Expansion"]`.
- `data/balance.json`: `awacs.radar_range_km`, `awacs.non_bba_radar_range_km`, `awacs.air_superiority_multiplier`, `awacs.recon_intel_multiplier`, `awacs.partial_coverage_floor`, `awacs.map_scale_pixel_to_km`.
- Env `NF_AO_DIAG=1` (or export `ao_diag_log = 1`): verbose hourly AWACS orbit log.
- Console command `mk_air_overhaul`: prints plugin status, balance config, and active AWACS orbits.

## Verification status
- Compiled, hook-checked (`./hoi4nf check` — 156 total hooks, 0 conflicts), and verified in-game (2026-11-29, `Brazil 2016` save):
  - **Verified in-game:** `EMB 145 AEWC` (`count=1`, `ws_land=1`, `ic=1192.5`); stand-off orbits (`BRA -> 163`, `USA -> 53`, `CHI -> 164`); 6x air superiority (`307.6` lv2, `222.0` lv1) + efficiency (`215.3` at 70%) + partial coverage (`cov=0.65`, `140.5`); dynamic evasion (`163 -> 195 -> 59`) when enemy fighters contest orbit regions; real air-to-air combat and loss (`count=1 -> 0`) when `enemy_in_orbit=1`; peacetime/wartime radar fog-of-war (`caracas=200`); `NF_DEACTIVATE=air-overhaul` baseline (`sup=51.3`, 1x vanilla); zero AWACS/OOB errors in `error.log`.
  - **Verified statically:** all 12 `*_2000_bba.txt` OOB overrides preserve exact aircraft totals (`302` planes -> `302` 1-plane wings).
  - **Not yet tested in-game:** fresh 2000 start OOB load, `cv_med_awacs` carrier AWACS, intel ledger recon readout (`ao_recon_tick`).
