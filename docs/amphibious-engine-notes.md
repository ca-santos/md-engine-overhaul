# Amphibious operations: engine facts (static analysis, 2026-11-21)

Source: three read-only passes over the decompiled pseudo-C in `re-lab/out/src/{named,class,anon}` plus `re-lab/tools/script_tokens.tsv`. Nothing here was verified at run time. Evidence levels: **Confirmed** = the code was read (function address given); **Hypothesis** = inferred. Pseudo-C is a hint and a `_hyp` name is never evidence. Offsets are object-based unless marked "ref-based" (a reference object pointer is `object+0x10`; handle resolution `FUN_10280ef30` returns that interior pointer).

## 1. How a division crosses the sea today

- A division is a `CArmy`/`CUnit` (map counter). There is **no boat object and no embarked flag**. The state "at sea / being transported" is `unit+0x2f0 != 0`: a pointer to its `CNavalUnitTransfer` (vtable `0x103510980`, size `0xb0`). Confirmed.
- The unit moves by its **own path**: `FUN_101929b40` (`SetPath`) writes the province id array at `unit+0x200` (count `+0x20c`). The per-tick mover is `FUN_1019231c0`: progress `unit+0x240`, pops a hop when progress >= cost, then calls the virtual at `+0x138`, `SetLocation` (`0x1019241b0`, extended by `CArmy` `0x10008df40`). Confirmed.
- **Gate:** if the next province is sea (province `+0xb8 -> +0xca` bits 0/1 clear, Hypothesis on the bit names) and `unit+0x2f0 == 0`, the move is aborted (`1019231c0`, label `LAB_1019233bc`). So any unit located in a sea province must belong to a transfer. Confirmed.
- Speed: `101917340`: `NNavy::NAVAL_TRANSFER_BASE_SPEED (DAT_103729448)` times `101917570()` (modifier id 0x29), used by `100086420` (CArmy speed). Landing hop cost: `101929770` returns `AMPHIBIOUS_INVADE_MOVEMENT_COST` when sea -> land. Confirmed.
- Whether the unit sits in the port or in a sea province during the trip: **unknown** (probe needed).

### Naval transfer / invasion group (`CNavalUnitTransfer`)

| Offset | Meaning | Token | Status |
|---|---|---|---|
| +0x18 / +0x24 | combat refs, count | combat 0x2916 | Confirmed |
| +0x30 | spotter ref | spotter 0x3c80 | Confirmed |
| +0x38 / +0x40 / +0x44 | unit refs, cap, count | unit 0x28a3 | Confirmed |
| +0x50 | target province id | target_provinces 0x2d15 | Confirmed |
| +0x54 | origin province id | province 0x2840 | Confirmed |
| +0x58 | owner country | country 0x289a | Confirmed |
| +0x5c | invasion flag (`_bIsInvasion`) | invasion_group 0x316a | Confirmed |
| +0x5d / +0x5e / +0x60 | is_returning / force_revalidate / cooldown | 0x3938 / 0x393f / 0x391e | Confirmed |
| +0x68 / +0x70 / +0x74 | path ids, cap, count | path 0x174 | Confirmed |
| +0x88 | `CConvoySubscriber` | convoys 0x3062 | Confirmed |
| +0x90 | convoys allocated | n/a | Confirmed (read in `1008b0c70`) |
| +0x80 | meaning unknown | n/a | Hypothesis |

Unit fields: `+8` type (0 = army division, 1 navy, 0xd allowed for transfer but not invasion, identity of 0xd is a Hypothesis); `+0x1f0` current province object (`+0x9c` = province id); `+0x1f8` previous province; `+0x2b8/+0x2c4` queued actions; `+0x138 -> +0x2a0` stat block holding the transport weight (see section 3).

Lifecycle functions (all Confirmed):
- `FUN_100a48ef0(country, unitRefs, fromProvId, toProvId, order)`: detaches units from old transfers, pathfinds (`10134fc30`; invasion branch `100910290`), checks convoys (`1001bc110(country+0xf88) >= 1001bcf80(units)`), allocates the transfer (`0xb0`), `1008ae000` ctor, `1008aeeb0` (origin), `1008aead0` (target, path, units), appends to the country list at `country+0x130` (count `+0x13c`). Asserts "Trying to assign non-invasion unit to an invasion".
- `1008aec00` / `1008b10a0` add units (sets `unit+0x2f0`, then `RequestConvoys`); `1008af080` removes one (clears `+0x2f0`, runs `101922c90`); `1008af1d0` disbands.
- `100a3e8b0` per-country tick: if `1008af3b0` (non-empty and valid) is false it disbands and deletes the transfer; otherwise `1008afbe0(transfer)`.
- `1008afbe0` per transfer tick and landing: destination `= +0x50 + is_returning*4`; a unit has arrived when `*(unit+0x1e0 -> +0x9c) == destination`; for invasions it fires `on_naval_invasion` (scopes 0x1c6/0x1c9/0x1cd) and registers the floating-harbor modifier; arrived units are removed with `1008af080`; others re-routed by `1008af4d0`.
- `1008b0c70(transfer, x, n)`: convoy loss; spends `n` from the pool, damages every unit with `1008b0960`.
- `FUN_1025eb010`: a naval combatant can hold a transfer (dynamic_cast typeinfo `0x1035109d8`); in combat the transfer is represented by virtual `CConvoyShip` objects (`+0x38 transfer_navy` ref). Confirmed.
- Safe unit removal from a transfer and relocation: `teleport_armies` (`101148170`): `101925510` (leave combat), `101922c90` (cancel movement, leaves the transfer), then the `+0x138` virtual. Confirmed reading.

### Invasion orders

