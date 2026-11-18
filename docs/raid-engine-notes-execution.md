# Raid engine notes: creation, execution, consumption (macOS x86_64, Ghidra unslid addresses)

Static analysis only (nothing was run). "Confirmed" = read directly in decompiled code (and, where noted, in the script docs `common/raids/_documentation.md`). "Inferred" = deduced from structure or naming. Raw decompile dumps: `re-lab/out/rx1.txt` .. `rx24.txt` (rx = this study), caller lists `rc1..rc6.txt`.

## 0. Summary of what matters for the plugin

1. A raid is created by `CCreateRaidCommand::Execute` (`0x1014ce630`) -> `FUN_10151d780` (build instance) -> `FUN_101537500` (state ASSEMBLING + command-power allocation). Launch = `FUN_101538f60` (state IN_PROGRESS).
2. The engine does NOT take missiles out of the wing for a missile raid. The wing is only "assigned" (flag + id), detached from its mission, then moved by the raid system. Wing losses happen only through the script effect `raid_damage_units = { plane_loss = ... }` (function `FUN_10004ac20`, "KillAirplanes"). In the MD raid scripts, `cruise_missile_strike.txt` and `naval_raids.txt` contain no `plane_loss`; only `nuclear_raids.txt` (0.05) and `air_raids.txt` (`finalize_raid_plane_losses`) do.
3. Stockpile consumption exists only for `essential_equipment` / `additional_equipment` (MD: only `drone_strike_raids.txt`, `medium_plane_suicide_airframe` x500/x1000). It is collected into the raid by the generic equipment distributor, destroyed by `destroy_additional_equipment` (default 100 %) at outcome, remainder returned to stockpile.
4. The unit requirement check is re-evaluated on every raid tick (`FUN_1015399f0` -> `FUN_101523090`); if it fails the raid is cancelled. So a "nominal wing" trick must keep the check true for the whole raid, not only at creation.

## 1. Creation

### CCreateRaidCommand (Confirmed)
Command object layout (from `Execute` `0x1014ce630` and `IsValid` `0x1014ce010`):

| off | meaning |
|---|---|
| +0x24 | actor country tag (int) |
| +0x28 | raid type pointer (`CRaidType*`, NRaids::CRaidDatabase item) |
| +0x30 | target (`SRaidTarget`, 0x28 bytes; valid = `FUN_101546c60`) |
| +0x58 | source (`SRaidSource`, 0x34 bytes + vtable; valid = `FUN_10153e1a0`) |
| +0x90 | unit (`SRaidUnit`, 16 bytes = two 8-byte refs `{type,id}`: [0] land unit, [+8] air wing; valid = `FUN_101551290`) |
| +0xa0 | risk level (int 0 LOW, 1 MEDIUM, 2 HIGH) |
| +0xa4 | auto-launch bool |

`IsValid` (`0x1014ce010`) checks in order: type set; tag > 0; target valid; leader target has province; source valid; unit valid; unit's owner == actor (wing owner at `unit+0x1d8` of the resolved ref, or the source ship owner); source has a province and is controlled by actor/faction; `FUN_101523090(type, unit)` (unit meets type requirements, message "raid unit does not meet the raid type requirements"); no existing raid on the same target (`FUN_10151da40`); `FUN_101522610(type, country, target, 0)` = `FUN_101522670` (essential-equipment vs stockpile, see section 3) AND `FUN_1015227f0` (type available/launchable-from triggers + source in range). All failures write `#~ ...` strings.

`Execute` (`0x1014ce630`): `raidData = FUN_101540e60(game+0x3b0, tag)` (per-country raid data; `+0x60` int = distribution priority, set by `CSetCountryRaidsPriorityCommand::Execute 0x10020ef50`), then `FUN_10151d780(raidData, type, &target, &source, &unit, risk)`; if cmd+0xa4 then `FUN_101539080(raid,1)` (autolaunch flag at raid+0x30, then `FUN_1015390a0` tries to launch at once); then `FUN_101537500(raid)`; then local-player GUI refresh.

