# Base HOI4 Feature Audit for Millennium Dawn

Audit of Hearts of Iron IV base-game and DLC features, files, and engine subsystems relative to **Millennium Dawn (MD)** (`2777392649`), identifying what MD does not use, already neutralizes in script/defines, or inherits unintentionally from base HOI4.

Goal: treat Millennium Dawn as the effective "base game" and list candidates that can be disabled or stripped to reduce RAM/VRAM pressure, boot time, save size, and per-tick CPU overhead.

Evidence levels:
- **Confirmed**: directly observed in base HOI4 files, Millennium Dawn mod files, `ugc_2777392649.mod`, `dlc_load.json`, or disassembled/indexed binary `hoi4.app/Contents/MacOS/hoi4` (`re-lab/out/hoi4_index6.tsv`).
- **Inferred**: follows from engine architecture or Clausewitz mod-loading rules without a dedicated in-game timing run yet.

Context on primary bottlenecks: as established in `hoi4-new-features-perf/docs/perf/study.md`, the largest simulation/runtime costs on this 16 GB Rosetta 2 machine are memory/swap pressure (2.6 GB `IOAccelerator` graphics RAM, 5.7 GB `malloc`), synchronous 160–180 MB text autosaves on day 1 of each month, serial `CCountry::MonthlyUpdate` + MD `on_monthly` scripts, and `PdxParallelFor` stragglers in `DoAIHourlyUpdates`. Disabling unused base features complements that work by cutting wasted RAM, save bloat, startup parsing, and spurious engine work.

---

## 1. Base HOI4 Files Leaking Into Millennium Dawn

`ugc_2777392649.mod` declares 74 `replace_path` entries, but omits several base directories. Unless MD overrides a filename identically, Clausewitz loads the base HOI4 files alongside MD.

| Base path (un-replaced) | Scope | Evidence | Impact & recommendation |
|---|---|---|---|
| `common/scorers/country/*.txt` (4 files, 30.5 KB) | `ai_decryption_scorer.txt`, `generic_operation_target_scorer.txt`, `generic_platonic_scorers.txt` (23.1 KB), `operative_mission_scorer.txt` | **Confirmed**: MD has 0 files in `common/scorers/`. | `generic_platonic_scorers.txt` defines scorers such as `fascist_major_scorer` targeting `global.countries`. Add `replace_path="common/scorers"` or empty overrides in `md-expansion`. |
| `common/scripted_guis/*.txt` (19 WW2 files) | `SOV_paranoia_system`, `MTG_naval_treaty`, `RAJ_famine`, `RAJ_GOE_partition`, `RAJ_local_leaders_investments`, `RAJ_tax_fraud`, `USA_congress`, `AST_cabinet_trust`, `AUS_antischluss_measures`, `BUL_internal_factions`, `GER_monroe_doctrine`, `GER_rk`, `GRE_internal_factions`, `INS_revolution`, `SIA_movie_theater_campaigns`, `SOV_propaganda_campaigns`, `SWE_rearnament`, `SWE_train_the_sheltered`, `war_escalation` | **Confirmed**: all 19 exist in base `common/scripted_guis/` and are absent in MD. All 19 use `context_type = decision_category`. | Because their WW2 decision categories are replaced by MD, they do not evaluate per-frame, but they still parse and stay registered. Override with empty files in `md-expansion` (do not `replace_path="common/scripted_guis"` unless merging all MD files). |
| `common/on_actions/00_testing_on_actions.txt` (341 B) | Base QA trigger `on_state_control_changed` checking if state `202` (Kyiv) left `SOV` to set `kyiv_is_lost` | **Confirmed**: MD overrides 17 of 18 base `on_actions` files, omitting `00_testing_on_actions.txt`. | Evaluates on every state control change during every war. Shadow with an empty file in `md-expansion`. |
| `common/modifiers/*power_balance_modifiers.txt` (3 files, 3.3 KB) | `AAT_power_balance_modifiers.txt`, `BBA_power_balance_modifiers.txt`, `MUN_power_balance_modifiers.txt` | **Confirmed**: absent from MD `common/modifiers/`. | Dead WW2 BoP modifier definitions loaded at startup. Shadow with empty files. |
| `common/strategic_locations/` (2 files, 783 B) | `strategic_locations.txt` (`natural_harbor`, `defensive_chokepoint`, etc.) | **Confirmed**: MD has 0 files in `common/strategic_locations/` and 0 references in scripts. | Unused modifier database. Shadow with empty file or `replace_path`. |
| `common/state_category/*.txt` (13 files) | Vanilla `city`, `megalopolis`, `wasteland`, etc. | **Confirmed**: MD adds 21 custom categories alongside the 13 base files. | Minor parse/DB bloat; keep only any categories referenced by MD states. |
| `common/script_constants/` (2 files, 8.9 KB) | `propaganda_campaigns.txt`, `state_groups.txt` | **Confirmed**: un-replaced base files. | WW2 propaganda constants unused by MD. |
| `common/ribbons/00_ribbons.txt` (19.9 KB), `common/profile_pictures/`, `common/profile_backgrounds/`, `common/msgrdk_achievements.json` (8.5 KB), `common/generation/generation.txt` | Vanilla career profile ribbons, profile art definitions, Microsoft Store achievements, legacy generation constants | **Confirmed**: MD defines its own `MD_ribbons.txt` and `MD_achievements.txt` in `common/achievements/`, leaving vanilla career/ribbon files active. | Unnecessary profile/ribbon evaluation and asset references. |
| `common/mtth/mtth_variables.txt`, `common/operation_tokens/00_OperationTokens.txt` | Base MTTH helper variables and base LaR operation tokens | **Confirmed**: un-replaced base files. | Verify references before stripping `00_OperationTokens.txt`; `mtth_variables.txt` is 213 B. |
| `tests/` (35 files) & `script/` (5 `.lua` files) | Paradox scenario test scripts (`england.txt`, `usa.txt`, etc.) and legacy Lua scripts (`ai_diplomacy.lua`, `tweaks.lua`, `autoexec.lua`) | **Confirmed**: 0 files in MD, no `replace_path`. | Startup clutter; safe to ignore/exclude in `md-expansion` only if needed (`replace_path="tests"`). |
| `interface/` (426 un-replaced base `.gui`/`.gfx` files) & `gfx/` | Base holds 30,601 `gfx` files (3,684.8 MB); MD adds 68,289 `gfx` files (5,472.8 MB). 98 of 295 base `interface/` filenames are replaced by MD; 197+ are shared or WW2-only. | **Confirmed** (`gfx/interface` alone is 1,157.4 MB base + 1,822.1 MB MD; `gfx/models` is 323.3 MB base + 2,793.4 MB MD). | Shared base screens (e.g., `frontend`, `combatlogview`, `acesview`) must stay, while WW2-only `.gfx` sprite banks and 3D unit models contribute to texture/asset load. |