- `COrderInstance` (`operator_new(0x398)` in `10095bed0`): `+0x30` type (3 naval, 4 air), `+0x70/+0x7c` target province ids, `+0xb8` invasion source province, `+0xd8` preparation progress (x1e5), `+0x11a` ready flag, `+0x1e0/+0x1ec` assigned units, `+0x368` floating-harbor ref, `+0x10` transport capacity (Hypothesis). Confirmed otherwise.
- `COrderSetInvasionSourceCommand::Execute` `0x100947e30`: fields `+0x24` group, `+0x2c` order index, `+0x34` source province, `+0x38` unit refs, `+0x50` floating harbor. `CAddNavalInvasionTargetCommand::Execute` `0x100948f10`, `CRemove...` `0x100948a30`. IsValid calls `FUN_100948350` which emits `NAVAL_INVASION_PLAN_CAP_REACHED` using `FUN_101236bc0/101236ec0` on the country (the cap getter; the name "GetNavalInvasionDivisionCap" is NOT proven).
- `FUN_100911a90`: sums `1001bd000(unit)` over order units with `type==0 && unit+0x2f0==0` and compares with `order+0x10`; emits `NAVAL_INVASION_LACK_TRANSPORT`, then `NAVAL_INVASION_LACK_PREPARATION` (`FUN_1008fafe0` = required hours), then `FUN_10090ffa0` (`NO_UNITS_ASSIGNED_TO_ORDER`, `NAVAL_INVASION_NOT_REACHED_START`, route check). Confirmed.
- `CanTransport` `0x101929270`: needed `= 1001bd000(unit)`, free `= 1001bc000(country+0xf88, NAVAL_TRANSFER_PRIORITY)`; errors `TRANSPORT_NOT_ENOUGH`, `TRANSPORT_NO_NAVAL_BASE`, `TRANSPORT_NO_FROM_NAVAL_BASE`, `TRANSPORT_NOT_DURING_COMBAT`, `TRANSPORT_ALREADY_ACTIVE`, `TRANSPORT_NO_ACCESS`, `TRANSPORT_NO_SEA_ROUTE`. Confirmed.

## 2. No link between ships and carried units

Confirmed absence (grep of CShip*, CFleet*, CTaskForce*, CStrategicNavy*): no field points to a transfer or to units, and no cargo/embark token exists. Only indirect links: `CConvoyShip` (combat only), `CNavyTheaterTaskForceItem` (UI casts a ref at `+0x3e0` to `CNavalUnitTransfer`, so the UI already treats a transfer like a task-force-like entity), and AI invasion support objectives.

## 3. Transport weight

- Stored, not derived at read time: `unit+0x138 -> +0x2a0`, fixed point x100000. Getter `0x1019290f0` (pure read, no gamestate assert). Convoys needed: `1001bd000(unit) = ceil(weight/100000)`; sum helpers `1001bced0` (handle array) and `1001bcf80` (raw pointers). The UI (`FUN_101fa9d20`, textbox `transport_weight`) shows `ceil(sum/100000)`. Confirmed.
- The writer of `+0x2a0` (how battalions/equipment produce the weight) is **not found**. The stat block merge `1000b7a10` sums it, so it is an aggregated stat. Whether a per-`CDivision` equivalent exists is unknown; these functions take the `CUnit*`.
- Equipment weight (`1011c1510`, `EQUIPMENT_BASE_LEND_LEASE_WEIGHT`) feeds lend-lease/market only, not unit weight.

## 4. Save/load

- Writers are hand-written per class (keyed tokens); readers are `vfn5(obj, reader, token)` switches. **Unknown tokens are skipped with a parse error and the load continues** (`FUN_10280feb0` -> `102c0b240`/`102c0ac90`); whether the error list ever aborts the load is a Hypothesis. Dynamic tokens exist (`FUN_102c01b80`, id = static count + dynamic count + 1; names must be non-empty and not start with `-` or a digit) and round-trip by name in binary mode (tag 0x17).
- **The engine already persists embarked units:** `CStrategicNavy` (`100a41150` writer, `100a41b40` reader) writes one `naval_transport` (0x330a) block per transfer; `CNavalUnitTransfer` writer `1008ae700`, reader `1008ae280` (list `unit` 0x28a3, order: id, target_provinces, province, country, path, convoys, invasion_group, is_returning, force_revalidate_route, unit, combat, spotter, cooldown). On load the reader sets `unit+0x2f0` (the back pointer is not serialized). Units are read before orders/navy; the reader asserts "Units are not created yet" if a handle does not resolve.
- The order persists `transported_member` (0x3352), `all_transported_members` (0x3e90), `invasion_source` (0x3176), `attach` (0x152).
- Ships/fleets: `CShip` writer `1009d6760`, reader `1009d5b80` (definition, organisation, strength, experience, equipment, ship_name, ...). `CTaskForce` writer `100ac22f0` (ship 0x28a0, mission 0x2cba, convoys 0x3062, fuel, ...). `CFleet` writer `100608350`, reader `100608bb0`. **None has a cargo/embark field.**
- Options for a NEW persisted link (transfer <-> task force): (A) hook writer and reader of `CNavalUnitTransfer` or `CTaskForce` and emit a dynamic token (most viable, untested, needs hook relocatability check on `1008ae700`, `1008ae280`, `100ac22f0` and its reader); (B) a side file keyed by save and unit id (lowest risk, fragile); (C) reuse an existing int field (collision risk).

## 5. Existing hooks and plugin state (from the repo, not the engine)

`hooks.tsv` of `amphibious-ops` replaces `0x101236bc0`, `0x100911a90`, `0x101e15430`. See `amphibious-embarkation-plan.md` for the assessment of that prototype.

## 6. Open unknowns (cheapest probes)

