# Raids from missile ships (salvo planner)

Current reference of the raid part of the `missile-system` plugin. Written 2026-11-18 after the work was finished and tested in the real game.
Evidence levels: **Confirmed** = seen working in the running game (log lines or screenshots), **Inferred** = read from the code only, **Not tested** = implemented but never exercised.
Related: `missile-ship-logistics.md` (no resupply at sea, trips to port), `engine-facts.md` (offsets and functions), `troubleshooting.md` (errors and fixes), `lessons-learned.md` (process), the three `raid-engine-notes-*.md` files (static reading notes of the executable by subagents).

## 1. Problem
The game treats a raid unit as ONE air wing, and `unit_requirements.equipment` is tested against the equipment of that wing (Confirmed). A launcher-ship wing holds at most `NAir::MISSILE_LAUNCHER_CAPACITY` (4) missiles, so a requirement of 10 or 50 can never be met however many missiles the fleet carries. The base mod also clamps the damage of its missile raids to 1. The owner asked for: raids that count the missiles of several ships, a screen to choose missile types, quantities and origin ships, missiles that are really spent from the ships, a damage that grows with the salvo, and wide target choice.

## 2. What the user sees (Confirmed unless noted)
1. F9 (Military Raids), click a target: the setup window "Plan Raid" shows the **salvo panel** instead of the unit and origin lists, for every raid whose `starting_point` includes `submarine` (every ship launcher base).
   - Header `Salvo: <selected> / <required>`; up to 5 missile rows (name, stock) with `-`, `+`, `+10`, `Max`. Hovering one of the row buttons shows a tooltip with type (guided / hypersonic / ballistic), generation (number in the archetype key `<family>_equipment_<N>`), range, speed, agility, reliability, naval strike, targetting, air bombing, ground attack, cost, stock and selection (Inferred: written 2026-11-18, the tooltip text was not seen in a screenshot).
   - ALL ships of the region that holds most missiles, 4 rows at a time; `^`/`v` scroll the list (the label shows `Ships 1-4 of N`); click = switch on/off; hover = ship tooltip with its missiles. `Auto` fills the requirement; `Confirm` continues to the game's own instance window.
   - With no missiles in reach the panel stays and says `No missiles available` (before, the old wing list came back).
2. Creating the raid takes the selected missiles out of the switched-on ships (reservation). Canceling before launch returns them (Not tested). Launch consumes nothing more.
3. The success chance includes the salvo: the "unit air defence" term (about -19% for a missile wing) becomes neutral at the required amount and rises to half of its bonus at twice the amount. Seen: 58% with 50 missiles, 65% with 100 (capped by the critical-failure rule).
4. Lost ships: missiles reserved from a ship that is destroyed before launch are lost, the salvo ratio drops (success chance down); no ship left = the raid is canceled (Not tested).
5. Submod raids (17 types `mk_ship_strike_<building>`, 1 day preparation, no waiting between raids, damage grows with the salvo). Loaded without script errors; none was launched yet (Not tested).

## 3. Mechanism (source: `plugins/missile-system/src/mk_magazine.h`, `mk_raids.h`, `mk_raidui.h`, compiled into the `phase12` dylib)
| Hook (`hooks.tsv` name) | Address | What it does |
|---|---|---|
| `raid_amt` | `FUN_10152bec0(req, composition)` | the only place the amount threshold is tested. For a wing of one of the player's launcher ships the composition is replaced by a fake one built from the pool of all launcher ships in the same strategic region. A raid that has a reservation passes with exactly the minimum. |
| `cache_update` | `FUN_101500340(cache, flag)` | the status cache keeps valid units per raid type and re-evaluates a few types per tick; when the inventory changes `cache+0x132 = 1` forces a full re-evaluation (otherwise a raid stays "No unit fulfills" until the cache cycles). |
| `ui_raid_refresh` | `FUN_1014e5ff0(mgr)` | after the game rebuilt the setup lists, shows or hides the panel (`rui::after_refresh`). |
| `raid_create` | `FUN_10151d780(data, type, target*, source*, unit*, risk)` | when the raid is the one planned in the panel: takes the selected missiles from the switched-on ships and records the reservation (by raid pointer). |
| `raid_launch` | `FUN_101538f60(raid)` | single launch point: publishes the global flag `mk_salvo_missiles` (value = missiles left in the reservation, 20 days) for the damage script; nothing is debited again for a reserved raid. Raids without a reservation use the older debit from the pool. |
| `raid_end` | `FUN_101537ca0(raid, outcome)` | outcome 5 before launch (state < 4) returns the reservation; always forgets it. |
| `raid_slot11` | `FUN_101533200` (success modifier source value) | computes the "unit air defence" term from the salvo ratio. |
| `raid_valid` | `FUN_1015399f0(raid)` | per-tick validity (false = `raid_canceled_no_unit`); logs which sub-check failed. Diagnostic. |
| `wing_cap` | `FUN_10004dc20(wing)` | see `missile-ship-logistics.md`. |