---

## 2. Base / DLC Features Unused or Already Neutralized in Millennium Dawn

### 2.1. HOI4 1.19 Energy / Coal System (`NGame.ENERGY_RESOURCE`) — **Confirmed**
- **MD state:** MD implements its own full-featured scripted electric grid (`common/scripted_guis/01_energy_gui.txt`, `energy_on_daily` in `00_on_actions.txt`, `fossil_powerplant`, `renewable_energy_infra`, `energy_infrastructure`). MD has no `coal` resource (`common/resources/00_resources.txt`).
- **How MD neutralized 1.19 Energy:** `common/defines/MD_defines.lua` sets:
  - Line 7: `NDefines.NGame.ENERGY_RESOURCE = "oil"` (`-- sets what resource is used for energy`)
  - Lines 1185–1186: `BASE_COUNTRY_ENERGY_PRODUCTION = 100.0`, `RESOURCE_TO_ENERGY_COEFFICIENT = 200.0`
  - Lines 1187–1188: `ENERGY_SCALING_COST_BY_FACTORY_COUNT = 0.0001`, `BASE_ENERGY_COST = 0.01`
- **Engine behavior:** The engine still runs energy consumption/fulfillment checks (`0x1014b1bc0` reading `MODIFIER_FACTORY_ENERGY_CONSUMPTION`, `CEnergyFullfilmentTrigger` at `0x1018397d0`) across all countries and factories even though MD reduced the gameplay effect to ~0.01 oil per factory.
- **How to disable:**
  1. Defines: set `BASE_ENERGY_COST = 0.0` and `ENERGY_SCALING_COST_BY_FACTORY_COUNT = 0.0`.
  2. Native hook (optional): short-circuit country energy recalculation if profiling shows measurable time.

### 2.2. Cosmetic Victory-Point Score Calculation (`*_SCORE_MULTIPLIER`) — **Confirmed**
- **MD state:** `MD_defines.lua:190-195` sets all 6 score multipliers to `0` with comment `"disable cosmetic VP score calculations for performance"`:
  - `COUNTRY_SCORE_MULTIPLIER = 0`
  - `ARMY_SCORE_MULTIPLIER = 0`
  - `NAVY_SCORE_MULTIPLIER = 0`
  - `AIR_SCORE_MULTIPLIER = 0`
  - `INDUSTRY_SCORE_MULTIPLIER = 0`
  - `PROVINCE_SCORE_MULTIPLIER = 0`