1. Province of an embarked unit during a trip (port or sea) and per-tick values: hook `100a3e8b0`, log `unit+0x1f0 -> +0x9c`, `+0xca`.
2. Speed source for the unit at sea: hook `100086420`, log `unit+0x138 -> +0x278`, result, `unit+0x2f0`.
3. Validity rule `FUN_1008af3b0` (what keeps a transfer alive); can a transfer exist with target = current province?
4. Writer of `stat+0x2a0` and whether divisions have an own stat block (log the object type in `101fa9d20`).
5. Teleport safety: `101922c90(unit,0)` then `1019241b0(unit, prov)` on a unit with `+0x2f0 != 0`; check `+0x2f0 == 0` and the convoy reservation released.
6. Identity of unit type `0xd`; `order+0x10` and `transfer+0x80` meaning (log at `100911a90`).
7. Landing penalty gates: `FUN_100106c80`, `FUN_1001079b0` (log `unit+0x2f0` and the amphibious flag at a landing).
8. Cargo loss on ship sinking: only convoy loss `1008b0c70` exists; probe `1025eb010`.
9. Save format (text vs binary), parse-error behaviour with an unknown token, dynamic-token interning on read.
10. Hook relocatability of the writer/reader targets (patcher dry run).

## 7. Run-time results (P0, 2026-11-21, save `AMPH.hoi4`, USA 2000.1.2.8, probe `tools/inject/amph_modules.cc`)

All **Confirmed at run time on one save** (2082 `CShip` objects found by vtable scan; 63 with the carrier hull flag `ship+0x5f2 & 0x40`):

- **Ship -> design:** the map at `ship+0x40` (data `+0x60`, count `+0x6c`, entries 16 bytes `{ptr, amount x1e5}`) has exactly one entry for these ships: `ptr` is the ship's **design object** `D` (shared by all ships of the same class). `D+0x28` is the class name as a `std::string` (`Wasp Class`, `Tarawa Class`, `Iwo Jima Class`, `San Antonio Class`, `Rotterdam Class`, `Nimitz Class`...). `ship+0x88` is NOT the design (it holds a small mask/key, e.g. `0x100004e8c`).
- **Hull id:** `*(D+0x3e0)` is an object whose `std::string` at `+0x10` is the hull id (`helicopter_operator_hull_1`, `helicopter_operator_hull_2`, `carrier_hull_1/2`).
- **Installed modules:** `*(D+0xa8)` is the data pointer of an array of 16-byte entries `{key, ModuleDef*}` (key is the slot id, e.g. `0x7ddd` = the flight deck slot); the module id is the `std::string` at `ModuleDef+0x10` (`module_light_flight_deck_1`, `module_helipads_2`, `module_naval_vls_cells_64`, ...). The array ends with a zero entry; the entry count is the high dword of the qword at `D+0xb0` (capacity is the low dword), matching the observed lists (14 and 11 entries). `D+0x60` is NOT the module list (it holds equipment-upgrade definitions).
- **Real MD designs found:** Wasp (Kearsarge) = `helicopter_operator_hull_2` + `module_light_flight_deck_2` (MPH) + 2x `module_helipads_2` (its ship `carrier_size` stat reads 1.0); Tarawa (Peleliu) = hull_1 + `module_light_flight_deck_1` (ATD) + 2x helipads_1 (carrier_size 0); Iwo Jima (Guam) = hull_1 + deck_1; San Antonio (Green Bay) = hull_2 + deck_1 + 2x helipads_2 + `module_naval_vls_cells_64`; Rotterdam = hull_2 + deck_2. Full carriers use `module_flight_deck_N` (Nimitz: `module_flight_deck_6`, carrier_size 6).
- Consequence: identifying LPD/LHA/LHD by module id is feasible and exact, so no keyword or `lg_attack` heuristics are needed. Reading is done with `mach_vm_read` only; nothing was written to the game.

**Static, not yet run:** the player "move/transport" order is built by `FUN_100b3adc0(cmd[0x50], CUnit*, fromProvId, toProvId, 0, 0)` and submitted with `FUN_10284d480(<command interface from vfn +0x90>, cmd, 0)` (`anon/100b.c` ~36160-36200). That is the engine's command-queue path, the one a multiplayer-safe implementation would use. The queued retry `CPendingTransportUnit::vfn7` (`0x100b5f860`) instead builds the command on the stack, runs `IsValid` and `Execute` directly. Neither was run yet.

**Still open from section 6:** items 1-10 (transfer behaviour at sea, validity rule, teleport safety, save format, hook relocatability). They need a division (`CArmy`) discovery in the injector first (vtable address not yet recorded).

## 8. Run-time results: transfer lifecycle (P0 part 2, 2026-11-21, same save, probes `tools/inject/amph_units.cc`, `amph_transfer.cc`, `amph_exec.cc`, `amph_watch.cc`, `amph_move.cc`)

All **Confirmed at run time** (one save, one division, two trips; game stayed alive; test copy only, save backed up).