`FUN_10151d780` (Confirmed): rejects if an existing active raid of this country already has the same target (`FUN_1015484e0`); allocates `CRaidInstance` (0x1c8 bytes, ctor `FUN_1015359c0` via `FUN_10151b590`), appends to raidData+0x18 vector, stores type (+0x90), target (+0x98..+0xbf), source via `FUN_10153b530` (-> +0xd0..), unit via `FUN_10153b590` (-> +0xc0, calls `FUN_101551150` = unassign unit from its current orders, then `FUN_1015510e0` = bind unit to this raid), risk (+0x40), re-sorts lists `FUN_10151ce40`.

`FUN_101537500` (Confirmed): `FUN_101537450(raid,1)` = allocate command power (see 3), then state := 1 (ASSEMBLING), then `FUN_101537790` (see 3, ship collection), then registers the raid in the raid system list (`game+0x3b0 + 0xd8`, `FUN_1015021b0`).

### CRaidInstance fields (Confirmed unless marked)
| off | meaning |
|---|---|
| +0x00 / +0x18 | vtables `0x1035944e8` (CRaidInstance) / `0x103594570` (secondary base = `CEquipmentDistributable`) |
| +0x08/+0x0c | instance key {id, type} (resolved by `FUN_10280ef30`) |
| +0x30 | autolaunch (byte) |
| +0x34 | autolaunch threshold level 0..4 (VERY_LOW..VERY_HIGH; Confirmed from serializer `0x101536da0`) (Inferred: this is the "CSetRaidAutoLaunchOption" value) |
| +0x38 | state: 0 none, 1 ASSEMBLING, 2 PREPARING, 3 PREPARED, 4 IN_PROGRESS, 5 ENDED |
| +0x3c | outcome: 1 FAILURE, 2 LIMITED_SUCCESS, 3 SUCCESS, 4 CRITICAL_SUCCESS, 5 CANCELED |
| +0x40 | risk 0 LOW, 1 MEDIUM, 2 HIGH |
| +0x44 | preparation hours counted (state 2) |
| +0x50 | travel progress, 0..100000 (state 4) |
| +0x58 | owner = country raid data (`+8` tag, `+0x60` priority) |
| +0x60 | CVariables (script variables of the raid scope) |
| +0x90 | raid type pointer |
| +0x98 | target (SRaidTarget) ; +0x1c0 target province id (written at end) |
| +0xc0 | unit (SRaidUnit: [+0xc0] land unit ref, [+0xc8] air wing ref) |
| +0xd0 | source (SRaidSource); +0xe0 source ship ref |
| +0x108 | collected-equipment map (sorted vector of {equipment*, amount x100000}: entries ptr `+0x128`, count `+0x134` relative to raid, i.e. map+0x20/+0x2c) |
| +0x148 | collected nukes count |
| +0x150 | `CCommandPowerAllocator` (+0x168 name string) |
| +0x180/+0x188.. | end timestamp bookkeeping (`+0x190` = game hour at end, used for the outcome-report TTL) |

Raid type fields seen (Confirmed offsets, names from script docs): `+0x60` priority-ish int (read by the distributor vfn12 as `owner+0x60`, not type), `+0x390/+0x4d0/+0x610/+0x750` outcome blocks (failure, limited, success, critical; each block: `+0` destroy_additional_equipment fraction x100000, `+8..` actor_effects, `+0x58` victim_effects, `+0xa8` division_effects, string pairs at `+0x110/+0x128` custom sound/visual), `+0x890` success factor set, `+0x8f8`/`+0x904` unit_requirements array (stride 0x58, count at +0x904), `+0x910` additional_equipment, `+0x930` essential_equipment (struct {map; int nukes at +0x18}), `+0xa30` command power cost, `+0xaa8` nuke type index, `+0xa81` flag, `+0xa84` int (Inferred: "keep record for N days").

## 2. What happens to the wing

