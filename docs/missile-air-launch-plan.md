# Air-launched missile raids: plan (2026-11-27, owner decisions, nothing implemented beyond the test stub)

Status: PLAN. The Planes tab of the salvo panel (`mk_raidui.h`, `plane_bases`) is a test stub: it lists aircraft types from the game's eligible-unit list and uses the vanilla unit selection. Its Missiles list still comes from the launcher ships. Everything below replaces it.

## Why
The MD raids (`air_raids.txt`, `carrier_raids.txt`, workshop 2777392649) accept bombers or missile equipment and start from `air_base`, `carrier`, `rocket_site`, `submarine`. The salvo panel took them over and offered only missile launchers, so an aircraft could no longer be the origin. Owner decision: the panel replaces the lists of every missile raid; tab **Launchers** (ships, submarines, land launchers, as today) and tab **Planes** (aircraft).

## Rules (owner decisions)
1. **Bases first, then wings.** Enumerate air bases of the player: land air bases, aircraft carriers and helicopter carriers (the game's Air Wings by Base screen is the reference for what counts as a base), then the wings of each base. Only the player's own aircraft (allied aircraft are out).
2. **Reach.** From the base that holds the aircraft: `d` = distance base -> target; `R_m` = total range of the missile (a missile does not come back); `r_a` = the aircraft range stat (slot 43) AS IS: it is already the mission radius (how far it can go and come back; owner 2026-11-27: B-2A shows 4488 km, its total range is about 10000 km), do NOT divide by 2. The missile comes first: launch point at `p = max(0, d - R_m)` from the base; the aircraft is eligible when `p <= r_a`. A base outside the missile range is still eligible when the aircraft can fly the difference.
3. **Hardpoints by module type.** Aircraft modules from the designer decide what an aircraft carries: a medium hardpoint carries missile A, a heavy one missile B, a bomb bay missile X (mapping to be read from the data and confirmed by the owner). Capacity per aircraft = modules of that type; per wing = aircraft x capacity. Only aircraft with the hardpoint that fits the missile type the raid asks for can do the raid (a cruise missile raid: only aircraft with the cruise missile hardpoint and enough reach).
4. **Missiles come from the country stockpile**, consumption, reservation, refund, SAM duel and damage as for the ships (`mk_raids.h`, `mk_strike.h`).
5. **The AI must use it too**, not only the player (see below).

## TODO (left out on purpose)
- **Penetration of enemy airspace:** the aircraft flies `p` toward the target before launching; interception on that leg (fighters, SAM over the route) is NOT modelled in the first version. Use `p` for it later.

## Phases
- **Phase 0, research (read-only, one batched injector run):**
  1. Where the land air bases are stored. The country container (`cont+0x28`) holds 179 bases but only 8 pools; 79 of 89 eligible wings are not in it. A wing does not store its base (`wing+0x78` is not a base key, `wing+0x88` is the mission block, region at `+0x88+0x30`). Read the functions behind Air Wings by Base (`ui_sel_build`, `ui_list_add`, `ui_pools`, `FUN_101bffa80`) and reuse their source. Then `mag::base_wings(base)` per base, `FUN_10153dbe0` + `FUN_10153ec40` for the distance, province/state for the location.
  2. Aircraft range stat of a variant (stat slots at `variant+0x108 + 8*i`, missiles use slot 43) and confirm it is a round trip. Check what `FUN_101551dd0(unit, country, type)` returns for a wing with and without missiles.
  3. Modules: how the game stores the modules of an aircraft variant in memory; the module names in `MD_plane_modules.txt` (`lam1..6` light air missile, `slam2..6`, `weap_missile_bay_1`, `air_module_anti_ship_drone_missile_*`); the module -> missile mapping.
- **Phase 1, model** (`mk_airstrike.h`, no UI code, used by the panel and the AI): for a raid type and target return bases with eligible wings, `d`, `p`, capacity per missile type, location.
- **Phase 2, panel:** Launchers list in the Planes tab = bases (location, distance, `p` used of `r_a`); Missiles list = missiles the eligible aircraft can carry, limited by stockpile and hardpoints; Confirm picks a wing of a switched-on base as the raid unit and its base as the origin through the game's own path (`mgr+0x80`, step 2, `FUN_1014e7aa0` with `FUN_10153dbe0(src, base)`), reservation as for ships.
- **Phase 3, AI:** see below.

## AI
The panel is not used by the AI. The AI uses the game's own raid decision with our pooled requirement (`raid_amt`, `raid_create`, world snapshots `g_world` in `mk_raids.h`, skill `hoi4nf-missile-ai`). So the model of Phase 1 must not depend on the UI: the same function decides eligibility for a wing of any country (reach, hardpoint, stock). The AI also needs aircraft with the right modules and missiles in the stockpile (production strategies and starting stock exist for ships; wings are created for AI ships). Open: how the AI gets missile-carrying aircraft (design templates, production), to be decided after Phase 0.

## Where the code goes
In `plugins/missile-system` as a new source and dylib (`mk_airstrike.h` + `phase20_air.cc`). The raid hooks (`raid_amt`, `raid_create`, `raid_launch`, `raid_end`) belong to that plugin and a function has only one replacement across plugins, so a separate plugin would first need those hooks moved to `plugins/shared`.

## Evidence
Confirmed (read in this session): eligible units are at `mgr+0xc8` (16 bytes each, wing key at +8; 89 wings for `state_power_strike_air`); wing base is not stored in the wing; MD aircraft missiles are designer modules. Everything else above is a plan.

## Phase 0 results (2026-11-27, read in the running game with read-only injector snippets in `plugins/missile-system/dev/inject/`)
- **Confirmed. Wing -> base.** The country's flat pool list (`container+0x58`, count `+0x64`; here 193 pools, 377 wings) holds every `CAirWingPool` (vtable `0x1034ac6c0`, stride 0x50 in the arrays seen). A pool holds its base as a reference `_AirBase` at `pool+0x14` (`{u32 type, u32 id}`; `CAirWingPool::vfn5` at `0x100058b00` asserts on it): `FUN_10280ef30(pool+0x14)` returns the `CAirBase` (checked: 193 of 193 resolve). The base kind is at `base+0x7c` (0 air base / carrier, 1 launcher ship; Air Wings by Base builds rows by this kind), `base+0x68` is the state/province pointer of a land base (0 for ships). Wings of the pool: `pool+0x28` array, count `+0x34`. In the test save the 193 pools sit in 78 bases; the 89 wings eligible for `state_power_strike_air` sit in 25 of them. The country base list (`container+0x28`) is NOT a list of all bases (179 entries, only 8 with pools): do not use it for aircraft. Not in the wing: `wing+0x78` is not a base key, `wing+0x88` is the mission block.
- **Confirmed. Aircraft range.** Stat slot 43 (`variant+0x108+8*43`, x1e5) is the range in km, the same slot as the missile range: F-15E 1509.65, F/A-18C 1434.44, B-52H 2514, B-1B 3018, B-2A 4488.8 (slot 59 = speed, 62 = reliability, 74 = cost). Whether the game treats it as a round trip is not read yet (the owner states it is).
- **Confirmed. Modules of a variant in memory.** `FUN_1011fb350(variant, slotToken, module)` (the "attach module" function, assert "Cannot attach a module to a module slot that is not part of the variant's equipment type") shows the layout: the variant keeps a sorted table at `variant+0xa8` (count `+0xb4`), entries of 16 bytes `{int slot token, pad, CEquipmentModule*}`; the slots of its type are at `type+0x60` (0x40 bytes each, token at `+8`, count `type+0x6c`, `type = *(variant+0x3e0)`). Tokens resolve to names with `FUN_102c02710(id)` (std::string); the module object keeps its name token at `+8`. Read in the game (`planemods2.cc`): B-52H = 10 slots, 8 modules: `fixed_main_weapon_slot` and `fixed_auxiliary_weapon_slot_1` = `weap_ag_strat_2`, `fixed_auxiliary_weapon_slot_2` = `weap_ag_cas_hardpoint_2`, engine/wingform/avionics/special slots; F-15E = 11 slots, 10 modules: main and aux 1 = `weap_mp_med_hardpoint_2`, aux 2 = `weap_a2a_hardpoint_2`, `fixed_gun_slot` = `weap_multi_gun_2`. So the hardpoint type of an aircraft is readable by module NAME and slot, for any variant (also designed by the player).
- **Weapon module families of MD** (`MD_plane_modules.txt`, `00_plane_modules.txt`, 6 levels each unless noted): `weap_mp_light/med/heavy_hardpoint` (multipurpose; `lam1..6` light air missile), `weap_int_mp_light/med_hardpoint` and `weap_int_ag_cas_hardpoint`, `weap_int_a2a_hardpoint`, `weap_int_ag_strat` (internal bays, stealth), `weap_as_hardpoint` (heavy naval hardpoint), `weap_ag_strat` (strategic bomb bay), `weap_ag_cas_hardpoint`, `weap_a2a_hardpoint`, `weap_multi_gun`, `weap_multi_at`, `weap_ag_gunship`, `weap_ag_rapid_dragon` (pallet launch from transports), `weap_missile_bay` (drone swarm support), `air_module_anti_ship_drone_missile` (5 levels), droneswarm and railgun modules. The module -> missile table (which family carries which of guided / hypersonic / ballistic, how many per module level) is an OWNER DECISION still to be written down.
- **Phase 0 status:** all three items resolved except the module -> missile table and whether the stat 43 range is a round trip in the game rules.
- **Tools:** `poolbase.cc`, `poolstate.cc`, `poolref.cc` (pools and bases), `planestats.cc` (stat slots), `planemods.cc` (variant memory), `eligunits.cc`, `planestab.cc`; they need the raid setup window open for the eligible list.

## Balance (owner, 2026-11-27): missiles per module, by missile family, fuselage and module level
Levels: Nv1..Nv6 of an external hardpoint = 1965, 1990, 2020, 2040, 2060, 2080 (see the year table in the chat; tech `start_year`); internal modules start at Nv2 (2000, 2025, 2045, 2065, 2085). `-` = carries none, `n/e` = the level does not exist. Numbers are missiles PER MODULE (per slot).

**Cruise (GLCM)** (real: JASSM, Storm Shadow, AGM-86, Kh-55, Kh-101, 1 to 2.4 t)

| Module | Nv1 | Nv2 | Nv3 | Nv4 | Nv5 | Nv6 |
|---|---|---|---|---|---|---|
| Small / medium: Light Hardpoint | - | - | - | - | - | - |
| Small / medium: Medium Hardpoint | - | - | - | 1 | 1 | 1 |
| Small / medium: Heavy and Naval Hardpoint | - | 1 | 1 | 1 | 2 | 2 |
| Small / medium: Internal Medium Hardpoint | n/e | - | - | 1 | 1 | 1 |
| Large: Heavy and Naval Hardpoint | 2 | 3 | 3 | 4 | 4 | 5 |
| Large: Bomb Bay | 2 | 4 | 5 | 5 | 6 | 6 |
| Large: Internal Bomb Bay (Nv2 only) | n/e | 3 | n/e | n/e | n/e | n/e |
| Palletized ALCMs (transport, 2025) | 12 per module | | | | | |

Checks against real aircraft (owner): B-52H 5 Bomb Bay Nv2 = 20 (real 20 ALCM); B-1B 5 Bomb Bay Nv3 = 25 (real 24 JASSM); B-2 5 Internal Bomb Bay = 15 (real 16); F-16 / Gripen 2 Heavy Nv2 = 2.

**Hypersonic (HSCM)** (real: AGM-183 ARRW, Zircon, BrahMos-II; the missile exists from 2025, so only hardpoints Nv3 and up)

| Module | Nv1-Nv2 | Nv3 | Nv4 | Nv5 | Nv6 |
|---|---|---|---|---|---|
| Small | - | - | - | - | - |
| Medium: Heavy and Naval Hardpoint | - | 1 | 1 | 1 | 1 |
| Large: Heavy and Naval Hardpoint | - | 1 | 2 | 2 | 2 |
| Large: Bomb Bay | - | 1 | 2 | 2 | 3 |

**Ballistic (IRBM)** (real: Kh-47 Kinzhal about 4.3 t, GAM-87 Skybolt about 5 t; too heavy for a small fuselage)

| Module | Nv1 | Nv2 | Nv3 | Nv4 | Nv5 | Nv6 |
|---|---|---|---|---|---|---|
| Small | - | - | - | - | - | - |
| Medium: Heavy and Naval Hardpoint | - | - | 1 | 1 | 1 | 1 |
| Large: Heavy and Naval Hardpoint | 1 | 1 | 1 | 1 | 1 | 1 |
| Large: Bomb Bay | 1 | 1 | 1 | 1 | 2 | 2 |

**Cap per aircraft** (stops the player filling every slot, e.g. 4 hypersonic on a medium fuselage)

| Fuselage | Cruise | Hypersonic | Ballistic |
|---|---|---|---|
| Small | 2 | 0 | 0 |
| Medium | 4 | 1 | 1 |
| Large | 24 | 8 | 4 |

Not in the owner's tables: Light Hardpoint (nothing), Internal Light Hardpoint (nothing), A2A, CAS, guns, Anti-Ship Drone Missile, Ordnance Bays (nothing).

## Open points found while recording the balance (to ask the owner)
- **Slot count of real aircraft.** The balance checks assume 5 weapon slots on a large aircraft (main + 4 auxiliary, the archetype). The B-52H read in the game has only 3 weapon slots (main, auxiliary 1, auxiliary 2): 3 x 4 = 12, not 20. Phase 1 reads the slots of the real type; the check "B-52H = 20" does not hold unless the type gets more slots or the module numbers change.
- **Palletized ALCMs** is only accepted by transport types (to be read), the five playable archetypes do not list its category.
- Still open from before: is the aircraft range stat (slot 43) a round trip in the game rules.

## Balance v2 (owner, 2026-11-27) - replaces the "Balance" section above
Rules: the module level does NOT block a missile type; the missile's own technology does (a 1990 hardpoint can carry a 2025 hypersonic, like the real B-52H with ARRW). Light Hardpoint and Internal Light Hardpoint never carry a raid missile. Numbers are missiles per slot. `-` none, `n/e` level does not exist. The per-aircraft caps of v1 stay (small 2/0/0, medium 4/1/1, large 24/8/4 for cruise/hypersonic/ballistic) unless the owner says otherwise.

| Cruise per slot | Nv1 | Nv2 | Nv3 | Nv4 | Nv5 | Nv6 |
|---|---|---|---|---|---|---|
| Medium Hardpoint | - | 1 | 1 | 2 | 2 | 2 |
| Heavy / Naval Hardpoint | - | 2 | 2 | 3 | 3 | 4 |
| Internal Medium Hardpoint | n/e | 1 | 1 | 2 | 2 | 2 |
| Bomb Bay | 6 | 10 | 12 | 12 | 14 | 14 |
| Internal Bomb Bay (Nv2 only) | n/e | 8 | n/e | n/e | n/e | n/e |
| Palletized ALCMs (1 level) | 12 | | | | | |

| Hypersonic per slot | Nv1 | Nv2 | Nv3 | Nv4 | Nv5 | Nv6 |
|---|---|---|---|---|---|---|
| Medium Hardpoint | - | - | - | 1 | 1 | 1 |
| Heavy / Naval Hardpoint | - | 1 | 1 | 1 | 2 | 2 |
| Internal Medium Hardpoint | n/e | - | - | 1 | 1 | 1 |
| Bomb Bay | 1 | 2 | 3 | 3 | 4 | 4 |
| Internal Bomb Bay (Nv2 only) | n/e | 1 | n/e | n/e | n/e | n/e |

| Ballistic per slot | Nv1 | Nv2 | Nv3 | Nv4 | Nv5 | Nv6 |
|---|---|---|---|---|---|---|
| Heavy / Naval Hardpoint | - | 1 | 1 | 1 | 1 | 2 |
| Bomb Bay | 2 | 2 | 2 | 2 | 3 | 3 |

All other modules: ballistic `-`.

Totals checked against the aircraft of the game (variants read in the running game, slot modules by name): B-52H 2x Bomb Bay Nv2 = 20 cruise, 4 hypersonic, 4 ballistic (real: 20 ALCM, 4 ARRW, 4 Skybolt planned); B-1B 2x Internal Bomb Bay = 16 cruise, 2 hypersonic (real 24 JASSM); B-2A 3x Internal Bomb Bay = 24 cruise, 3 hypersonic (real 16); F-15E 2x Medium Nv2 = 2 cruise; F-16C Blk 40/42, F/A-18C, F/A-18E 1x Medium Nv2 = 1 cruise; Medium Nv1 / Heavy Nv1 / A2A / CAS / Light = none. Observations: B-1B and B-2A are swapped against real life (2 bays vs 3 in the game; fix by bay count or by per-bay numbers); the B-52H ballistic (4/4) and the B-2A cruise (24/24) sit exactly on the cap.

## Owner answers (2026-11-27)
- B-1B / B-2A swapped against real life: owner agrees it is a point to adjust (bay count or per-bay numbers, to be decided; the model reads the numbers from a table so either works).
- Slots of the real types: resolved by balance v2 (B-52H 2 bays = 20).
- Aircraft range stat (slot 43): the mission radius (goes and comes back). No division by 2. Reach = missile range R_m first; the aircraft flies `p = max(0, d - R_m)` outward; eligible when `p <= s43`.
- Palletized ALCMs: only air transport types (to be read).
- The player chooses the missile family of each slot at raid time, within the tables and the per-aircraft cap.
- Phase 1 (model `mk_airstrike.h`) starts now.

## Balance v3 (owner, 2026-11-27): changes over v2
The numbers of balance v2/v3 are kept in `plugins/missile-system/data/balance.json` (section `air_launch`; rule and loader: `docs/balance-data.md`); the tables in this document are the record of the owner's decision with its date.
1. **Naval Hardpoint = the limits of the MEDIUM hardpoint** (not the Heavy), on land fuselages: cruise Nv1..6 = 0,1,1,2,2,2; hypersonic 0,0,0,1,1,1; ballistic none. (The P-3 and S-3B patrol aircraft were reaching 3 hypersonic / 3 ballistic per aircraft through the Naval hardpoint.)
2. **Embarked aircraft** (fuselage archetype starting with `cv_`: small and medium carrier fuselages; the aircraft keeps the carrier numbers also when it sits on a land base) have their own numbers. All other hardpoints carry nothing.

| Embarked, cruise per slot | Nv1 | Nv2 | Nv3 | Nv4 | Nv5 | Nv6 |
|---|---|---|---|---|---|---|
| Medium Hardpoint | - | 1 | 1 | 1 | 2 | 2 |
| Heavy / Naval Hardpoint | - | 1 | 2 | 2 | 2 | 3 |
| Internal Medium Hardpoint | n/e | 1 | 1 | 1 | 2 | 2 |

| Embarked, hypersonic per slot | Nv1 | Nv2 | Nv3 | Nv4 | Nv5 | Nv6 |
|---|---|---|---|---|---|---|
| Medium Hardpoint | - | - | - | - | 1 | 1 |
| Heavy / Naval Hardpoint | - | - | 1 | 1 | 1 | 2 |
| Internal Medium Hardpoint | n/e | - | - | - | 1 | 1 |

Embarked ballistic: none for every module and level.
Confirmed by the owner: rule 1 holds on embarked aircraft too. The "Heavy / Naval" row above is the HEAVY hardpoint; the Naval hardpoint follows the Medium row (embarked cruise 0,1,1,1,2,2; hypersonic 0,0,0,0,1,1; no ballistic).

Read in the game after the change (`dev/inject/planecap.cc`): P-3 Orion (land patrol, large) 3 cruise per aircraft; S-3B Viking (embarked patrol, medium) 2 cruise; F/A-18C and E (embarked) 1; F-15E 2; F-16C 1; B-52H 20/4/4, B-1B 16/2/-, B-2A 24/3/- unchanged.
The balance tables live in `plugins/missile-system/src/mk_airstrike.h` (`MODS`, `CV_MODS`, `AC_CAP`).

## Phase 2 status (2026-11-27)
- **Implemented:** `mk_airstrike.h` (model, `wing_unit_ref`, `calibrate_k_from_planes`); Planes tab of `mk_raidui.h` rebuilt on the model (bases with location and distance, missiles from the country stockpile that match the requirement and are in reach, per-family limit by the switched-on bases, tooltips); Confirm picks a wing of a switched-on base that reaches the target with every selected missile (prefers wings in the game's unit list, then the largest), builds its unit reference and calls the origin function; `mk_raids.h`: `Pending.air`, `g_air_pool` (requirement of the nominal wing), `g_air_extra` (extra range), `stock_take` / `stock_add` (reservation from and refund to the stockpile, `Take.ship == 0`), hook `raid_range` on `FUN_101551dd0` (adds the range of the shortest selected missile to the nominal wing), `guard_tick` keeps takes with ship 0.
- **Confirmed in the game (state_power_strike_air, save of 2026-11-27):** Planes tab: 47 air bases, 2 missile types, k 6325.56; Auto + Confirm: nominal wing = 24 F-15E of North Carolina (land) with extra range 3300 km (BGM-109C); the game accepted unit and origin (the manager resets to step 0 after the origin call by design, `FUN_1014e7aa0` ends with `FUN_1014e6e90(mgr, 1)`; the instance window stays); Create: log `P71 raid ... created from the panel with aircraft: 10 missile(s) taken from the stockpile`; BGM-109C stockpile 3572 -> 3562.
- **Not yet verified:** launch (range check with the extra range, success roll, damage flags), end of the raid (missiles stay used up), refund on cancel before launch, the AI.
- Probe: `dev/inject/airraid.cc` (args show / auto / confirm / stock via `/private/tmp/nf_planes_arg`).

## Wing choice and raid origins (owner, 2026-11-27)
- **Choose the wing that launches** (flow missile -> wing -> base) or a toggle that picks it automatically ("works as today"): buttons `mk_rp_wing_auto` (shown while automatic, click -> manual) and `mk_rp_wing_man` (shown while manual, click -> automatic) at (128, 446) of `raid_setup_view`. Automatic: the second list holds BASES (switch on/off), the family capacity is the sum of the switched-on bases and Confirm picks the wing (prefers wings in the game's unit list, then the largest). Manual: the list holds WINGS (name "N x aircraft", location = its base, distance of the base), a click chooses one wing (click again to clear), the family capacity is that wing's (the best wing while none is chosen, so the quantity can be picked first), and the list only keeps the wings that reach the target with every selected missile and can carry the selected quantity of each family. Confirm in manual mode refuses without a chosen wing. Reset to automatic when the raid type changes. Code: `mk_raidui.h` (`g_auto_wing`, `g_wing_sel`, `plane_model`, `air_row_*`).
- **Origin of the raid:** the Planes tab honours `starting_point` of the raid type (`type+0x950`: 0 air_base = land air bases, 3 carrier = carriers); a raid that starts from neither shows "No aircraft can launch this raid".
- **Other missile raids on our system:** all MD raids with a missile requirement already open the salvo panel (they list `submarine`). Three of them did not accept air bases or carriers as origin: `divisions_cruise_missile_strike`, `cruise_missile_port_strike`, `naval_headquarters_strike` (`state_nuclear_strike` and `strategic_nuclear_strike` are nuclear and stay out: nuclear missiles are not in the aircraft model). Owner chose to widen their origin: `md-expansion/common/raids/{cruise_missile_strike,naval_raids}.txt` are copies of the MD files whose only change is `starting_point` `types = { rocket_site submarine carrier air_base }` for those three raids (`md-expansion/common/raids/` is the committed copy). Watch the MD files after every base mod update (they replace the base files of the same path).
- Not done: nuclear raids and the base-game rocket-site raids (`nuclear_missile_strike`, `thermonuclear_missile_strike`).
- Status: compiled and installed, NOT yet run in the game (the game still runs the previous build).

## Phase 3: the AI (2026-11-27, compiled, first reading done; no AI raid from an aircraft seen yet)
The AI does not use the panel. It uses the game's own raid decision (`ai_will_do` of the raid types, the unit chosen from the eligible list) and our hooks decide what a unit can do. Aircraft of another country now work like the ship launchers of `world_step`:
- **Snapshot** (`mk_raids.h`, `air_world_scan`, called per country by `world_step`, 25 tags per idle tick, 6 ms budget): for each country but the player, the aircraft wings that can carry attack missiles (`air::bases_of_tag(tag, 0, 0, rows, nullptr, false)`, capacity per family from `balance.json`), the country's missile stock (`air::stock_missiles_of`), and per wing `extra_km` = the longest range among the missiles in stock that the wing can carry. Maps `g_airw`, `g_airstock`, `g_airw_of`; log `P72`. Dev dump: injector `dev/inject/aiairdump.cc` (export `mk_ai_air_dump`, lines `P72D`).
- **Requirement** (`raid_amt`): an AI aircraft wing is tested against a pool made of the missiles of its country that the wing can carry (`min(stock, capacity of the family)`); when that fails the wing keeps the game's own answer (bombers still meet a bomber requirement).
- **Range** (`raid_range`): for a raid type whose requirement accepts missiles, the range of an AI aircraft wing is raised by its `extra_km`, so the game's own range filter lets the AI pick it (the missile flies on after the aircraft turns back).
- **Creation** (`raid_create` -> `air_ai_reserve`): when the aircraft do not meet the requirement themselves, the missiles are taken from the stockpile of the country (the ones the wing can carry that reach the target: missile first, then the aircraft radius; largest stock first, up to the minimum of the requirement), kept as a reservation (`Take.ship == 0`, `Take.tag` = the country), exact extra range for the raid, success inputs set. If the missiles cannot be made up, they go back and the raid is canceled (`P72`). Launch, SAM duel, use-up and refund on cancel are the existing paths (`refund` returns `Take.ship == 0` to the stockpile of `Take.tag`).
- **Reading of the first save** (15:13): after the first minute of scanning, 8 countries had aircraft wings that can carry attack missiles (84 wings; for example country 48 with 31 wings, capacity 3338 cruise, 1542 missiles in stock).
- **Confirmed in the game (forced wars UKR vs ROM and NKO vs PHI, 2026-11-27, `dev/mod/zz_mk_dbg_war_air.txt`; the four countries have aircraft that can carry missiles and no launcher ships, found with `dev/inject/aicandidates.cc`):** UKR (country 54) created a raid from a 12-aircraft wing with `P72 ... 20 missile(s) taken from its stockpile, extra range 2700 km` (stock 185 -> 165), the raid launched (`P58 engage`: 20 missiles vs 0 SAM and 24 interceptors, 20 got through) and ended; NKO (country 102) did the same with 20 ballistic missiles (extra range 4500 km, stock 119 -> 48 with several raids). No crash, no error in `error.log`. Tag names come from the order of the country tag files (1-based index: USA 133, SOV 48, UKR 54, CHI 88, NKO 102).
- **Found:** the AI raids from aircraft that appeared in the first forced war (F/A-18CF, Harrier, Hawk, F-16C, Canberra) meet the bomber requirement of the MD raids by themselves: nothing is reserved for them (correct). A country that spent its missile stock (its ship wings are filled from the stockpile) is refused as expected. The test script's stock grants (`add_equipment_to_stockpile` for ROM, PHI, UKR, NKO) did not show in the stockpile (cause not found).
- **Not tested:** the cost of the snapshot over all 400 tags in a long run, and the AI choosing aircraft over ships when both can launch.

## Nuclear raids and the log text (owner, 2026-11-27)
- Nuclear: the model has a fourth family `nuclear` (`nuclear_missile_equipment`, `nuclear_ballistic_missile_equipment`), with module tables and caps in `balance.json`, all 0. Nothing changes until the owner decides which aircraft carry what; then the panel and the AI use it like the other families. The nuclear raids of MD (`state_nuclear_strike`, `strategic_nuclear_strike`) already open the salvo panel through their submarine origin; their `starting_point` was NOT widened (an empty Planes tab would help nobody).
- Refund log: `P51 raid canceled before launch: N of M reserved missiles returned (X to the country stockpile, Y to the ships)`.

## Why aircraft raids are rarely used by the AI (2026-11-27, from the MD data and the forced wars)
1. **Rhythm of the AI:** MD sets `RAIDS_CREATE_FREQUENCY_DAYS = 30` (the base game uses 7; MD raised it to save performance), `RAIDS_COMMAND_POWER_CAP_TO_CREATE = 60`, `RAIDS_AVOID_SAME_TARGET_DURATION_DAYS = 270` with a score factor of 0.2 on a repeated target, `RAIDS_MIN_SUCCESS_FOR_LAUNCH = 0.12`, `RAIDS_CANCEL_AFTER_DAYS_LAUNCHABLE = 90` (`common/defines/MD_defines.lua`). The AI plans raids once a month and a country can only start as many raids as its command power allows.
2. **The MD air raids are slow by design:** every raid of `air_raids.txt` has `days_to_prepare = 30` and `days_re_enable` of 180 to 365 days: the same raid cannot be created again against the SAME TARGET for that long (correction 2026-11-27: it is a per-target cooldown, not one raid per type per country). See `docs/raid-balance.md`, where these numbers were rebalanced. Our `mk_ship_strike_*` raids prepare in 1 day and re-enable at once, which is why missile raids are launched far more often than aircraft raids in the tests.
3. **`ai_will_do` of the MD air raids starts at `base = 0`** and only adds 5 to 15 for a negative opinion of the target; many modifiers set the factor to 0 (the target must be a potential or current enemy or a promised retaliation, no raids at hostile non-targets during a war, strength ratios).
4. **Few countries can use missiles from aircraft at all:** in the first save only 8 countries had aircraft that can carry attack missiles and a missile stock, and of those only 2 had no launcher ships (so the AI had to use aircraft); the AI also spends the stock to fill the wings of its ships.
5. **Unit choice:** the AI scores units by success chance x 500 minus 0.1 per km (`RAIDS_UNIT_SCORE_*`): a ship wing with a missile pool and an aircraft wing compete on those numbers.
To use aircraft raids more often the levers are the defines above (a mod change), the preparation and re-enable days of the raid scripts, and the `ai_will_do` blocks; the native code does not limit them.