- **CArmy vtable = `0x1034ace60`** (derived from the vtable slot of `CArmy__vfn21`; scan found 3145 objects, 146 owned by tag 133). Unit-based offsets verified: `+8` type (0 for divisions), `+0x1e0` owner tag (int), `+0x1f0` province object (`+0x9c` = province id), `+0x2f0` owning transfer pointer, `+0x138 -> +0x2a0` transport weight (x1e5; the sampled divisions weigh 0.10 to 0.44, so one convoy each after `ceil`). Offsets are object-based when the pointer comes from a vtable scan; a handle resolved by `FUN_10280ef30` is `object+0x10`.
- **Country list at `country+0x130` is NOT the transfer list** (its entry had another vtable `0x103521560`). Live transfers have vtable `0x103510980`; the save had none until we created one. The list owner is probably `CStrategicNavy` (it writes the `naval_transport` blocks), not `CCountry`. Not yet located.
- **Creating a transfer with the engine's own command works from the injector (main thread):** `FUN_100b3adc0(cmd[0x50], CUnit*, fromProvId, toProvId, 0, 0)` + `IsValid 0x100b3ae20` (returned 1) + `Execute 0x100b3add0` (the recipe of `CPendingTransportUnit::vfn7`). Result: a `CNavalUnitTransfer` (vtable `0x103510980`) with `+0x50` target = requested destination (865), `+0x54` origin (1562), `+0x58` country 133, `+0x5c` invasion 0, `+0x44` units 1, `+0x90` convoys 1, subscriber reservation 1. The unit got `+0x2f0 = transfer`, `+0x200` a path of province ids (31 entries for the first trip, 51 for the second) and `+0x20c` the count.
- **Movement at sea:** the unit's own province (`+0x1f0`) changes hop by hop through sea provinces (the byte at `province->+0xb8->+0xca` was `0x09` in the port, `0x10` in most sea provinces and `0x00` in some others, so the bit meaning is still unknown), the path count drops by 2 per sampling interval (game at speed ~5), `+0x1f8` holds the previous province, `+0x240` the progress. The unit is therefore **physically in the sea province** while embarked, and the transfer persisted the whole way.
- **Arrival:** relocating the unit with `SetLocation` (vtable slot `0x138`, `0x10008df40`) onto the destination province made the engine's normal arrival logic run on the next tick: `+0x2f0` became 0, path count 0, the transfer disappeared, no crash. So "unit province == transfer target" is the disembark trigger.
- **Relocation while embarked (mid-ocean):** `SetLocation` to a province 3 hops ahead on the path kept the unit in the transfer and the game alive, but the engine then **re-routed**: the path was replaced and the transfer fields changed (`+0x54` origin became the relocation province; `+0x50` target became 13323 although 1158 was requested; cause not verified, probably the revalidate branch `1008af4d0`). A call to `FUN_101923df0(unit, currentProvince)` did not stop the movement in that run (the unit kept hopping), so path control is still not understood.

### Consequences for the design (see `amphibious-embarkation-plan.md`)
1. Embarking with the engine's own command is feasible and safe from the main thread; the container is the existing `CNavalUnitTransfer`.
2. Mirroring a task force position onto embarked units with `SetLocation` is safe per se, but the engine re-routes the transfer after a displacement, so the plugin must also control the routing: candidates are a hook on the route recompute `FUN_1008af4d0` (skip it for bound transfers), setting `+0x5e` force-revalidate to 0 each tick, or keeping the unit's path/target fields consistent. This is the next probe (does a transfer survive a long displacement while `+0x1fc` and `+0x5e` are forced, and what exactly is `+0x1fc`).
3. Disembark in port = relocate the unit onto the port province (the engine removes it from the transfer), or `FUN_1008af080`.
4. Convoy reservation is made by the command; the plugin must release it (request 0) to avoid consuming the country pool for warship-borne troops.
5. Still open: the transfer list owner, `+0x1fc` meaning, behaviour of a transfer with target == current province, the save format questions (section 6 items 9 and 10), cargo loss.

## 9. Run-time results: bound-transfer lab (one automated session, 2026-11-21, `tools/amph_lab.sh`, snippet `tools/inject/amph_lab.cc`, plugin code at the end of `plugins/amphibious-ops/src/amphibious_ops.cc`)

Design under test ("embark = real unit, engine transfer kept, plugin takes over its tick"): hook `FUN_1008afbe0` (per-transfer tick, 2948 bytes) skips the original for transfers in a plugin table and relocates the embarked unit to the province of its task force (`fleet+0x1f0`) with `SetLocation`. Setup: fleet of "USS Bonhomme Richard" (port 1562), 3 divisions embarked with the engine's own transport command (dest. 865), then bound; 1 control division in the same province; time at speed 5 (~8 real minutes, ~17,700 transfer ticks of all countries, 2,061 skipped); the fleet was sent to 865 with the engine's `CNavalMoveCommand`.

**Confirmed at run time (one save):**
1. **Inert bound transfers survive.** With the original tick skipped and the unit path reset (`FUN_101923df0`, path count 1 then 0) the three units stayed in port 1562 with their transfers alive while days passed: the validity function `FUN_1008af3b0` keeps them (no hook needed).
2. **Task force movement can be commanded with the engine's own command:** `FUN_10087a320(cmd[0x80], fleetObject, provinceId, 0, 0)` (constructor; `fleet+0x18` is read as the key), `IsValid 0x10087b520` (returned 1), `Execute 0x10087a8d0`. The fleet sailed 1562 -> 5655 -> 2307 -> 2284 -> 8492 -> 865.
3. **Mirroring works:** at every sample the three bound units were in exactly the fleet's province; 90 relocations, 0 failures, no re-routing (the transfer fields stayed untouched, path count stayed 0), control unit stayed in 1562 with `+0x2f0 = 0`. No crash, no assertion, game alive to the end.
4. **Unbinding at the destination makes the engine finish the job:** after the plugin table was cleared, the next engine tick saw "unit province == transfer target" and removed the units: `+0x2f0` became 0 and `+0x248` became 0, units stayed in port 865.
5. **All 22 candidate hook targets are relocatable** (offline `patch.py plan_window` check): transfer writer `1008ae700` / reader `1008ae280`, `CTaskForce` writer `100ac22f0`, `CShip` writer/reader `1009d6760`/`1009d5b80`, `CFleet` writer/reader `100608350`/`100608bb0`, command submit `10284d480`, `1008af4d0`, `100a3e8b0`, `101929270`, `100a48ef0`, `1008af080`, `1008aec00`, `101923df0`, `100911a90`, `101236bc0`, `100948350`, the unit mover `1019231c0`, both command `IsValid`s. (Save persistence by hooking the writer/reader pairs is therefore technically open; not yet tried.)
6. A call of the console handler `ConsoleCmd_goto_province` from the injector with hand-built arguments **crashed the game** (SIGSEGV at `0x100162858`); the camera is moved instead by the virtual call `(*0x10372be80)->vfn[0x1d8/8](controller, provinceId)` after the province count check (`gamestate+0x284`), which worked.