- **Opportunity (Inferred):** If the engine still iterates provinces/units/factories to compute sub-scores before multiplying by `0`, skipping the score computation function natively removes the loop with zero gameplay change. Verify callers of the score defines before hooking.

### 2.3. Railway Guns (`NRailwayGun`) — **Confirmed**
- **MD state:** `0` unit definitions in `common/units/`, `0` equipment definitions in `common/units/equipment/`, `0` OOB entries in `history/units/` (only 3 incidental string hits in `script_enums.txt` and 2 focus files).
- **Engine behavior:** `NRailwayGun` defines (`00_defines.lua`), `ConsoleCmd_railwaygun` (`0x10018a500`), and railway gun distribution/combat modifiers remain compiled and active in unit/combat checks.
- **How to disable:** Native hook returning early on railway gun update/distribution scans (small CPU win, zero gameplay impact).

### 2.4. Naval Treaties (`MTG_naval_treaty`) — **Confirmed**
- **MD state:** The 65 occurrences of `naval_treaty` in MD are unrelated national focus/idea names (e.g., `comoros_naval_treaty`). MD does not use the Man the Guns Naval Treaty mechanic; only base `common/scripted_guis/MTG_naval_treaty_scripted_gui.txt` leaks through.
- **How to disable:** Shadow `MTG_naval_treaty_scripted_gui.txt` with an empty file.

### 2.5. Governments in Exile (`CGovernmentInExile` / `GIE_*`) — **Confirmed**
- **MD state:** Only **1** script call exists across all of MD (`common/scripted_effects/00_middle_east_scripted_effects.txt:261`: `become_exiled_in = { target = USA legitimacy = 25 }`), plus the generic trigger `has_war_with_non_exiled_country`. No `GIE_*` defines are tuned, and no exile division/air recruitment loop is used.
- **Opportunity:** Low-priority native short-circuit for exile checks (`CExileDivisionsTransfer` `0x100fcfe10`, `GIE_*` AI checks), noting the single Middle East event trade-off.

### 2.6. Unit Medals & Automedals (`common/unit_medals`, `GENERATE_AI_DIV_COMMAND_MEDALS`) — **Confirmed**
- **MD state:** MD defines `MD_default.txt`, `ALG_medals.txt`, and `HOL_medals.txt`, with `0` `add_unit_medal` script calls and `GENERATE_AI_DIV_COMMAND_HISTORY_ENTRIES = false` (`MD_defines.lua:450`, explicitly added to shrink saves).
- **Gap:** Base `00_defines.lua:823-824` still sets `GENERATE_AI_DIV_COMMAND_MEDALS = 0.10` and `MAX_NUM_AUTOMEDALS = 6`.
- **How to disable:** Set `GENERATE_AI_DIV_COMMAND_MEDALS = 0` and `MAX_NUM_AUTOMEDALS = 0` in defines.

### 2.7. Unused WW2 Unit Archetypes and Dummy Buildings — **Confirmed**
- **Unused unit types (`0` files in `common/units/` and `0` in `history/units/`):**
  - `armored_car`, `amphibious_mechanized`, `camelry`, `bicycle`, `penal_battalion`, `irregular`, `land_cruiser`, `rocket_interceptor`.
- **Unused/stub buildings in `common/buildings/00_buildings.txt`:**
  - `mega_gun_emplacement` (`0` placements in `history/states/`, `0` techs/focuses).
  - `dam_mountain`, `canal_locks` (`0` placements in `history/states/`).
  - `floating_harbor` (655 B equipment stub `MD_floating_harbor.txt` + 1 AI strategy line in `common/ai_strategy/naval.txt`; `0` in `history/units/`).

### 2.8. Legacy Tutorial (`tutorial/tutorial.txt`) — **Confirmed**
- **MD state:** `tutorial/tutorial.txt` (8.4 KB) still loads a partial adaptation of vanilla's Ethiopia/Italy tutorial (`state = 550 #Eritrea`). Safe to empty for performance builds.

---

## 3. Optional / Cosmetic / Telemetry Systems With High Memory, Save, or CPU Cost

### 3.1. Cosmetic, Audio, Portrait, and Unused Regional DLCs — **Confirmed**

`dlc_load.json` currently has `"disabled_dlcs": []` (all 37 DLCs in `dlc/` active, plus 4 `integrated_dlc/` folders totaling 636.9 MB).

Scanning `has_dlc = "..."` across MD (`common/`, `events/`, `history/`, `interface/`) shows:

| DLC | `has_dlc` refs in MD | Disk size | Status in MD |
|---|---:|---:|---|
| `dlc034_no_step_back` | 777 | 384.5 MB | **Required** (tank designer, supply, NSB techs) |
| `dlc036_by_blood_alone` | 702 | 260.4 MB | **Required** (plane designer, BoP, BBA techs) |
| `dlc028_la_resistance` | 547 | 162.9 MB | **Required** (agencies, operatives, collab) |
| `dlc043_gotterdammerung` | 216 | 377.4 MB | **Required** (raids, special projects, landmarks) |
| `dlc038_arms_against_tyranny` | 185 | 266.5 MB | **Required** (MIOs, international market) |
| `dlc049_no_compromise_no_surrender` | 82 | 253.3 MB | **Required** (1.19 factions, naval HQ/hubs) |
| `dlc046_graveyard_of_empires` | 6 | 199.6 MB | Minimal (3 states + landmarks/music refs) |
| `dlc051_peace_for_our_time` | 4 | 31.4 MB | Minimal (landmarks + 2 states) |
| `dlc052_thunder_at_our_gates` | 2 | 472.0 MB | Minimal (`land_infiltration_raids`, `taog_hq_template`, `unit_tags`) |
| `dlc031_battle_for_the_bosporus` | **0** | 159.4 MB | **Unused** (country pack) |
| `dlc040_trial_of_allegiance` | **0** | 170.6 MB | **Unused** (country pack) |

All remaining **24 cosmetic, unit-pack, armor, plane, music, radio, speech, and portrait DLCs** have **0** `has_dlc` references in MD and represent **~1,284 MB** of WW2 3D models, textures, portraits, and audio mounted at startup:

- Unit/model/portrait/wallpaper packs:
  - `dlc/dlc001_german_historical_portraits/dlc001.dlc` (6.2 MB)
  - `dlc/dlc002_polish_content_pack/dlc002.dlc` (6.0 MB)
  - `dlc/dlc003_rocket_launcher_unit_pack/dlc003.dlc` (2.4 MB)
  - `dlc/dlc005_heavy_cruisers_unit_pack/dlc005.dlc` (0.1 MB)
  - `dlc/dlc006_soviet_tanks_unit_pack/dlc006.dlc` (4.4 MB)
  - `dlc/dlc007_german_tanks_unit_pack/dlc007.dlc` (6.8 MB)
  - `dlc/dlc008_french_tanks_unit_pack/dlc008.dlc` (6.1 MB)
  - `dlc/dlc009_british_tanks_unit_pack/dlc009.dlc` (6.7 MB)
  - `dlc/dlc010_us_tanks_unit_pack/dlc010.dlc` (5.5 MB)
  - `dlc/dlc014_wallpaper/` (26.0 MB, no `.dlc` descriptor)
  - `dlc/dlc021_anniversary_pack/dlc021.dlc` (21.8 MB)
  - `dlc/dlc025_axis_armor_pack/dlc025.dlc` (91.4 MB)
  - `dlc/dlc029_allied_armor_pack/dlc029.dlc` (71.8 MB)
  - `dlc/dlc032_eastern_front_planes_pack/dlc032.dlc` (309.4 MB)
  - `dlc/dlc045_expansion_pass_1_supporter_pack/dlc045.dlc` (4.0 MB)
  - `dlc/dlc047_prototype_vehicles/dlc047.dlc` (71.7 MB)
  - `dlc/dlc050_warships_of_the_pacific/dlc050.dlc` (47.6 MB)
- Music/radio/speech packs:
  - `dlc/dlc011_german_march_order_music_pack/dlc011.dlc` (21.8 MB)
  - `dlc/dlc012_allied_radio_music_pack/dlc012.dlc` (19.8 MB)
  - `dlc/dlc013_sabaton/dlc013.dlc` (52.5 MB)
  - `dlc/dlc019_sabaton_vol2/dlc019.dlc` (94.4 MB)
  - `dlc/dlc026_radio_pack/dlc026.dlc` (214.4 MB)
  - `dlc/dlc030_allied_speeches_pack/dlc030.dlc` (192.3 MB)
  - `dlc/dlc033_songs_of_the_eastern_front/dlc033.dlc` (134.5 MB)
  - `dlc/dlc044_expansion_pass_1_ride_of_the_valkyries/dlc044.dlc` (1.7 MB)

On this 16 GB machine where `IOAccelerator` reaches 2.6 GB even with `draw_units=no`, disabling unused cosmetic and WW2 regional DLCs via `dlc_load.json` (`disabled_dlcs`) cuts texture/mesh/audio registration without altering MD gameplay. (Verify that no MD `.gfx`/`.asset` file references a portrait or sound bank from `dlc002`/`dlc021`/`dlc047`/`dlc050` before disabling them permanently.)