### Assignment (Confirmed)
`FUN_1015510e0(unit, raid)`: if `unit[0]` ref resolves (land unit): `FUN_10192e0f0(obj-0x10, raid)`; if `unit[+8]` resolves (air wing): `FUN_10004fff0(wing, raid)`:
- `wing+0x9c4 := raid key` (8 bytes; null when unbound);
- `FUN_100026430(wing+0x88)`: mission block mission mask (`+0x10`) := 0 and `FUN_100026230(...,1)` (refresh);
- `FUN_100026770(wing+0x88, 0, 1)`: region := none (removes the wing from the strategic-region mission list `FUN_1009fc540`), resets `+0x14`, `+0x44`, `+0x78`;
- `FUN_10004cc20(wing)`: clears `+0x48/+0x50/+0x68`, leaves the base's wing lists (`FUN_1009ed2a0`), clears `+0x70` flags, may reset mission again.
So the wing is NOT damaged, NOT given a new air mission (the string "Assigned mission to airwing in raid" belongs to the `FUN_100026c00` SetMission assert path, not to raids), NOT moved by the air system; the raid system animates a separate unit entity. `FUN_101551430(unit, raid)` verifies binding by comparing `wing+0x9c4` with `raid+8/+0xc`.
Before the bind `FUN_101551150` issues `COrderUnassignCommand` for land units that have orders. For wings it is a no-op.