**Observed, not explained (important for gameplay):** compared with the control division, the embarked unit's object changed these words: `+0x450` 10.3 -> 4.0 (x1e5), `+0x498` 1.0 -> 0.30 (x1e5) already while parked in port after embarking, `+0x1e8` cleared, several date-like fields (`+0x30/+0x38/+0x50/+0x78/+0x88`, value `0x3913` rising by one per day, zeroed while the fleet was under way). The control showed only the normal daily change (`+0xe0`, `+0x368`, `+0x420`). Candidates are organisation/strength/supply of the embarked unit; the fields are not yet identified, so whether embarking costs organisation or supply is **unknown**.

**Screenshots (`build/shots/`):** news popups covered most views and the fleet had moved on by the time the camera arrived, so the marker layout is not settled. One shot (Norfolk, 865) shows land-style unit counters ("2") standing in the sea next to the coast, so the map does draw land counters in sea provinces; adjacency to the naval marker is unverified.

### Next battery (to run in one session)
Pause before every shot and close popups; identify `+0x450/+0x498` (compare with the unit panel values and with the save writer order); which commands the engine already refuses for a bound unit (IsValid of transport/move/reinforce/template/army-group commands, where the constructors are known); behaviour of the bound unit under naval combat and air attack at sea; supply and organisation of an embarked unit over 30 days against a control; a save and reload with bound units (needs the writer/reader hooks); embark more units into one transfer (`1008b10a0`); launching the engine's invasion pipeline from a bound unit.

## 10. Run-time results: lab 2 (2026-11-21, `tools/amph_lab2.sh`; funnel hook `amph_submit` on `FUN_10284d480`)

Confirmed at run time (one save). Lesson first: the session loaded the last autosave of the previous lab (fleet already elsewhere) until `continue_game.json` was restored from the backup; both lab scripts now restore it before and after. The `Escape` key opens the in-game menu and pauses the game: the ten sailing samples after the first shot did not advance; do not use it to close popups.

1. **Embarking does not cost organisation by itself:** organisation, strength, experience and supply read before and after `Execute` of the transport command (with and without the path reset) are identical.
2. **A unit with `+0x2f0 != 0` loses organisation once and then does not regenerate:** the three embarked units and the control that was sent by sea went from 36.96 to 19.515 in the first ~3 game days; the bound, inert units stayed at 19.515 and at supply ratio 97.95 for the whole run, while a unit that had landed regenerated (31.5 -> 53.5, supply ratio 97.95 -> 112.05). Strength and experience did not change. This is the engine's rule for units in a naval transfer, not something the plugin does (the plugin skips only the transfer tick); the earlier 97 -> 29 observation (lab 1) fits the same rule with another starting value. Whether to keep, scale or counter this penalty is a design decision.
3. **Mirroring confirmed a second time:** 38 relocations, 0 failures; the two bound, inert units stood in the fleet's province at every sample (5655, 2307, 2284, 5633).
4. **The engine lets the player redirect an embarked unit:** a transport command submitted through the funnel for a bound unit (block mode 0 effect, because the reference was not recognised, see 6) gave the unit a new transfer (pointer changed), a 31-hop path, and it sailed away on its own and landed at 865; the unbound control behaved the same. So a lock is required for movement orders.
5. **The funnel hook works and sees the engine's own commands:** with a bound unit present it flagged and dropped (block mode 1) four commands that reference bound units: `order_unassign_command` (token `0x304d`, three times) and `set_supply_truck_buffer_ratio_command` (token `0x4ce9`), issued by the game itself for the bound units. A block rule therefore needs an allow-list of tokens the engine needs for housekeeping (`0x304d`, `0x4ce9`, probably rename/name commands) and must be tested for side effects (the unassign command may be what the engine uses when a unit joins a transfer).
6. **Detection gap:** my synthetic `CTransportUnitCommand` for a bound unit was not recognised as referencing it (no log entry, not dropped): the scan compares 8-byte keys at 8-byte alignment but `CUnitNavalMoveAction` sits at `cmd+0x28` and keeps its unit ref at `+0xc` (`cmd+0x34`, only 4-byte aligned). The scan must step by 4 bytes.
7. Screenshots after the first shot are not usable (Escape menu), no conclusion on marker layout yet.

### Next
Fix the 4-byte scan; allow-list `0x304d`/`0x4ce9`; re-run the movement-block test; decide the organisation rule (find the writer of `+0x420` for units in a transfer, then either keep, or compensate in the plugin tick); screenshots with the game paused and no Escape (close popups by clicking their buttons, or accept them with the keyboard Return); the sidecar/hook persistence test; multi-unit transfer.

## 11. Run-time results: lab 3 and lab 4 (2026-11-21; `tools/amph_lab3.sh` two sessions, `tools/amph_lab4.sh`; plugin `amphibious-ops` bound-transfer block)

Confirmed at run time (one save, one fleet):