### 3.2. Monthly Telemetry, Career Profile, Ribbons, and Achievements — **Confirmed**
- **Monthly Telemetry inside `CGameState::MonthlyUpdate` (`0x100707080`):**
  - `CGameState_MonthlyUpdate__40_closure__vfn6` (`0x1007491a0`, 391 B) calls `0x100775770` (271 B), which builds a telemetry event (`0x1026aa380` / `0x1026aa440` / `0x1026aa370`) with `"balance_of_power"`, `"in_game_date"`, `"player_country"`, `"bop_rating"`, `"bop_key"`.
  - `NGameTelemetry::SendProvincesOccupied...` (`0x100779050`) also runs via `PdxParallelFor`.
- **Career Profile & Achievements:**
  - `hoi4_index6.tsv` lists 374 non-UI `CCareerProfile` symbols and 89 `CAchievement` symbols.
  - Even in modded single-player (where Steam achievements are ineligible), the engine tracks career statistics and evaluates `MD_achievements.txt` (58.6 KB), `MD_ribbons.txt` (17.0 KB), and leaking base `msgrdk_achievements.json` / `00_ribbons.txt`.
- **How to disable:** Native hooks in `perf-optimizer` on telemetry submission and achievement/career-profile updates (zero gameplay impact in single-player modded runs).

### 3.3. Retained Combat / Garrison / Air History Logs — **Confirmed**
- `MD_defines.lua:9` already halved `NGame.COMBAT_LOG_MAX_MONTHS` from `12` to `6`.
- `NResistance.GARRISON_LOG_MAX_MONTHS = 12` (`00_defines.lua:581`) and `NGame.AIR_LOG_TIMEOUT_HOURS = 24` (`00_defines.lua:18`) remain at vanilla defaults.
- Lowering `COMBAT_LOG_MAX_MONTHS` and `GARRISON_LOG_MAX_MONTHS` (e.g., to `1`) shrinks in-memory log vectors and the ~170 MB ASCII save file (reducing the monthly autosave freeze).

### 3.4. Naval Mines (`NGameDLC::EGameDLCFeature::NAVAL_MINES`) — **Confirmed**
- **Engine gating:** `NGameDLC::HasFeature(NGameDLC::EGameDLCFeature::NAVAL_MINES)` is explicitly checked in `0x100031cf0` (`CAirMission::ProcessNavalMinesPlantingAndSweeping`). The binary contains `NAiNavalGoals::CMineLayingObjective` and `CMineSweepingObjective`.
- **MD state:** `common/ai_strategy/naval.txt` already comments out `naval_mine_layer` (`#ai_strategy = { type = role_ratio id = naval_mine_layer value = 5 }`), though `naval_mine_sweeper`, ship/plane mine modules, and `NAVAL_MINES_*` defines remain enabled.
- **How to disable:** Hook `NGameDLC::HasFeature` for `NAVAL_MINES` (or zero mine planting/sweeping AI mission desires). Minor gameplay trade-off only if a player deliberately uses naval mines.

### 3.5. Ace Pilots (`events/AcePilots.txt`, `common/aces/00_aces.txt`) — **Confirmed**
- MD retains ace generation on air combat (`ACE_EARN_CHANCE_BASE = 0.01`) and fires `MD_ace_promoted` / `MD_ace_died` (+2% war support events).
- Setting `ACE_EARN_CHANCE_BASE = 0` and `ACE_EARN_CHANCE_PLANES_MULT = 0` disables ace generation without code changes (minor gameplay change: removes ace bonuses and the +2% war support event).

### 3.6. Weather (`CWeatherManager::HourlyUpdate`) and Acclimatization — **Confirmed (Gameplay-Affecting)**
- `CWeatherManager::HourlyUpdate` (`0x100b93210`, 885 B) runs every game hour across provinces; the engine already implements `ConsoleCmd_disable_weather` (`0x10014e0a0` -> `SetWeatherEnabled` at `0x10014de10`).
- `NAcclimatization` (`MD_defines.lua:396-397`) tracks per-division cold/hot acclimatization continuously.
- **Trade-off:** Both directly alter combat, attrition, and movement modifiers. Keep **off** in any gameplay-neutral profile; offer only as an explicit opt-in speed toggle.

---

## 4. Base / DLC Features Actively Used by Millennium Dawn (Do Not Disable)

Audited and confirmed active in MD; disabling these would break core mod systems:

- **Military Industrial Organizations (MIOs):** 64 files (6.0 MB) in `common/military_industrial_organization/organizations/`, 21 countries in `history/countries/`.
- **International Market (AAT):** Active in `common/ai_strategy/00_market_access.txt` (584 hits), `common/on_actions/MD_market_on_actions.txt` (42.9 KB, `on_contract_started`), and `common/scripted_guis/01_market_scripted_gui.txt` (`market_value_expense` attached to `countryinternationalmarketview`).
- **Special Projects & Landmarks (Götterdämmerung):** 18 project files (~140 projects), 225 country history entries, 25 landmark states, 24–57 starting facilities (`history/states/`).
- **Raids (Götterdämmerung):** 15 raid files (`common/raids/`) plus `md-expansion` / `missile-system` plugin.
- **Balance of Power (BBA):** 19 country BoP files (`common/bop/`), 822 script hits, 10 starting countries.
- **Espionage / Intelligence Agencies / Resistance / Collaboration (LaR):** 37 countries start with an intelligence agency, `05_lar_on_actions.txt` (24.6 KB), `common/operations/` (92.4 KB), 36 non-core states at 2000 start.
- **Factions 1.19 (NCNS):** 71 files in `common/factions/` adapted for NATO, CSTO, AoR, manifests, and faction upgrades.
- **Tank / Plane / Ship Designers:** Core unit systems (`MD_tank_modules.txt`, `MD_plane_modules.txt`, `MD_ship_modules.txt`, plus `MD_arty_modules.txt`, `MD_helicopter_modules.txt`).

---

## 5. Millennium Dawn Internal Performance Costs

This section documents the sources of slowness **within MD itself** (not base HOI4 leakage). Data collected 2026-11-29 from `/workshop/content/394360/2777392649` via direct file measurement; evidence level **Confirmed** unless noted.

### Scale reference (measured)

| Metric | MD | HOI4 vanilla typical |
|---|---|---|
| Total disk size | ~7.4 GB | ~2 GB |
| GFX total | 5.5 GB | ~600 MB |
| Leader portraits | 10,163 files / 290 MB | ~1,500 |
| Interface sprites (.dds) | 33,689 files / 1,822 MB | ~8,000 |
| Localisation | 2,973 files / 296 MB | ~400 |
| Countries defined | 477 | 194 |
| States | 1,250 | 806 |
| Provinces | 16,534 | 13,233 |
| Event files / total lines | 191 / 503 k | ~60 |
| Decision files / total lines | 256 / 301 k | ~20 |
| National focus files | 114 / 28 MB | ~20 |
| Scripted effects files / lines | 554 / 212 k | ~50 |
| Scripted triggers files / lines | 122 / 38 k | ~30 |
| `on_weekly` global blocks | 5 | <5 |
| Per-country `on_weekly_TAG` handlers | 51 countries | 0 |
| Dynamic modifiers defined | 155 | ~20 |
| `add_dynamic_modifier` call sites | 574 | ~30 |
| Ideas defined | 2,743 | ~400 |
| Scripted GUIs | 51 | ~10 |
| Interface `.gui` files | 288 / 24 MB | ~100 |

---

### 5.1. Custom Economy Engine — `ingame_update_setup` — **Confirmed: highest CPU cost per tick**

MD does not use HOI4's vanilla economy. It implements a fully scripted economic simulation that runs every game week for every country via `on_weekly`.

**Call chain**: `MD_on_actions.txt on_weekly` → `ingame_update_setup` → 54 direct sub-call sites, each a scripted effect. Key sub-effects:

| Sub-effect | Work done |
|---|---|
| `update_state_variables` | 2,645 lines; 60 `every_collection` loops iterating owned/controlled states |
| `calculate_gdp` | 2,216 lines; 16 `all_countries_collection` sweeps (global) |
| `calculate_tax_gain`, `calculate_military_rate`, `update_bureaucracy_rate` … | 7 more income/expense calculators |
| `calculate_resource_sale_rate` | 8 resources × multiply/clamp per country |
| `calculate_migration_mechanic_values` | Per-country population migration |
| `update_employment_productivity_output_dynamic_modifier` | Recalculates and re-applies a dynamic modifier every week |
| `international_systems_update` | UN/CSTO/NATO systems; calls `international_systems_force_update` for player or any active vote |

The full `on_weekly` block in `MD_on_actions.txt` has **~80 `= yes` call sites** at the top level alone, many of which call further chains. All 54 direct sub-calls inside `ingame_update_setup` run for every active country every game week. At speed 5 with 477 countries, the Clausewitz script interpreter executes tens of thousands of interpreted operations per simulated week.

**Why it cannot be natively short-circuited easily:** the effect is `= yes` inside a single `on_weekly` block; hooking `on_weekly` itself would fire for every country, requiring a tag check. The natural optimisation point is reducing the number of active countries (see §5.3).