Key facts (Confirmed):
- A **unit ref** is 16 bytes: `+0` division handle, `+8` air wing handle (two uint32 each). The key resolves with `FUN_10280ef30(key)` to the object header +0x10: **wing = lookup(key) - 0x10**.
- The composition of a wing is `wing + 0x1c8` (the agents inferred `0x1b8`, the runtime showed `0x1c8`). Layout read by `FUN_10152bec0`: list 1 at `+8`, count `+0x14`, entries `{archetype group*, ?, amount}`; list 2 at `+0x20`, count `+0x2c`, entries `{variant*, amount x1e5}`; the requirement matches a variant when `CAnonymousEquipmentGroup::vfn10(req+8, *(*(variant+0x3e0)+0x4f8))` is true; the sum / 1e5 is compared with `req+0xe0` (flag `+0xe4`).
- Requirement entries: raid type `+0x8f8` (array of 0x58-byte groups, count `+0x904`); group `+0` = array of equipment requirements (0xf0 bytes each, count at group `+0xc`).
- Starting point enum (type `+0x950`, count `+0x95c`): 0 air_base, 1 rocket_site, 2 naval_base, 3 carrier, 4 submarine. A ship's launcher base (kind 1, `base+0x68 == 0`) is source type 4 whatever the hull, so destroyers qualify.
- Raid instance (`CRaidInstance`, 0x1c8 bytes): `+0x38` state (1 assembling, 2 preparing, 3 prepared, 4 in progress, 5 ended), `+0x90` type, `+0x98` target (0x28 bytes), `+0xc0` unit, `+0xd0` source. The requirement is re-tested on EVERY raid tick; a failure cancels the raid.
- Wing assigned to a raid: `wing+0x9c4` = raid key. The raid does not consume missiles itself (MD missile raids have no consumption).
- Creating the raid from the panel: do NOT call `FUN_1014e7740` (it auto-selects the first origin and resets the manager, clearing unit and target; a second origin call then builds the raid with a null unit and the game crashes). Store the unit in `mgr+0x80`, set `mgr+0x48 = 2` and call `FUN_1014e7aa0(mgr, source)` once; the source record is built by `FUN_10153dbe0(out, base)`.
- Manager `CRaidGuiManager` (`mgr`): `+0x48` step, `+0x50` type, `+0x58` target, `+0x80` unit, `+0xc8` eligible units (count `+0xd4`), `+0x110` instance view, `+0x130` setup view (`+0x80` window, `+0x98` prompt, `+0xa8` tabs). Instance window `create` button = `FUN_1014f4ef0(view)`.

## 4. Data (submod `submod-missile-vls/`)
- `interface/military_raids/country_raids_view.gui`: the panel elements inside `raid_setup_view` (names `mk_rp_*`, `mk_rt<i>_name|q|m|p|p10|max`, `mk_rs<j>`, `mk_rs<j>_on`, `mk_rs<j>_txt`; a background button covers the original list). Also copied into the Millennium Dawn working tree for tests.
- `common/raids/mk_ship_missile_strikes.txt`: 17 raid types, one per building class (air base, naval base, radar, AA, naval HQ, rocket site, fuel silo, supply node, railway, power plant, industrial complex, military factory, dockyard, infrastructure, coastal bunker, enrichment, internet station). `days_to_prepare = 1`, `days_re_enable = 0`, requirement 20 missiles of the guided, hypersonic and ballistic families, `starting_point = { types = { submarine } }`, `ai_will_do = { base = 0 }`. The `modifier` blocks of the base raids belong to `ai_will_do`, NOT to `success_levels` (putting them in `success_levels` gives "Unexpected token: modifier").
- `common/scripted_effects/mk_salvo_effects.txt`: `mk_salvo_damage_calc` maps the flag value to building damage (1, 2, 3, 5, 8, 12 at under 25, 25, 50, 100, 200, 400 missiles) times the result (limited 1, success 2, critical 3).
- `localisation/english/mk_raids_l_english.yml`.
- The base mod's raid files stay original (requirements 10 and 50, 15 day preparation). Do not lower them: a lowered requirement (4) made the raids selectable but was the wrong fix (the owner rejected it).

## 5. Limits and open points
- Range: the pool is "ships of one strategic region", not a per-ship range test; the nominal ship decides reachability.
- Panel: 5 variants, ships scroll with two buttons (no mouse wheel). Tooltips come from the hook `loc_lookup` (`FUN_10281c840`, the localisation formatter): GUI keys `MK_TIP_RT<i>` / `MK_TIP_RS<j>` are answered with generated text. Stat slots of a variant (`variant+0x108+8*i`, x1e5): 43 range, 46 agility, 47 air bombing, 49 naval strike attack, 50 naval strike targetting, 51 ground attack, 59 speed, 62 reliability, 74 build cost (Confirmed by matching the dump with `MD_guided_missiles.txt`). The tooltip names the salvo term "unit Air Defense".
- The success term is only replaced for raids planned in the panel (key = raid type + target words).
- Not tested: refund on cancel, ship destroyed before launch, the 17 new raids, flag-with-value script syntax (`has_global_flag = { flag = X value > N }`), submarines.
- A raid created while the same target already has a raid is rejected by the game ("Already has a raid against this target").

## 6. How to test
`./hoi4nf inject tools/inject/autoraid.cc` creates a raid with the type and target currently selected in the raid manager (open the raid window once on a target first). Unpause with the driver (`key 49` space), speed `key 24 =`. The Launch button was clicked with the driver (`click x y`). See `lessons-learned.md` and the skill `hoi4nf-test-in-game`.


Note 2026-11-18: a richer layout (family/class icons, Clear button, 6 ship rows, wider window) was built and rejected by the owner for alignment; the code still supports icons (`mk_rt<i>_ic_<family>`, `mk_rs<j>_ic_<class>`), `mk_rt<i>_clr` and any `NS` when the GUI file has those elements. A layout editor is planned.
