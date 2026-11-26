# Missile system reference (submarines and surface ships): data, capacity, doctrine, buff, reload, return to port, UI

Bottom line: missiles are real stockpile items carried in wings on launcher ships. The Millennium Dawn (MD) files only declare which modules are launchers and how many cells they add. Everything else (capacity, rules in combat, retreat, reload, return to port, UI) is done by the native layer (`re-lab/modkit`). This document is the detailed reference. The short status and the history are in `missile-submarine-combat.md`; the UI plan is `plans/ui-plan.md`.

Date of this reference: 2026-11-17. Code: `modkit/mods_src/phase10_launcher_capacity.cc`, `phase12_combat_probe.cc` (doctrine, buff, reload, return to port), `phase16_ui.cc`, `phase17_picker.cc`, `phase18_navprobe.cc` (probe). MD branch `sub-missile-vls`.

## 1. What changed in the MD data (the contract with the native layer)

### 1.1 Missile sub-units (`common/units/MD_missile_units.txt`)
| Sub-unit | `carrier_air_wing_size` | `submarine_carrier_air_wing_size` | Other |
|---|---|---|---|
| guided_missile, hypersonic_missile, sam_missile | 10 -> 4 | 10 -> 4 | |
| ballistic_missile | 10 -> 4 | 10 -> 4 | `type = { missile ballistic_missile }` (was only `ballistic_missile`) |
| nuclear_ballistic_missile, nuclear_missile | unchanged | unchanged | |

A missile wing holds 4 missiles. The game clamps the define `NAir::MISSILE_LAUNCHER_CAPACITY` to 10 or more when it reads a defines file, so the native layer writes 4 after the defines load (`P10 NAir::MISSILE_LAUNCHER_CAPACITY 10 -> 4`; env `MK_LAUNCHER_PER_SLOT` overrides, 0 leaves it).

### 1.2 Modules (`common/units/equipment/modules/MD_ship_modules.txt`)
Every module below got `add_equipment_type = missile_launcher` and an `allow_equipment_type` list of missile equipment. No new module was created; existing modules convert in place.

| Module | Added stat | Value | Allowed missiles |
|---|---|---|---|
| `module_naval_vls_cells_4/8/16/32/64/128` (surface strike cells) | `submarine_carrier_size` | 4 / 8 / 16 / 32 / 64 / 128 | guided, hypersonic, ballistic, nuclear ballistic, nuclear |
| `module_naval_sub_vls_cells_4/8/16/32/64` (submarine banks) | `submarine_carrier_size` | 4 / 8 / 16 / 32 / 64 | same list |
| `module_naval_ammo_air_defense_1..8` (anti-air cells) | `strategic_attack` | 8 / 8 / 16 / 16 / 24 / 24 / 32 / 32 | `sam_missile_equipment` only |

`submarine_carrier_size` (stat index 73) and `strategic_attack` (index 71) are used as free counters because no ship module uses them for anything else. The anti-air modules keep their normal `anti_air_attack` values (8, 12, 16, 20, 24, 28, 32, 36) and `build_cost_ic`; only the cell counter was added. Costs, strength and organisation of all modules are unchanged.

### 1.3 What did not change
Hulls, carrier hangars, missile equipment stats, missile production and research, the AI, focus trees and events. Carriers keep their hangar: a ship with a real hangar is never a launcher (section 8).