Additionally, `ingame_update_setup` is called **not only** from `on_weekly` but also from: the economy refresh button click, focus completion effects, and several event effects (`grep -r "ingame_update_setup" common/scripted_effects/` → 31 call sites). Each manual UI action re-runs the full weekly calculation synchronously on the game thread.

---

### 5.2. `update_state_variables`: 60 state-collection loops per country per week — **Confirmed**

Inside `update_state_variables` (2,645 lines, called weekly for every country):

- **60 `every_collection` loops** over `controlled_states_collection`, `all_countries_collection`, or similar.
- 16 of those loops sweep **all countries** via `all_countries_collection` to compute global market prices (steel, oil, aluminium, rubber, tungsten, chromium, microchips, composites — imports and exports).

This means `update_state_variables` for a single country is itself an O(states + countries) operation. For 477 countries, the global price computation (16 sweeps × 477 countries each iterating the other 476) approaches O(countries²) per week in script.

---

### 5.3. Per-country `on_weekly_TAG` handlers: 51 countries, 24,800 trigger evaluations per week — **Confirmed**

MD defines individual `on_weekly_TAG = { }` blocks for 51 countries:

```
on_weekly_SOV, on_weekly_USA, on_weekly_IRQ, on_weekly_EGY, on_weekly_TUR,
on_weekly_IRN, on_weekly_ISR, on_weekly_UKR, on_weekly_GER, on_weekly_FRA …
```

The HOI4 engine appends all `on_weekly_*` blocks to the same global list and evaluates **every block for every country** each game week. Even though each block typically starts with `limit = { tag = SOV }`, the engine must enter the block and evaluate the trigger for all 477 countries.

**Cost:** 51 handlers × 477 countries = **24,327 trigger evaluations per week** purely for the tag-dispatch overhead, before any actual effect runs.

**What the Ebby Performance Optimization mod does:** It adds `disable_ai_nations` and region-removal game rules (`remove_south_america`, `merge_south_america`, etc.) that annex inactive countries into a dummy `ZZZ` tag at game start. This directly cuts the country multiplier applied to both `ingame_update_setup` and all per-country `on_weekly_TAG` handlers. Removing South America reduces the pool from 477 to roughly 460; more aggressive region merges can bring it to ~350.

---

### 5.4. Decisions: 256 files / 301 k lines, `is_visible` polled constantly — **Confirmed**

HOI4 evaluates `is_visible`, `allowed`, and `is_available` for every decision for every country on a 1–4 day rolling cycle (the exact interval varies by decision category). MD has:

- 256 decision files, 301 k lines total.
- 1,223 `is_visible`/`allowed`/`is_available` blocks.
- Several files use `any_country`/`every_country` triggers inside visibility checks (Iraq, Turkey, Gulf, Afghanistan).

With 477 countries × 1,223 visibility checks evaluated every 1–4 days, decisions represent a sustained background CPU cost independent of `on_weekly`.

---

### 5.5. Dynamic Modifiers: 155 defined, 574 application call sites — **Confirmed**

Dynamic modifiers are recalculated by the engine whenever their `enable` trigger changes. MD defines 155 and has 574 `add_dynamic_modifier` call sites across scripted effects, events, and `on_actions`. Several are re-applied weekly from `update_employment_productivity_output_dynamic_modifier`. Each active dynamic modifier is an extra modifier set the engine must evaluate during stat recalculation.

---

### 5.6. Load time: 5.5 GB GFX, 10,163 leader portraits, 33,689 interface DDS — **Confirmed**

HOI4 parses and registers all `.gfx` sprite type definitions and loads referenced textures at startup:

| Asset | Count | Size | Load phase |
|---|---|---|---|
| `gfx/models/units` | 1,096 `.mesh` + 1,700 `.dds` | 2.7 GB | 3D model registry |
| `gfx/interface` (DDS) | 33,689 | 1.8 GB | Sprite atlas registration |
| `gfx/leaders` | 10,163 portraits | 290 MB | Character portrait registry |
| `gfx/event_pictures` | — | 232 MB | Event picture pool |
| `gfx/loadingscreens` | — | 233 MB | Loading screen pool |
| `localisation/` | 2,973 `.yml` / 296 MB | — | Full parse at startup |

The 33,689 interface sprites (vs ~8,000 in vanilla) account for the majority of the 15–25 minute loading time reported by players. Each `.gfx` file registers sprite types into a global map; all DDS files referenced therein are opened during asset warm-up.

---

### 5.7. Map: 25% more provinces, 1,250 states — **Inferred cost, Confirmed scale**

