# Air Overhaul — Stand-off AWACS (Phase 1)

Status: implemented and verified in-game (2026-11-29, macOS x86_64 build UUID `C9EFC934-BD4F-38E6-A3B7-366D79A1BD67`).

## Owner Decisions (2026-11-29)
1. **1-aircraft wings (per unit type, no global flags):** `large_awacs` and `cv_med_awacs` use `land_air_wing_size = 1` / `carrier_air_wing_size = 1` in `md-expansion/common/units/MD_air_units.txt`. Starting 2000 OOBs (`md-expansion/history/units/*_2000_bba.txt`, 12 files) keep the exact same total aircraft counts (`302` total planes across `45` original wings -> `302` 1-plane wings).
2. **6x production cost:** `weap_buff_awacs_1..5` `build_cost_ic` raised to `1055 / 1345 / 1675 / 2065 / 2485` IC (so a complete AWACS costs ~6x base MD) with scaled `aluminium` / `microchips` resources in `md-expansion/common/units/equipment/modules/MD_plane_modules.txt`.
3. **6x bonus + smooth low-efficiency scaling (configurable):** `air_superiority_multiplier = 6.0`, `recon_intel_multiplier = 6.0`, and `min_efficiency = 0.20` in `plugins/air-overhaul/data/balance.json`. A 1-aircraft AWACS wing keeps flying down to `20%` mission efficiency (instead of rounding `<50%` to `0`) with its bonus scaled proportionally by mission efficiency, and `weap_buff_awacs_1..5` carries `night_penalty = -1.0`.
4. **Stand-off orbit & radar range:** `radar_range_km = [500, 750, 1000, 1250, 1500]` for `weap_buff_awacs_1..5` (`[500, 750]` for non-BBA `awacs_equipment_1/2`).
   - Player assigns the AWACS to a target strategic region `R_target` as usual.
   - `air-overhaul` chooses the safest, furthest reachable orbit region `R_orbit` within radar range of `R_target` (prioritizing absence of enemy air activity → own territory (`3`) > allied (`2`) > sea/mixed (`1`) > enemy (`0`) → full radar coverage → maximum stand-off distance).
   - Air superiority and recon intel apply to `R_target` (scaled by `coverage`, `1.0` if radar reaches `R_target` center from a reachable point in `R_orbit`, else proportional down to `partial_coverage_floor = 0.25`).
   - Air-to-air combat is evaluated only in `R_orbit`. If `R_orbit` has no enemy air activity, the AWACS takes zero combat; if enemy air operates in `R_orbit` (or no safe stand-off region is in radar range), the AWACS is intercepted and punished normally.
5. **Airborne Radar Map Visibility (peace and war):** `ao_fog_update` (`0x102568f30`, `CFogOfWar::Update`) projects `radar_fog_intel` (`200` by default in `balance.json`) onto covered land provinces in `R_target` via `0x102568b30` whenever the AWACS is actively flying (`mission+0xe0 > 0`), revealing units on the map equally in peacetime and wartime.

## Verified In-Game Evidence (2026-11-29)
- **Hook & self-test load (`Brazil 2016` save):** `air_overhaul.dylib` loaded cleanly with all 9 hooks (`ao_hourly_update`, `ao_air_threads`, `ao_active_planes`, `ao_air_sup`, `ao_recon_tick`, `ao_combat_country`, `ao_combat_resolve`, `ao_mission_exec`, `ao_fog_update`), `nf_selftest` passed, `balance.json` loaded (`222` strategic regions cached, `map width 5632 px`), zero AWACS/OOB/mod errors in `error.log`.
- **1-plane wing size & 6x IC cost (`awacs_probe.cc`):** `EMB 145 AEWC` (`large_awacs`) reported `count=1 ws_land=1 ic=1192.5 range=2777km`.
- **Stand-off orbit selection & partial coverage:**
  - Peacetime & war with safe stand-off (`BRA` `tag=152`, `lv=2`, `750 km` radar, `target=124 'Venezuela'`): orbited in `163 'Amazonas'` (`standoff=1482km cov=1.00 enemy_in_orbit=0`, `sup=307.6` at `100%` eff, `215.3` at `70%` eff). Also verified on `USA 133 -> Cuba 212` (`orbit=53 'Caribbean Sea'`, `sup=307.6`) and `CHI 88 -> Taiwan Strait 193` (`orbit=164 'Eastern China'`, `sup=222.0`).
- **Dynamic war evasion & orbit combat (`BRA` vs `VEN`, `ao_war_p2.cc`):**
  - When `VEN` (`168`) fighters operated in `163 'Amazonas'`, `BRA` AWACS automatically shifted orbit to `195 'Northern Andes'` (`enemy_in_orbit=0`).
  - When `163`, `195`, `53`, and `124` were all contested, `BRA` AWACS shifted to `59 'Demerara Plain'` (`standoff=1355km cov=0.65 enemy_in_orbit=0`, `sup` scaled by `0.65` to `140.5`).
  - When all reachable stand-off regions were contested (`enemy_in_orbit=1` in `163 'Amazonas'` against `37` `VEN` `F-16A`s), `BRA` AWACS entered real air-to-air combat in `163` and was shot down (`count=1 -> 0`, `sup=0.0`).
- **Airborne radar fog-of-war (`ao_fog_update`):** Confirmed `caracas(8113)=200`, `brazil(5168)=255`, `other(10747)=0` in live fog map memory.
- **Inactive baseline (`NF_DEACTIVATE=air-overhaul`):** `plugin air-overhaul: inactive`, `BRA` AWACS returned to vanilla 1x air superiority (`307.6 -> 51.3`) with zero crashes.
- **2000 OOB split check:** Static script across all 12 `md-expansion/history/units/*_2000_bba.txt` files confirmed `196` land + `106` carrier/scout = `302` planes preserved `1:1` as `302` wings with `amount = 1` (`max=1`).
- **Not yet tested in-game:** starting a fresh 2000 campaign at runtime to inspect `USA`/`SOV` deployed wings, carrier AWACS (`cv_med_awacs`) in naval combat, and reading the intel ledger UI values (`ao_recon_tick` multiplier is verified by code inspection).