1. **Movement lock works.** With the funnel hook in block mode, a `transport_order` command (token `0x34dd`) for a bound unit was dropped (funnel returned 0, the unit kept its transfer); the same command for the unbound control unit passed (funnel returned a command id, the unit got a transfer). The 4-byte scan fixed the detection gap of lab 2. Allow-list in use: `0x304d` (`order_unassign_command`), `0x4ce9` (`set_supply_truck_buffer_ratio_command`). Other command tokens still need to be reviewed one by one before the lock is declared complete (reinforcement, template change, army group assignment were not exercised).
2. **The engine lowers the organisation of a unit inside a transfer every hour** (about 12 % of max organisation per hit, so 43.5 -> 29.2, 33.5 -> 19.0) and does not let it regenerate. The plugin restores the banked value on every transfer tick (about 3,000 restores in one session), but the engine hits again later in the same hour, so a sampled value flickers between the banked value and the banked value minus the hit. The banked value is what counts: **owner rule "c" implemented**. `mk_amph_disembark(unit, 0)` (port) sets the organisation to the banked value, `mk_amph_disembark(unit, 1)` (beach) sets it to the banked value times `mk_amph_landing_org_factor` (50 %); verified: port 19.024 -> 33.512 (banked), beach 24.900 -> 20.617 (41.234 x 0.5). Afterwards the units regenerate normally (to 60 and 59 within ~25 s of game time at speed 5).
3. **Disembark must let the engine finish it:** unbinding a unit whose transfer target is another port makes the engine resume the original trip (lab 4, first run). The plugin now writes the unit's province id into the transfer target (`+0x50`) before unbinding, so the engine's own arrival test removes the unit from the transfer on the next tick; verified: both disembarked units ended with `+0x2f0 = 0` in port 1562 and stayed there.
4. **Persistence across an autosave reload works (sidecar):** the engine kept the transfer and the unit through the autosave (2000.3.1) and a fresh process; the sidecar file (`~/Documents/Paradox Interactive/Hearts of Iron IV/amph_bound.txt`, one line per bound unit: unit key, fleet key, banked organisation) was read once at the first transfer tick, the unit was bound again after validating that it is in a transfer and in the same province as its fleet, and it followed the fleet again (provinces 2500, 2331, 2553, 1562; 30 relocations, 0 failures). Limits: the sidecar is not tied to a particular save (loading an older save with the same unit ids and an inconsistent state is only guarded by the province check), and it is written only when the table changes.
5. Task force sailing, mirroring (90 relocations, 0 failures) and arrival repeated cleanly in lab 3.
6. **Screenshots still undecided:** a news popup was open in the sampled shot (Return did not close it) and the view showed the naval theatre panel; no marker conclusion. Popups need to be dismissed by clicking their buttons, or suppressed.

Open: other command tokens for the lock; screenshots; combat/air attack on embarked units; several units in one transfer; the invasion pipeline from a bound unit (landing hop, penalties); capacity from real modules (design of ship -> lift in weight) and the embark/disembark orders as real player actions (UI); AI use.

## 12. Player flow through the UI (2026-11-21 evening)

Facts found while building the flow (run-time, one save):
- Player divisions: `country+0x250` (data) / `+0x25c` (count) = pointers to all `CArmy` objects (no memory scan needed). Fleets: `country+0x238` / `+0x244` = pointers to `CFleet` objects; each lists its task forces at `fleet+0xb0` (data) / `+0xbc` (count) (pointers to `CTaskForce`, vtable `0x10351fc48`, `+8` type 1, province `+0x1f0`, ships `+0x340` data / `+0x34c` count).
- Selection: `*(0x10372be88)+0x500` (count `+0x40`, head `+0x30`, node[0] = object, node[2] = next); objects are divisions (`+8` type 0) or task forces (type 1); `FUN_1009cd110(selection, object)` adds one. The engine does not keep a land unit and a task force selected at the same time (selecting one clears the other), so the plugin remembers the divisions of the last selection (`mk_amph_poll`, called every frame from the missile-system idle hook).
- Province type byte `province->+0xb8->+0xca`: bit 0 = land (port 0x09, sea 0x10 or 0x00); `province+0x188` = owner tag. `FUN_101280470(province)` is true for sea provinces too, so it is not a port test on its own.
- Task force header GUI: `ui_tf_ctor` window `a`, container `a+0x26f0`, `bind_button(cont, a, name, handler)`; handler argument = the header window, task force key at `a+0x18` (resolve with `FUN_10280ef30`, object = result - 0x10). Buttons `mk_amph_embark` / `mk_amph_disembark` are defined in `md-expansion/interface/naviesview.gui` (sprite `GFX_button_123x34`, x 170 / 296, y 76) and shown only for task forces with lift / with embarked divisions.
- Verified through real clicks by the UI driver: Embark button -> "Embarked 3 of 3 division(s)", then Land button -> "Disembarked 3 of 3 division(s)" (San Diego port). Lift read from modules: task forces of the save report 8.40, 10.10, 5.45, 3.20, 1.50 and 1.00.
- Plugin dylibs do not export symbols globally: the missile-system plugin finds `amphibious_ops.dylib` by path with `RTLD_NOLOAD` (`plugins/missile-system/src/amph_bridge.h`).
- A call of the console handler `goto_province` from the injector crashed the game; the camera is moved through `(*0x10372be88)->vfn[0x1d8/8](controller, provinceId)`.
- Beach landing (`mk_land`) is an instant `SetLocation` followed by the engine's own arrival test; it was exercised in a lab (8 divisions placed in port province 865 from a task force at sea) but not against enemy territory.
- The game loaded `md_expansion.mod` from an old copy (`/Volumes/Secundario/caue/Workspace/md-expansion`); the mod file now points to `/Users/caue/Workspace/md-expansion` (backup: `~/Documents/hoi4-save-backups/md_expansion.mod.bak-20261121`).

## 13. Map counters of embarked divisions: static research (2026-11-22, nothing run; Confirmed = read in code, Inferred/Unknown = needs a probe)

Owner test findings that triggered it: embarked division counters vanish in port, overlap the ship counter at sea, and lag behind the ship while sailing (even with the task-force hop/progress copied into the unit).