### Prepare / launch (Confirmed)
- Tick `FUN_1015391a0(raid)` (per-raid update): cancels with a localized reason if the unit cannot be unbound (`raid_canceled_cannot_unassign_unit`), the unit cannot reach the source (`raid_canceled_cannot_reach_source`), the source moved out of range (`raid_canceled_source_moved_out_of_range`), or `FUN_1015399f0` is false (source invalid, unit no longer bound to this raid, source not controlled, or `FUN_101523090(type, unit)` false => `raid_canceled_no_unit`) via `FUN_101537ca0(raid,5)`. Otherwise `FUN_101539b30` (advance), `FUN_101538c00(raid,2)` -> `FUN_101538e60` (state 2, hours=0), then `FUN_1015390a0` (autolaunch).
- `FUN_101539b30`: state 2: when `FUN_101538c00(raid,3)` holds, `FUN_101539e10` returns remaining hours (`(unit/source distance...)`: `FUN_1015230f0(type)*24 - raid+0x44`); at <=0 state := 3. State 4: `raid+0x50 += FUN_101552090(unit, owner, type, raid)` (speed: wing speed `FUN_10004fb80` x `RAID_UNIT_SPEED_MULTIPLIER` x type speed `+0xaa0`); when remaining <= 0 -> `FUN_101538930` (roll outcome).
- Launch: `CExecuteRaidCommand::Execute` (vfn11 `0x1014cee30`) -> `FUN_101538f60(raid)`; also `FUN_1015390a0` (auto launch: only if `FUN_101538c00(raid,4,0)` true and threshold `raid+0x34` <= computed success tier). `FUN_101538f60`: `FUN_10151dab0(raidData, raid)` (adds type to the country's active-type bookkeeping using `type+0xa81`/`+0xa84`), state := 4, `raid+0x50 := 0`. NOTE: in release builds there is no launchability check inside `FUN_101538f60` (the `FUN_101538c00(raid,4,0)` call sits in an assert branch gated by `DAT_1037f2e81`); `CExecuteRaidCommand::IsValid` (`0x1014ced50`) only checks that the raid instance exists. The UI/AI call `FUN_101538f40(raid, tooltipStr*)` (can-launch, writes the reason text) first.

### Outcome roll (`FUN_101538930`, Confirmed)
Success chance `FUN_101531b30(type+0x890, raid)` + risk modifier `FUN_1015329c0(risk)`, critical `FUN_101531c30`, disaster `FUN_101531cb0`, random `FUN_1028381a0`. Result tier 1..4 passed to `FUN_101537ca0(raid, tier)`.

## 3. Consumption

### Command power (Confirmed)
`FUN_101537450(raid, flag)`: `FUN_100134cc0(raid+0x150, type+0xa30)` sets the allocation amount = `command_power`/`cost`; builds the name (`FUN_101539690`) and calls `FUN_1012272a0(country, raid+0x150, flag)` (allocate). It is an ALLOCATION held while the raid is alive, not a one-off spend: freed at end by `FUN_101233360(country, raid+0x150)` + `FUN_1012336c0` in `FUN_101537ca0`. Called again with flag 0 from `vfn8 0x1015372f0` (refresh). Manpower: nothing found (Not established that none exists, but no manpower access appeared in any raid function read).

### Stockpile equipment (Confirmed for the check, Inferred for the transfer)
- Script semantics (doc): `essential_equipment` = must be in stockpile to CREATE; `additional_equipment` = collected after creation; amounts are not additive (max of the two per item); ships (hulls) can be collected from existing fleets.
- Creation check: `FUN_101522670(type, country, tooltipStr*)` -> `FUN_10152e3f0(type+0x930, stockMap = country->E+0x200, flagCreate=0, nukesHave, nukeTypeIdx(type+0xaa8), floor, tooltipStr*, ...)`, with `E = *(country+0xd10)` (same stock map as engine-facts.md). It builds the "Missing equipment in stockpile" header (`tooltip_raid_missing_equipment_header`) plus one `tooltip_raid_missing_equipment_entry` line per short item (EQUIPMENT/AMOUNT). With flag=1 (collection phase, `FUN_101538c00`/`FUN_101539d60`) the header is `tooltip_raid_waiting_for_equipment` and the compared map is the raid's collected map `raid+0x108`. Entries of `FUN_10152e3f0`'s first arg are `std::map`-like nodes (key +0x20 = equipment*, value +0x28 = int amount); amounts compared in whole units (x100000 scale in stock).
- Collection: the raid inherits `CEquipmentDistributable` (secondary vtable `0x103594570`). Interface (Confirmed from CRaidInstance thunks): vfn2 `0x10153a0c0` wants(equipment) -> 100000/0 (true if equipment is in `type+0x910` or `type+0x930`); vfn3 `0x10153a310` -> `FUN_10153a230(raid, equipment, amount)` = receive: `need = max(remaining(type+0x930), remaining(type+0x910))` (`FUN_10152ea20`), `take = min(need, amount)`, `raid+0x108 += take`, returns the leftover; vfn4 `0x10153a190` priority = `ownerRaidData+0x60 * 100000`; vfn5 `0x10153a3c0` returns {category 0xe, owner tag}. The distribution loop that calls these and subtracts the taken amount from the stockpile was NOT located (other implementors: `CTimedActivityEquipmentDistributable`, `CHqDeploymentDistributable`, same interface base `0x10357d950`). Inferred: the country's equipment distribution step offers stockpile to distributables in priority order and debits the stock by (offered - leftover).
- Ship collection: `FUN_101537790` (called once from `FUN_101537500`): if the type lists a ship-class equipment in `+0x930/+0x910` (flag mask `0x80004003c1`), walks country fleets -> task forces -> ships, matches ship variant keys, calls `FUN_10153a230` for each ship's variant composition and, if anything was taken, deletes the ship from its task force (`FUN_100acc3b0`: `FUN_100ac17e0(taskforce, ship, 0, 3)` + destructor + delete empty task force). So hull-type "additional equipment" consumes whole ships. Not relevant to missiles.
- Gate: `FUN_101538c00(raid, target>=2, ...)` requires the collected map to cover both type maps (`FUN_101539d60`), so a raid with essential equipment cannot advance beyond ASSEMBLING until collected.
- Return/destroy at the end: `FUN_101537ca0` runs the outcome block effects (`FUN_101531560`) then `FUN_101538b00(raid, block[0])` = `raid+0x108 -= raid+0x108 * fraction` (fraction = `destroy_additional_equipment`, default 100000 = all). For CANCELED the block is null: nothing destroyed. Then `FUN_101538340(raid)` returns the remaining collected equipment: hull items back as new ships via `CNavalDeployment` (`FUN_10147e910/...`), convoy-class items to the convoy pool (`country+0xf88`), everything else (and nukes via `FUN_1008b5fa0`) back to the stockpile `E+0x200` (`FUN_1014b9dc0(E, map)` adds all entries). So the net stockpile consumption = destroyed fraction x collected amount.

### Wing losses / missiles (Confirmed)
- Only via `raid_damage_units` (effect object `CDamageRaidUnitEffect` apply `0x1015530a0`): `FUN_101551920(unit, str, org, ratio)` (land units) and `FUN_1015519e0(unit, planeLoss x100000, ratio, &tag)`, which caps at the wing's count (`ref+0x64` = wing `+0x74`), then `FUN_10004ac20(wing, n, tag)`.
- `FUN_10004ac20(wing, count, tag)` ("KillAirplanes"): removes `count` random aircraft from the wing equipment map (`wing+0x1c8`, each pick `FUN_1011e1e90(map, variant, -100000)`), recomputes `wing+0x74` from the map (`FUN_1011e1840`), updates the loss statistics, and logs "KillAirplanes old size". This is the canonical consistent "remove missiles" operation. `wing+0x74` therefore = total aircraft/missile count of the wing (map total / 100000).
- Land units: damage/org through the unit vtable (`+0x110`), division xp via `raid_add_unit_experience` (`FUN_101553540`).
- MD scripts: guided-missile raids (`unit_requirements` guided_missile_equipment min 10 / 50) have NO plane_loss and NO essential equipment => engine consumes nothing from the wing or stockpile; only the command-power allocation and the prep/launch timers.

## 4. End and aftermath (`FUN_101537ca0(raid, outcome)`, Confirmed)
Sets state 5 and outcome (+0x3c); `FUN_10151ce40(raidData)` moves it to the finished list (kept for `RAID_OUTCOME_REPORT_DAYS_TO_LIVE`); releases the source `FUN_10153f0b0(source,0)`; unbinds the unit `FUN_1015510e0(unit,0)` (wing: `wing+0x9c4 := null`, no mission change) then `FUN_101551000(unit)`: land unit `CCancelMovementCommand`, wing `FUN_10004d9c0` = `wing+0x70 := 1` (return flag), `FUN_10004cc20` if idle, `FUN_100026f40(wing+0x88)` (mission cleanup/region none), `FUN_100da00a0`. Writes `raid+0x1c0` target province. Telemetry event `executed_raid` (`FUN_1007671d0`: raid_id, target_type, location_id, outcome, target_country, risk_taking, autolaunch). Side events `FUN_100dddf20` (nuclear facility / "rescue_captured_general" chains). Selects outcome block `type+0x390` (1) / `+0x4d0` (2) / `+0x610` (3) / `+0x750` (4), runs it in raid scope (`FUN_101531560`: actor_effects, victim_effects, division_effects), applies destroy fraction, returns equipment (`FUN_101538340`), frees command power, removes from raid system list (`FUN_101502670`), notifies feedback UI (`FUN_101538550` / `FUN_1015386b0`, `FUN_10151ddb0`, `FUN_100eddc00` for outcomes 3/4).
Cooldown against the same target: `days_re_enable` / `RAID_DEFAULT_TARGET_COOLDOWN_DAYS` (checked via the same-target test `FUN_10151da40` in `IsValid`; record stored at the end through `FUN_101538550`). Wing afterwards: simply free again (return flag set); no cooldown or damage on the wing itself except scripted effects.

## 5. Hook recommendations

Goal (a): creation succeeds with a nominal wing; the plugin debits missiles from several ships at launch. Goal (b): no double debit.

| # | function | signature / meaning | why |
|---|---|---|---|
| H1 | `FUN_10152df90(req, unitRef)` (cond: one 0x58-sized requirement element) or, narrower, `FUN_10152bec0(req, composition)` | returns bool (al): unit meets this requirement. `req+0xe0/+0xe4` min and flag, `+0xe8/+0xec` max (amount x100000 per composition entry) | This is the only place the amount threshold is evaluated. It is reached from `FUN_101523090` (command IsValid, `0x1014ce010`; per-tick `FUN_1015399f0`; `CPlayerStatusCache` valid-unit cache `FUN_101503eb0/FUN_1015042e0`; UI). Returning true for a plugin-qualified launcher-ship wing makes creation, validity cache and the per-tick re-check all pass. The plugin must decide using the SUM of missiles across the pooled ships (it knows the ships) and must keep returning true until the raid ends, otherwise `raid_canceled_no_unit` cancels it. |
| H2 | `FUN_101538f60(raid)` (launch) | arg = `CRaidInstance*`; void. Called from `CExecuteRaidCommand::vfn11 0x1014cee30` and from `FUN_1015390a0` (autolaunch). | Single choke point for "raid starts" (state 4). Pre-call: read `unit = raid+0xc0`, wing ref at `raid+0xc8`, type at `raid+0x90`, requirement amount from `type+0x8f8` (min at req+0xe0); verify the pooled ships still hold enough; debit; then call the original. If the plugin cannot debit, it can abort by returning without calling the original (the raid stays PREPARED; for autolaunch `FUN_1015390a0` just leaves it). Because it runs in the game thread inside the command/tick, do the debit here and not in IsValid. Also valid: hook `FUN_101538c00(raid, 4, tooltip*)` (can-launch) to add a "not enough pooled missiles" reason; returns bool. |
| H3 | `FUN_10004ac20(wing, count, tag)` (KillAirplanes) | wing = `CAirWing*`; count = number of aircraft; tag = country | Use it, or `wing_add` with negative, to debit each donor ship's wing consistently (keeps `+0x1c8` map and `+0x74` equal). Must not be called inside the combat tick; the launch hook runs from the command/tick path (Confirmed to be the normal gamestate thread). |
| H4 (optional) | `FUN_101537ca0(raid, outcome)` | end of raid (outcome 1..5) | If the plugin wants to refund missiles on CANCELED (5) or apply plane losses differently. |
| H5 (optional) | `FUN_101538f40(raid, tooltipStr*)` | can-launch used by UI/AI | To show a custom reason ("pooled missiles insufficient"). |

Avoiding double consumption:
- For raid types without `plane_loss` and without `essential/additional_equipment` (all MD missile raids: `cruise_missile_strike.txt`, `naval_raids.txt`), the engine consumes nothing from the nominal wing, so the plugin's debit at H2 is the only one.
- For types with `plane_loss` (`nuclear_raids.txt` 0.05; `air_raids.txt` via `raid_planes_lost`): the engine will call `FUN_10004ac20` on the nominal wing (which must hold >= that many aircraft, else it clamps to `wing+0x74`). If the plugin pools donor missiles it should either exclude those types or give the nominal wing a real count.
- Stockpile consumption (`drone_strike_raids.txt`) is independent of the wing; do not debit it from ships.
- Guard against re-entry: mark the raid (key `raid+8/+0xc`) as "debited" in a plugin set at H2; clear on H4.
- Missile-ship raids launched from a ship: the SOURCE is the ship base (`raid+0xe0` ship ref, kind 1 launcher); `FUN_101542460` decides source availability; the requirement check is on the wing (unit), independent of source, so the nominal wing can be a wing at the same ship (largest or any wing with >= 1 missile) while the requirement hook (H1) reports the pooled total.

## 6. Not established / caveats
- The equipment distribution loop (who calls the `CEquipmentDistributable` vfns and debits the stockpile) was not found; only the receive side (`FUN_10153a230`) and the return side (`FUN_101538340`) are Confirmed. Whether the debit occurs per day or per hour is unknown.
- Meaning of raid `+0x48`, type `+0xa81/+0xa84`, and whether manpower is ever touched: not established (no evidence of manpower use).
- Exact semantics of the first element of `SRaidUnit` vs second ([0] land, [+8] air) is Inferred from `FUN_1015510e0` (calls different routines on each ref; the air one writes the wing's `+0x9c4`).
- `FUN_101538f60` skipping the launchability check in release builds is Inferred from the gated assert branch; verify at runtime before relying on it (a hook on H2 should still call `FUN_101538c00(raid,4,0)` itself if it wants the engine's checks).
- `0x80004003c1` / bit tests on equipment `+0x3f8` flags (ship, convoy, plain) were not decoded; branch assignment in `FUN_101538340` is by flag (ships -> naval deployment; convoy-flagged -> convoy pool; rest -> stockpile) and is Inferred.