## 2. Capacity and slots (phase10)
- Cells of a design: `design_cells = (stat73 + stat71) / 1e5` (strike cells plus anti-air cells). Valid range 1 to 4096.
- Missile capacity of the launcher base (`obj+0x78`): the game computes a flat `MISSILE_LAUNCHER_CAPACITY` for every launcher; the hook `comp_cap` (`FUN_1009e8760`) replaces it by the number of cells, only when the game's value is still the flat default and the base is a launcher (kind 1) of a ship design.
- Slots (rows of wings): `slots = ceil(cells / 4)` per design, 1 to 256. The global define `NAir::MISSILE_LAUNCHER_SLOTS` (1 in MD) is swapped for the duration of the calls that read it (`SlotSwap`, hooks `ui_*`, `comp_list`, `comp_slots` `0x1009e99a0`), so each design gets its own slot count. `MK_LAUNCHER_SLOTS=<n>` forces a global value (debug); `MK_LAUNCHER_CAP=off` disables the capacity replacement.
- Example: a submarine with `module_naval_sub_vls_cells_32` has 32 cells, so 8 slots of 4 missiles. A destroyer with `module_naval_vls_cells_16` and `module_naval_ammo_air_defense_3` has 16 + 16 = 32 cells, so 8 slots; the anti-air cells only accept SAM wings.
- A launcher base is kind 1 (`CAirBase+0x7c`): it refuses aircraft wings and takes missile wings. Kind 0 is a hangar, kind 2 a gun emplacement.

## 3. Missiles in the game
A missile is an equipment item in the country stockpile. A wing (`CAirWing`) holds up to 4 missiles of one type; the count is `wing+0x74` and the equipment map `wing+0x1c8` holds the same amount in fixed point (x100000). Every change goes through `wing_add`, which updates both. Missile strength used by the doctrine is the equipment variant stat `naval_strike_attack` (index 47, `variant+0x280`); typical values are 12 to about 30.

## 4. Combat rules (assess18, `phase12_combat_probe.cc`)
Scope: only the player's launcher ships (`owned_by_player`). The code runs at round 0 of a side and again every 10 rounds. `MK_MISSILE_RULES=off` disables everything in this section.

### 4.1 Inputs
- Active members: state without the leaving bits (`state & 0x38 == 0`).
- Enemy strength `S_en` and own strength `S_our` (sum of ship strengths); enemy mix: strength of submarines (`ship+0x5f0` bit 0x80) vs surface ships gives `f_sub` and `f_surf = 1 - f_sub`.
- Crew experience of a launcher ship: `ship+0x6d0 / 1e5`, 0 to 1. Average over the launcher ships: `exp_avg`.
- Fleet state: `f_our = S_our / our_start`, `f_en = S_en / enemy_start`; `losing = f_our < f_en - 0.05`; `badly = f_our < 0.5 f_en and f_our < 0.6`.

### 4.2 Estimate and need
- `sigma = 0.5 (1 - exp_avg)`; `E_est = S_en (1 + N(0, sigma))`, never below 0. Experienced crews estimate well; green crews can be off by 50 percent.
- `q = E_est / S_our`.
- `margin = MK_MARGIN (1.25) x 2.0 if badly, 1.5 if losing, else 1.0`.
- `need_all = margin x E_est`; `need_sub = need_all x f_sub`; `need_surf = need_all x f_surf`.