- **Hidden in port (Confirmed):** `FUN_101b54000` (101b.c ~47410-47425) makes no counter for an army unit with `unit+0x2f0 != 0` unless the province byte (`prov+0xb8 -> +0xca`) has bit0 (land) clear. The unit stays in the province unit lists (`FUN_10127fea0` / `FUN_101280490`, lists at prov +0xe0 all, +0x110 army, +0xf8 navy); only the counter is refused. Cheap fix candidate: wrap `FUN_101b54000` (and `FUN_101b55380`), zero `+0x2f0` of bound units around the original, restore after (thread to be checked).
- **Bucket names (Confirmed, name table 0x102ffb838):** 0 Standstill, 1-8 Moving 0-7, 9 Attacking, 10 Defending, 11-18 Disembark 0-7, 19 (0x13) "Ship in port", 20 (0x14) "Ship in port moving", 21-37 same suffixed RG (railway gun), 38 Victory point. Bucket 0x13 never gets a stack icon (`FUN_101b55380` skips it).
- **Counter classes (Confirmed):** the counter item is `CUnitCounterItem` (ctor `FUN_1019d9e50`, refresh `FUN_1019e0d30` -> navy `FUN_1019e2070` / army `FUN_1019e2790`, tooltip `0x1019dc910`); `CUnitsStackMapIcon` is the container (`units_box` gridbox). GUI skins `unit_counter` (76x24) and `unit_counter_navy` (66x33) in `interface/mapicons.gui`; the submod can ship a full override copy (MD's copy differs from the base game only in one font name).
- **Position (Confirmed):** an icon's world position comes from its FIRST unit (`FUN_1019e6830`): navy icon in a land province = port building position (`FUN_1019a7200`); a unit with a movement-visual object `M = unit+0x290` uses M's own interpolated polyline point (`M+0x40/+0x48`), not the game-state progress. Polyline point per province = `ProvGfx+0x10a8 + slot*12`, slot by unit type (navy in port 0x13, others 0). So the task-force hop/progress copy cannot place the division's counter; M resets when its province list differs from the unit path (rewriting path count each tick probably resets it).
- **Layout inside units_box (Confirmed/Inferred):** every item x = 0, y = cumulative height including the item itself, so a 24 px army item after a 33 px navy item overlaps by 9 px; relayout runs only when the item count changes (`FUN_1019e5fe0`).
- **Options derived:** B-1 hook `FUN_101b537d0` so a bound unit at sea returns the task force's bucket (same icon), then post-hook `FUN_1019e5fe0` to move the army item beside the navy item; B-2 keep a separate icon and override the icon world position (`vtable+0x28`, `FUN_1019e6830`) and screen offset (`vtable+0x90`, `FUN_1019e6590`) to the task force's. Option C: tooltip hook `0x1019dc910` (same recipe as `ui_tf_tooltip`; append at `tooltip_obj+0`, second string at `+0x18`), extra text/icon on `unit_counter_navy` via submod `mapicons.gui` (children bound in ctor post-hook, updated in the refresh post-hook), fixed rows in the task-force panel entry (no reusable list exists; click-select = clear `FUN_1006bd0e0` + select `FUN_1006bce50`).
- **Unknown (need one batch probe):** real bucket per state, whether the first unit of a shared icon is the ship, anchor semantics of icon offsets, whether M resets each tick, tooltip string offset visible on hover, division-name accessor, thread of `FUN_101b54000`.

## 14. Embarked divisions on the map: what was built and learned (2026-11-22; run-time results from the plugin, the lab scripts and window captures)

Design in game: the naval counter of a task force shows one "chip" per embarked division (child widgets `mk_amph_b1..12` button + `mk_amph_t1..12` text, added to `unit_counter_navy` in the submod copy of `interface/mapicons.gui`, two columns of six at x=84 and x=156). The division's own counter is hidden (bucket override, see below). Confirmed working: at sea, in port (naval view), chips follow the ship, text shows the division organisation, the engine's own division tooltip is shown when the mouse is over a chip, a click selects the division.

### Counter classes and objects (Confirmed unless marked)
- `CUnitCounterItem` (vtable 0x1035e24e0; ctor `FUN_1019d9e50`, binding `FUN_1019dacb0`): `item+0x180` kind (0 army skin `unit_counter`, 1 navy skin `unit_counter_navy`, 2 railway gun), `item+0x28` = the gui window every child is looked up in (`vfn +0x88` button, `+0x98` textbox, `+0xa8` icon, `find(window, name, len, flag)`; a missing name returns one shared dummy widget, so "real" = differs from the dummy returned for a nonsense name), unit key list at `+0x38` with count `+0x44` (task force keys for kind 1).
- Items are pooled (`FUN_101b1b680` takes from a free list, so the constructor runs rarely) and only refreshed (`FUN_1019e0d30`) when something changes. A unit key enters an item through `FUN_1019db4f0(item, &key)`; that call is a reliable place to learn every item. An embark in port changes nothing the engine watches, so a refresh hook alone never fires for it; the plugin re-applies the chips about 4 times a second from the idle poll.
- `CNavalMissionUnitItem` (vtable 0x1035e0948, ctor `FUN_1019c2470`, binding `FUN_1019c2f60`) also uses the `unit_counter_navy` skin: window at `item+0x970`, key list at `+0x30`, count `+0x3c`. The naval base map icon (`naval_base_mapicon`, vtable 0x1035df0a8) keeps its ship rows in a gridbox (`box_ships`) of such items. Which class draws the LHA row in port was not pinned down (the capture shows the chips there with both classes handled).
- `FUN_101b55380` never makes a stack icon for bucket 0x13 ("Ship in port"); embarked divisions are hidden by returning 0x13 from the bucket function (`FUN_101b537d0`, hook `amph_bucket`, `mk_amph_bucket_slot = 19`).
- Counters exist only for stacks that are on screen and in the matching map view: with divisions selected the map is in army view (flags with numbers only); the naval counters need the task force selected (naval view). Off-screen stacks fall back to empty pooled items.

### Widget flags and sprites
- Widget flag byte `+0x65`: bit 0x08 = shown, 0x10 = hidden by code. The engine's own pattern (used in `FUN_1019e0d30`): hide = `vfn +0x80` then `|= 0x10`; show = `&= ~0x10` then `vfn +0x78`. Setting bit 0x08 by hand made no difference.
- Swapping a button sprite (`vfn +0x2e0`) does not resize the button. A 1x1 "off" sprite made the chips invisible but they stayed 1x1 when switched on. A full-size transparent sprite blocked map clicks. Keep the real sprite and hide with the flag.
- Chips placed at x=68 were drawn under the other counters of a port stack (later items in the gridbox are drawn on top); at x>=84 they are visible.
- Chip position and visibility come from the item, so they follow the ship and the engine's own movement visual; the earlier attempts to mirror task force hop/progress into the division to move its own counter (`amph_mirror_motion`) only matter for the unit's logical position.

### Tooltip and click
- The tooltip handler (0x1019dc910, `(item, hovered, tooltip_obj)`) receives the chip button as `hovered`. The native division tooltip is produced by swapping `item+0x180` (to 0), `+0x30` (key), `+0x38`/`+0x44` (one-entry list) around the original call and restoring them afterwards.
- Click: a click signal on the button's listener list (`btn+0x70`, constructor `0x101e1b900`, same recipe as the missile plugin's `bind_button_plain`); the handler gets the item and selects the division with `FUN_1006bd0e0` + `FUN_1006bce50`.