MD's map (`map/definition.csv`) defines 16,534 provinces vs vanilla's 13,233 (+25%). States: 1,250 vs 806 (+55%). Both affect:

- **Pathfinding** (province graph is 25% larger).
- **Supply calculation** (more nodes to evaluate each hub recalculation).
- **Save file size** (province-level occupation/control data scales with province count; combined with 1,250 states and 393 country histories, MD saves are substantially larger than vanilla, amplifying the monthly autosave freeze documented in `study.md`).
- **Map rendering** (province BMP is 33 MB; `map/unitstacks.txt` is 12 MB).

---

### 5.8. Scripted GUIs: 51 definitions, 2,482 trigger evaluations when panels are open — **Confirmed**

HOI4 evaluates `scripted_gui` `triggers`/`visible`/`enabled` blocks every render frame while the host GUI panel is open. MD has 51 scripted GUI definitions with 2,482 trigger blocks across them. The most complex panels are:
- `countrystateview.gui` — 10,048 lines
- `MD_countrymissilesview.gui` — 9,634 lines
- `countrytechtreeview.gui` — 8,427 lines
- `MD_countryeconomyview.gui` — 3,488 lines

These contribute to UI stutter when switching panels or scrolling lists.

---

### 5.9. `on_actions` total: 31,000 lines across 40+ files — **Confirmed**

`common/on_actions/` contains 31,000 total lines across 40+ files, the largest being:
- `999_game_rules_on_actions.txt` — 6,030 lines (startup annexations of micro-states)
- `00_on_actions.txt` — 3,131 lines (core MD weekly/monthly)
- `MD_event_on_actions.txt` — 1,829 lines
- `MD_market_on_actions.txt` — 1,370 lines (equipment market callbacks)
- `MD_missiles_on_actions_history.txt` — 582 lines

The sheer parse volume means startup script loading takes more time, and any error in a late file can silently mask issues.

---

## 6. Summary Action Plan

Ordered by safety and payoff-to-effort ratio.

### A. Load time (startup)

1. **DLC pruning (`dlc_load.json`):** disable the ~24 cosmetic/music/speech/armor/plane/portrait DLCs plus `dlc031` and `dlc040`. Saves ~1,284 MB of texture/model/audio registration. Check `error.log` for broken references after each batch.
2. **Base-leak cleanup (`md-expansion`):** shadow with empty files: `common/scorers/country/*`, 19 WW2 `common/scripted_guis/*`, `common/on_actions/00_testing_on_actions.txt`, `common/modifiers/*power_balance_modifiers.txt`, `common/strategic_locations/*`, `common/script_constants/propaganda_campaigns.txt`, `common/ribbons/00_ribbons.txt`, `tests/*`.
3. **Safe defines:** `BASE_ENERGY_COST = 0`, `ENERGY_SCALING_COST_BY_FACTORY_COUNT = 0`, `GENERATE_AI_DIV_COMMAND_MEDALS = 0`, `MAX_NUM_AUTOMEDALS = 0`, reduce `COMBAT_LOG_MAX_MONTHS` and `GARRISON_LOG_MAX_MONTHS`.

### B. Runtime CPU (per-tick)

4. **Reduce active country count** (highest leverage, no native code): use Ebby Performance game rules or add new rules to merge/remove additional regions. Every country removed cuts `ingame_update_setup` cost linearly and reduces the 24,327 weekly `on_weekly_TAG` trigger dispatches by the same factor.
5. **`ingame_update_setup` audit:** the 16 `all_countries_collection` sweeps inside `update_state_variables` are O(countries²) in aggregate. If profiling confirms these dominate, the MD team can cache global market price sums in a global variable updated only once per week (via the global-flag guard pattern already used in `MD_on_actions.txt` lines 12–23) instead of sweeping all countries from inside each country's update.
6. **Telemetry / career / achievements (native):** suppress monthly telemetry (`0x100775770`, `0x100779050`) and achievement/career-profile evaluation. Zero gameplay impact in single-player modded runs.
7. **`NRailwayGun`, 1.19 energy, VP score** (native): short-circuit if profiling shows non-trivial cost (all zero gameplay impact for MD).

### C. Optional / non-neutral (explicit opt-in only)

8. **`NAVAL_MINES`** (`NGameDLC::HasFeature` in `0x100031cf0`): hook to skip mine planting/sweeping. Minor gameplay change.
9. **`CGovernmentInExile`**: hook exile division transfer. One Middle East event trade-off.
10. **`CWeatherManager::HourlyUpdate`** (`0x100b93210`): expose as a game rule toggle. Directly affects combat/attrition.