### 4.3 Power of each ship (per target type)
Constants: `DPR = MK_OTHER_DPR (0.08)`, `WIN = MK_WINDOW (10 rounds)`, `DPS = MK_DMG_PER_STRIKE (6)`, `MAXS = MK_MAX_SALVO (4)`.
- Non-launcher ship (or not the player's): `p_sub = sub_attack x DPR x WIN`; `p_surf = torpedo x DPR x WIN + (hg + lg) x DPR x WIN`.
- Launcher ship: `p_sub = sub_attack x DPR x WIN`; `p_base = torpedo x DPR x WIN`; `p_surf = p_base + min(missiles on board, MAXS) x best strike x DPS`.
- Contribution of a launcher ship: `f_sub x p_sub + f_surf x p_surf`.
- Attack values (sub, torpedo, hg, lg) come from the shared equipment variant; the missile attack reaches only surface targets in this model (hg/lg do not hit submarines; this comes from static analysis and is not verified at run time).

### 4.4 Fleet coverage and retreat
- Fleet power `P_sub`, `P_surf` = sum over all ships. Coverage per type `cov = min(1, P / need)` (1 if the need is 0). `C = f_sub cov_sub + f_surf cov_surf`.
- `C < MK_LOST_C (0.35)`: the fleet cannot cover the threat even using everything: `SetDisengage(side, 1)` (`FUN_10260f160`) makes every member leave; all launcher ships are marked retreated and queued for return to port and reload; no more assessment for that side (log `P20 FLEET RETREAT`).
- `C >= 1` with at least 2 launcher ships: surplus. The weakest contributors leave one at a time (member state set to 8) while `contribution < MK_MIN_CONTRIB_FRAC (0.5) x fleet average` and the fleet still has `C >= 1` without them; at most `ceil(MK_RETREAT_MAX_FRAC (0.20) x launcher ships)` per assessment. Damaged-ship retreat stays with the engine. `MK_RETREAT=off` disables all retreat.

### 4.5 Missile need and choice
- `need_cap = need_surf - non-launcher surface power - sum(p_base)`, never below 0. A submarine-only enemy therefore needs no missiles. A weak enemy also needs none (log: need 0).
- Wanted strength: `want = 0 if q < 0.3, 1 if q > 2.3, else (q - 0.3) / 2`; `need_strike = minStrike + want x (maxStrike - minStrike)` over the wings available in the fleet.
- Allocation is collective: ships ordered by experience (then by missiles on board). In passes (up to MAXS), each ship in order fires one missile per pass until `remaining <= 0`, where `remaining` starts at `need_cap` and drops by `strike x DPS` per missile. If ship A's missile covers the need, ship B stays silent.
- Per ship the wing is chosen as the weakest missile whose strike reaches `need_strike`; if none reaches it, the strongest. The chosen wing loses one missile (`wing_add(-1)`). A ship fires at most MAXS missiles per combat (the salvo is 1 to 4).

### 4.6 Buff (how missiles raise attack)
The attack in combat comes from the shared equipment variant (`variant+0x1d0` lg, `+0x1e0` hg), not from the ship. For a side the factor per variant is:
`weight(ship) = (1 + MK_BETA (1.0) x avg_strike / MK_REF_STRIKE (12)) x (1 + 0.5 (salvo - 1))` for a ship that fired, 0 for a ship that did not;
`factor(variant) = sum of weights / number of ships of the side using that variant`.
hg and lg are multiplied by this factor for the duration of the combat and rewritten every round if the game changes them; they are restored at the end (reference counted by variant; `sweep_stale17` restores a variant if a side stops reporting for 8 seconds). Torpedo and submarine attack are not touched.
Worked example: 20 submarines share a variant. Three fire one missile of strike 24: weight each = (1 + 24/12) x 1 = 3; factor = 9 / 20 = 0.45. The variant's hg/lg are multiplied by 0.45 for the whole side, so ships that did not fire contribute less missile attack, while the three that fired carry the missile bonus. A salvo of 3 with strike 24 gives weight 3 x 2 = 6 for that ship. Observed factors in real battles were 0.45 to 0.60. The shared variant means the buff is a side-level approximation, not per-ship.

### 4.7 Worked example of the need
Enemy strength 1000, our strength 800, `exp_avg = 0.5` (sigma 0.25), `E_est = 1000 x 1.1 = 1100` (one random draw), not losing: `margin = 1.25`, `need_all = 1375`, enemy all surface (`f_surf = 1`): `need_surf = 1375`. Ten escorts with torpedo attack 10 give `10 x 0.08 x 10 = 8` each: 80. `need_cap = 1295`. A missile of strike 24 is worth `24 x 6 = 144`, so about 9 missiles are needed; with MAXS 4 and six launcher ships, the six best-experienced ships fire one missile each, then a second pass, until the need is covered. `q = 1100 / 800 = 1.375`, so `want = 0.54`: a medium-strength missile is preferred.

## 5. Reload (phase12)
After a combat (`cb_vfn12`), ships that fired or retreated are scheduled to reload after `MK_RELOAD_HOURS` (96 game hours) since the last combat. A background thread refills every wing below capacity from the country stockpile (`country+0xd10 -> E; stock map E+0x200`, entries {equipment, amount x1e5}), taking `capacity - count` or what the stockpile has, and updates the wing count and the equipment amount together. If the stockpile has none of that missile the reload adds 0. `MK_RELOAD=off` disables. The reload is timer based; it is not tied to docking.

## 6. Return to port (phase12)
After a combat a ship is queued (`rtb_queue`) when it retreated or when its missiles are at or below `MK_RETURN_BELOW (0.25)` of what it had at the start. The queue is processed from the main idle function (`CInGameIdler::vfn5`, hook `idle_tick` `0x1007a95b0`, outside the combat tick) by building a minimal command object (`+0x28` key array, `+0x34` count, `+0x40` fleet key) and calling the game's `CNavyDetachShipsAndRepairCommand::Execute` (`FUN_1008703b0`). When every ship of a fleet is sent, the whole fleet is repaired at port; otherwise the ships detach into a new fleet. The destination is chosen by the engine's repair routine. `MK_RETURN=off` disables.

## 7. Surface ships
Surface launcher ships use exactly the same doctrine. Differences: capacity is strike cells plus anti-air cells (anti-air cells only hold SAM wings); a surface ship can carry both a launcher base and its normal weapons (its non-missile surface power counts in `need_cap`). SAM wings are held and shown like other missiles, but the SAM doctrine (consumed SAM with a big bonus against aircraft) is not implemented: measurements showed the existing anti-air effect was too small to justify it, so it was deprioritized. Stats that do not come from VLS (guns, other AA) are untouched.

## 8. Carriers
A carrier must keep its hangar. `real_carrier(ship)` is true when the hull flag `+0x5f2 & 0x40` is set or the stat `carrier_size` (index 72, `+0x348`) is above 0. The hook `launcher_flag` (`FUN_1009d8ca0`) answers false for real carriers, so base creation, capacity, wing rules and UI follow the hangar. The hook `is_carrier` (`FUN_1009d7ba0`) answers false for ships without a `CAirBase`, which avoids a crash (the engine assumes every carrier owns an air base). A save that already lost a hangar (before this fix) must be reloaded from an earlier save; the in-place repair that flipped the base kind crashed the daily update and is disabled (`MK_CARRIER_REPAIR=unsafe` re-enables it, do not use). A mixed carrier (hangar plus missiles) is planned in `plans/carrier-mixed-plan.md`.

## 9. User interface
Details of each step and the research behind it are in `plans/ui-plan.md`. Summary of behavior:
- Fleet header and ship rows: an aircraft button for hangar ships and a missile button for launcher ships; each opens the Air Wings by Base screen showing only that kind of base. The per-ship buttons show only that ship.
- Empty hangar wings are hidden in the by-base screen and in the ship details; Shift on the opening click shows them (`MK_UI_EMPTY=show` shows them always). A missile wing with 0 missiles is a marked slot (the type is chosen, it fills when stock arrives) and is always shown.
- Missile picker ("Select a rocket"): filter by type (All, Guided, Hyper., Ballistic, Nuc.Ball., Nuclear, SAM) and wings per click (x1, x5, x10, Fill all). Shift+click fills every free slot. Re-picking on an existing wing fills the remaining empty slots. The active filter and quantity have a green button behind them. A fresh opening resets to All and x1.
- Header of a launcher ship in the by-base screen: "Wings used/slots".
- Back button: next to the close button of each base header after jumping from the fleet or ship panel; it restores the map mode and the previous selection. Backspace is its shortcut. Leaving the screen with the close button clears the history.
- Tooltips: one per new button (English only).

## 10. Environment knobs
Rules and doctrine: `MK_MISSILE_RULES`, `MK_BETA` (1.0), `MK_REF_STRIKE` (12), `MK_MAX_SALVO` (4), `MK_MARGIN` (1.25), `MK_OTHER_DPR` (0.08), `MK_DMG_PER_STRIKE` (6), `MK_WINDOW` (10). Retreat: `MK_RETREAT`, `MK_LOST_C` (0.35), `MK_MIN_CONTRIB_FRAC` (0.5), `MK_RETREAT_MAX_FRAC` (0.20). Reload and return: `MK_RELOAD`, `MK_RELOAD_HOURS` (96), `MK_RETURN`, `MK_RETURN_BELOW` (0.25). Capacity: `MK_LAUNCHER_CAP`, `MK_LAUNCHER_PER_SLOT` (4), `MK_LAUNCHER_SLOTS`, `MK_CARRIER_REPAIR`. UI: `MK_UI=off`, `MK_UI_EMPTY=show`, `MK_PK`. Test only (they consume real missiles): `MK_FORCE_E_EST`, `MK_FORCE_F_SURF`, `MK_FORCE_CAPACITY`, `MK_AUTO_WINGS`, `MK_AUTO_FIND`, `MK_AA_TEST`, `MK_AA_TEST_ENEMY`.

## 11. Validation done and limits
Validated in real battles: weak enemy (need 0, no missile), forced capacity (3 missiles from the best-experienced ships, factor 0.45 to 0.60, variant restored), forced overwhelming estimate (fleet retreat in 5 rounds), forced surplus (20 percent retreat, salvo 3), reload mechanism, return to port (26 command calls, no crash), carriers keep the hangar, UI by the user. Not verified: mixed submarine and surface enemies, the claim that missile attacks cannot hit submarines, the SAM doctrine. The intermittent load crash (about 1 in 13 loads, also in the unmodded variant) is unsolved; `tools/observer_session.sh` relaunches when it happens. The Back button stores raw object pointers (no check for a deleted fleet).

## Raid map view (map mode 16): launchers on the map (2026-11-26)
Problem: with the salvo panel open the map shows no unit counters, no ships in ports and no land silos. Evidence level per line.
- Mode id: 16 while the panel is open (injector `dev/inject/mapmode.cc`, log `P61`). **Confirmed in game.**
- Province updater `FUN_101b4ec90(gfx, province, settings, flag)` writes the icon flags `gfx+0x1050..0x1066` from the settings struct (`settings+0` = mode id). **Confirmed** by the `P63` dump: for a silo province flags `+0x1051`, `+0x105d`, `+0x1065` are 1 in modes 1 and 2 and 0 in mode 16; for a port province `+0x1051`, `+0x1065`. Counter kinds mask `gfx+0x1054` is 0 in mode 16 and 7 after the patch. **Confirmed in game** (counters appear).
- Counters of other units: the bucket sorter `FUN_101b54000(float dt, gfx, province, owner, flags, flag6, reps, prio)` (first argument is a float in xmm0; wrong register order made the first filter read the wrong arguments) fills `uint16 counts[0x26]` at `0x1037f6ce0` and unit arrays (8 bytes, `bucket*0x400`) at `0x1037f6d30`. The plugin keeps only the fleets of the listed launchers (`P62`, `P64`). Fleet key = `ship+0x6f0` equals the unit pointer in the province list. **Confirmed in game** at sea.
- Ships in port: the naval base icon (`CNavalBaseMapIcon`, `FUN_1019a5ef0` -> `FUN_1019a6a50`) clears its ship list when `FUN_101b185b0` is false; that calls controller vfn `+0x3b0` = `FUN_1007b4eb0` (class CInGameIdler), which returns false for modes 8, 16, 27 (mask `0x8010100`), else `zoom <= DAT_103721318 / DAT_102e9c2ec`. **Confirmed in the code and in game** (hook `ctr_visible`: ships in port appear).
- Air base icons (groups 5, 6, 7) are drawn by `FUN_101b1bb20` only when the mode is 1; the plugin runs it with the mode value switched to 1 while the panel is up (hook `icon_groups`). **Confirmed in the code and in game** (silos appear).
- Switches (exported `volatile int`, set with `dev/inject/raidmap_set.cc`): `mk_raidmap_show` (7), `mk_raidmap_filter` (1), `mk_raidmap_silo` (1), `mk_raidmap_port` (1).