### Process lessons that cost the most time
- A hook added to `hooks.tsv` is only active after `./hoi4nf build` (the patched binary). `install` alone compiles the plugin but loads it with the old hook list; check that `modkit.log` shows `hook <name> -> plugin ...` and the expected hook count before testing.
- Check `modkit.log` for the plugin line (`1 dylib(s)`) before asking anyone to look at the screen; a failed install chain once started the game without the plugin.
- Scanning the process memory for a vtable takes about 5.5 s; never run it per frame or on a timer (it froze the game). It is only for one-shot diagnostics (`mk_amph_chip_dump`, flow command `chipdump`).
- Never call a virtual function on guessed offsets of a game object (a crash came from probing `item+0x40..0x80`); use the offsets proven in the constructor binding.
- Test without touching the owner's mouse: no UI driver, no `front`, no scroll. `tools/amph_lab11.sh` uses only the flow injector (`sel`, `embark`, `seltf`, `cam`, `chipdump`), the log and `screencapture -l <window id>` (window id from a small Swift program using `CGWindowListCopyWindowInfo`; the game window is the largest on-screen window of owner `hoi4`).
- The test save loads paused at 2 Jan 2000 08:00; in the lab the game must stay paused or the task force sails off.

## 15. Organisation of embarked divisions (2026-11-22)
- Cause of the flickering organisation bar (Confirmed by a run: restores needed 0 over 2200 frames after the fix): the engine's hourly organisation update `FUN_100080bd0(unit)` (`unit+0x420` = org, vfn `+0x180` = max org) clamps org to `STRATEGIC_REDEPLOY_ORG_RATIO` x max org (define at global 0x103727988, 0.3 in MD) for a unit in a non-invasion naval transfer (`unit+0x2f0 != 0` and `transfer+0x5c == 0`; `transfer+0x5c` is the invasion flag, 0 for ordinary transfers). `FUN_100076380(out, unit)` builds the organisation tooltip ("MOVING_NAVAL_TRANSFER_ORG") from the same condition.
- Fix: hooks `amph_org_update` (0x100080bd0) and `amph_org_tooltip` (0x100076380) set `transfer+0x5c = 1` for a bound unit only while the original runs. Org regenerates and is never clamped; the plugin still writes the held value back every frame if org ever falls below it.
- Debugging lesson: sampling from the idle hook cannot see what the UI sees (the sample comes after the plugin's own repair). Find the writer in the code (defines text, `STRATEGIC_REDEPLOY_ORG_RATIO` is read at 0x1000764ac, 0x100080c72, 0x101fb8701) instead of scanning memory. `lldb` can attach to the game (Python API, `lldb -P`), but a batch run that stops on the first watchpoint hit freezes the game (state `TX`, needs `pkill debugserver` then `kill -CONT`).
- Also done: the chip now shows one entry per counter ("N div  org X") with a group tooltip written into the tooltip string; tooltips of `CNavalMissionUnitItem` children must be registered per widget (`vfn +0x240` with `item+0x18`); colour markup must come from localisation keys (`MK_AMPH_Y` / `MK_AMPH_E`) read through `FUN_10281c840`, a literal UTF-8 section sign is shown as text.

## 16. Embark mode: highlight and dimming (2026-11-22)
- Eligible counter = a division of the player standing in the port of the chosen task force, not embarked (`unit+0x1e0` owner, `unit+0x2f0 == 0`, `unit+0x1f0 == port province`); a counter with several divisions is eligible if any is. Everything else is dimmed. The tooltip of an army counter gets a green "Can be embarked" or a red "Cannot be embarked: only divisions standing in this task force's port can" line (colour keys `MK_AMPH_G` / `MK_AMPH_R` / `MK_AMPH_E` in the submod localisation).
- Colour of a gui element: virtual call `+0xf8(widget, CColor*)` with `CColor` = vtable `0x1036b4910` + floats r g b a at `+0x10..+0x1c`. Works on icons and on buttons. **On the counter window (`vtable 0x1036bb808`) slot `+0xf8` is another function (it adds a child): calling it as SetColor crashed the game.** The colour of a button is stored at `widget+0x200..0x20c` (r g b a) for `count_bg`. Text widgets ignore it (their numbers are hidden instead). The engine repaints the colours of a counter when it refreshes it, so the opacity is re-applied after every refresh and every 0.2 s.
- The `count_bg` of a naval row did not become transparent with alpha 0.08, so for dimmed counters it is hidden together with the group marker (the coloured strip at the right edge), `air_base_icon`, `mission_type`, `pride_of_the_fleet_icon`, `capital_ship`.
- The army counters are drawn faded by the naval map view (map mode 2, task force selected). The fade is not in the widgets (no alpha field below 1 on the eligible counters except the designed 0.5 of flag / overlay / selected frame at `+0x2c4`). Fix: the embark mode switches the map to mode 0 (army view): `OnMapModeChange(GetInstance(), 0, 0)` with `GetInstance = 0x10081aac0`, `OnMapModeChange = 0x10081a1c0`; the current mode is `*(*(instance+8))` (0 army, 1 air, 2 naval, 3 another list). The switch clears the selection, so the mode waits for divisions to be selected and ends when a task force is selected again.
- Item registry: `FUN_1019db4f0(item, &key)` is called for every counter item (about 300 live items, over 1000 stale ones in the pool that never leave the registry): only items with a non-empty unit list are processed, validated by vtable before each use.
