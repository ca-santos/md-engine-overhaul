# Amphibious task force: carrier and helicopter-ship air wings attached to the task force army (static research, 2026-11-23)

Method: static reading only (no game run, no code edits). Sources: decompiled pseudo-C in `re-lab/out/src/{class,anon}` (a hint only), `docs/amphibious-army-link-research.md` section 3, `docs/amphibious-engine-notes.md` section 21, `plugins/missile-system/src/{phase13_wings.cc,mk_magazine.h,phase10_launcher_capacity.cc}`, `docs/missile-*.md`, `plugins/amphibious-ops/src/amphibious_ops.cc` (`amph_army_sync`).
Labels: **Confirmed** = I read the code (function address given); **Confirmed-runtime** = already observed in game by the missile plugin per its own comments and docs (I did not re-run it); **Inferred**; **Not found**.
All addresses are image offsets (add `mk_slide()`).

## 1. Link between air wings and ships / carriers / task forces

### 1.1 The chain (there is no direct wing -> task force field)

```
task force (CFleet)  --fleet+0x340 array, +0x34c count-->  CShip*        (Confirmed-runtime: amphibious_ops.cc analyze_fleet; CFleet.c not re-read)
CShip  --ship+0x6f0-->  CFleet                                           (Confirmed-runtime: engine-facts.md, mk_magazine.h)
CShip  --ship+0x6f8-->  CAirBase   (ship's own hangar/launcher base)     (Confirmed-runtime; IsCarrier FUN_1009d7ba0 + is_carrier hook assume it exists)
CAirBase --base+0x60 key--> CShip  (verified by "ship+0x6f8 == base")    (Confirmed-runtime: mag::ship_of_base)
CAirBase --base+0x30 slots array (count +0x3c), indexed by FUN_1012781e0(&countryTag)--> slot = CCountryAirContainer (vtable 0x10351a5e8)
slot --+0xb8 data / +0xc4 count--> CAirWingPool* (vtable 0x1034ac6c0)
pool --+0x28 data / +0x34 count--> CAirWing* (vtable 0x1034ac5f8)
```

- `FUN_1009ea270(base, &countryKey)` (Confirmed, 1009.c) returns `slot + 0xb8` (the pool vector) for a country and asserts `HasAccess(Tag)` (slot non-null and index < `base+0x3c`) in debug builds. The slot index is `FUN_1012781e0(&tag)` (tag 0 -> index 0). `FUN_1009ed2f0(base, &tag)` (Confirmed) creates the slot (`operator new(0xf8)`, owner tag at slot+0xb0, appended to a list at base+0x48/+0x54).
- A slot exists per country that has wings on that base (allied wings can be hosted). So "wings that belong to the ship" must be filtered by the player's country slot. The missile code `mag::base_wings` walks ALL slots (fine for missiles, not fine here). Pool owner: `CAirWingPool` writer (`100058a70`, Confirmed) saves the country from `*(pool+0x20)+8`, the base key from `pool+0x14`, and the wings from `pool+0x28/+0x34`.
- Country-level lists (Confirmed, `FUN_1009ec880` 1009.c plus `FUN_1012553d0` use in mk_magazine.h): the country air container `FUN_1012553d0(country)` holds the **hangar bases list at +0x10 (data), +0x18 (cap), +0x1c (count)** and the launcher bases list at +0x28 (count at +0x28+0xc). `FUN_1009ec880(container, base)` is the add-to-hangar-list routine (also creates the slot for the base's country at base+0x90 key). Ship bases have `base+0x68 == 0` (land bases have a province pointer there). Not needed for the sync (we start from the task force), useful as a cross-check.

### 1.2 Wing side (wing -> ship)

- **Confirmed (code):** the wing keeps a ref key to its current base at `wing+0x40` (`int` pair `+0x40/+0x44`; resolved with `FUN_10280ef30`, then `___dynamic_cast` to typeinfo `0x10351a830`, which `CAirWingPool` (`100058b00`) and `CDeployAirWingCommand` also use for "AirBase", cast target = CAirBase is **Inferred** from those uses). Evidence: wing destructor `100049f00` (CAirWing.c) resolves `wing+0x40` and calls `FUN_1009ed2a0(base, wing)` to remove the wing from the base; the wing save writer `1000533d0` (vfn7) resolves `wing+0x40` to the base and writes either `transferring_to_carrier` (0x3094) = **key of the ship at `base+0x60`** when `base+0x68 == 0` (ship base), or `0x2fd9` = province id (`*(base+0x68)+0x40`) for a land base. So the save-game itself encodes "wing is based on ship X" through the base. The token name `transferring_to_carrier` is a misnomer for a settled wing (Inferred): the writer emits it for any wing whose base is a ship base.
- **Confirmed-runtime (missile plugin phase13, per its own comment, "found by the reverse-reference scan"):** wing+0x78 holds the CAirBase key (qword equal to `base+8`) and wing+0x80 the CCountryAirContainer pointer. NOTE conflict: the save writer writes `wing+0x78` as a 4-byte int under token 0x283c (unknown meaning), and `+0x40` as the ref key. The two fields can both be right (+0x40 = resolved ref key, +0x78 = cached copy); the code reading says +0x40. **Probe needed** (section 4, P1) to dump both and compare with `base+8`. The sync below does not depend on either: it goes base -> slot -> pool -> wing (the path the missile plugin has run for weeks), and uses the wing -> base key only for a sanity check.
- `FUN_1009ed2a0(base, wing)` (Confirmed) removes, from a flat array at `base+0x18` (count `base+0x24`), the entry whose `+0x18/+0x1c` key equals the wing key (swap with last). So the base has an additional per-base wing list besides the slot pools. Its content type is **Inferred** (CAirWing*, because entries are compared with the wing's own `+0x18` key, the same key phase13 logs as the wing key). Not used by anything in the plugin; P1 dumps it.
- Wing owner country: `*(int*)(wing+0x95c)` if >= 1, else `*(int*)( *(wing+0x30) + 0x40 ) + 0x90` (Confirmed, destructor 100049f00: `FUN_101277c20` with that expression). Use it to confirm the wing belongs to the player (allied wings on the carrier).
- Wing type/definition: `wing+0x30` -> object whose `+0x20` -> `+0x570` is the type bit mask used by attach eligibility (section 2). Training flag: `wing+0x99 & 8`. Count of aircraft: `wing+0x74`; equipment map `wing+0x1c8` (data +0x20, count +0x2c).

### 1.3 Is there a per-ship or per-task-force list?

- **Per ship: yes**, nested as above (ship -> base -> slot[country] -> pools -> wings). The missile plugin already walks it (`mag::ship_wings` / `mag::base_wings`, phase13 `P13 Q` logs; it reads only vector +0x28 of the pool; the pool object logged by phase13 as having 5 vectors at +0x28,+0x78,+0xc8,+0x118,+0x168 is Confirmed-runtime for the layout, but the save writer only serialises +0x28, so the other four vectors are probably runtime sub-lists, content **Not found**; carrier wings may live in them. P2 must dump all five).
- **Per task force: no.** No field of CFleet or of any task-force UI class holds wings (**Not found**; the carrier air wing composition UI classes `CCarrierAirWingCompositionWindow/Entry` and `CShipStatsViewAirWingEntry` are per ship). A task force's wings = union over `fleet+0x340[i]` of the ship's wings. Enumerating this is cheap: one task force has tens of ships; no whole-country scan is needed (the existing 2250-ship scan cost 2.6 ms after the PtrArr optimisation, but starting from the fleet avoids it entirely).
- Hangar capacity: `CAirBase+0x78` = capacity (engine-facts), kind `+0x7c` (0 hangar, 1 launcher, 2 gun). The "aircraft spots" of a helicopter operator come from the stat `carrier_size` (index 72, `ship+0x348`) of the modules (`module_light_flight_deck_*`, `module_helipads_*`): engine-notes section 5 records the Wasp with `carrier_size` 1.0 and a real hangar. `real_carrier(ship)` in phase10 (`ship+0x5f2 & 0x40` hull flag, or `ship+0x348 > 0`) and `IsCarrier` `FUN_1009d7ba0` (Confirmed: `ship+0x5f2 & 0x40`, or equipment-type tests `FUN_1011e1480(ship+0x40, 0x400000)` / `0x2000000000`, and `ship+0x5f4 & 0x20` launcher flag) decide whether a ship is treated as a carrier. The mapping `carrier_size` -> `base+0x78` capacity function was not read (Not found; irrelevant for the sync).
- "Stationed in a naval region vs on a carrier": a wing based on a ship has base = ship base (`base+0x68 == 0`); a wing based on land has `base+0x68 = province`. The wing's mission area (`wing+0x88 + 0x30` strategic region, `region_to_assign` 0x393c) is separate from the base. The writer emits a different token for each case (0x3094 vs 0x2fd9), Confirmed.
- **Do the MD helicopters sit in `CAirWing`s at all?** Not verified. In the game folder `common/units/equipment/helicopter.txt` the archetype `helicopter_equipment` has `type = { infantry motorized support }` and `interface_category_land` (land company equipment, not an air wing); the `helicopter_operator_hull_*` and `module_light_flight_deck_*` definitions are **not** in this folder's `common/` (MD content, Not found here). Whether MD helicopter-ship "aircraft spots" hold real `CAirWing`s (carrier-capable plane airframes, e.g. `cv_*` types) or are only a stat, needs P2 on a Wasp/Tarawa task force. If a ship has `carrier_size > 0` and the player assigned carrier planes, they are plain CAirWing objects in the slot pools. If there are none, the sync has nothing to attach (it must tolerate that).

## 2. Eligibility for attach (`FUN_1009654a0(group, wing) == 4`) and what an attached wing does

### 2.1 The exact test (Confirmed, 1009.c `1009654a0` and 1000.c `100050120`)

`FUN_1009654a0(group, wing)`:
1. `group+0x39 != 0` (army group, `CArmyGroup`-style) -> returns 3. The task force army is a plain `COrdersGroup` (`+0x39 == 0`, vtable `0x1035174a0`), so this passes.
2. else `s = FUN_100050120(wing)`; `s != 4` -> returns `s`.
3. else scans `group+0x70` (count `+0x7c`) and returns 0 if the wing is already in this group, otherwise 4.

`FUN_100050120(wing)` (the note in the previous doc said "(wing)", and the call passes a second argument that is unused): `wing+0x99 & 8` (training) -> 2; else `(*(uint*)(*(*(wing+0x30)+0x20)+0x570) & 0x20a000) == 0` -> 4, else 1 (wrong type). That is all: **no coverage-flag, country, base-kind or ship/carrier test**. A wing that sits on a carrier is not excluded by anything in these two functions. Any wing whose type mask hits `0x20a000` (bits 0x2000, 0x8000, 0x200000) is excluded.
- Which game types own those bits: **Not found** (the type-bit registry was not located). Hints: the UI "can attach" tooltip test in `CAttachedWingsTypeItem` (`10228b810` with helper `100041ac0`) uses mask `0x4207` (bits 0x1, 0x2, 0x4, 0x200, 0x4000) for the "ATTACH_AIR_WING_DESC" vs "CANNOT_ATTACH" choice; the error strings `WING_CAN_NOT_ATTACH_ALREADY / WRONG_TYPE / TRAINING / ARMY_GROUP` map to the four codes. So CAS/tactical/fighter-like classes are attachable and (Inferred) strategic bomber, transport, naval-class or missile classes are the excluded `0x20a000` ones. Missile wings (types `missile`, `guided_missile`...) are not attachable if their mask bit is in the excluded set (unknown); ships' missile wings are not wanted anyway.
- Cross-check with the commands: `CAttachAirWingToArmyCommand` Execute `100a28dc0` runs the same `1009654a0 == 4` then `100965550`; IsValid `100a28e70` requires the group to be a `COrdersGroup` (typeinfo 0x103517630) and at least one wing with status 4; neither tests the wing's owner or base. Owner/theatre validity is therefore the plugin's duty (the funnel normally guards it).
- Debug-build asserts in `100965550` (Confirmed): only when `group+0x39 == 0` and status 0 or (status 4 and already in the list) it fires `GetAttachWingStatus( pAirWing )`. So always call `1009654a0` first and call `100965550` only for result 4.
- A wing that is already attached to ANOTHER group returns 4 (the list check is only on this group), and `100965550` first calls `FUN_10004a310(wing)` which detaches it from the old group (Confirmed). So re-attaching moves the wing.

### 2.2 What an attached wing does

- **Confirmed:** only the attach-status/UI paths and the mission target evaluation read the link. `FUN_100029990` (1000.c, 1789 bytes, mission data in `param_1`, wing at `param_1+0x28`): it collects combats from the province lists (`province+0x170` count `+0x17c`, kind test `vfn+0x78 == 1`, a combat filter `FUN_1001036d0`) and, when `FUN_100050110(wing)` (= `wing+0x950`) is non-null, keeps a land combat only if one of the units on either side (`plVar4[5]` / `plVar4[6]`, vector via `FUN_1000ff750`, unit `+0xc0` = unit's group) belongs to the attached group; others are skipped. The list `local_78` (param_2) receives candidates with a score (`FUN_1000393e0`). The second loop at the end (province list `+0x110/+0x11c` with a random weight gate `local_c8`) handles other target objects (`FUN_101923d50`, `FUN_10002a0c0`) without the group filter.
- **Interpretation (Inferred):** an attached wing's ground-support-style mission picks only combats that involve the army's units (CAS "support the army"), instead of any combat in its area. For a carrier wing that means: it will not fly CAS missions for combats of other armies; also nothing is forced (no mission is created by attaching).
- Other readers (UI only, not decoded line by line): `101a03600` / `101c02ad0` show the attached army and jump the camera; the army header button shows attached wings (`CArmyBadgeView.c`, `CAttachedWingsTypeItem` select = filter of `group+0x70` by `definition+0x570 & typeMask`).
- **Supply, organisation, movement effects of an attached wing: Not found** in anything read. Nothing in the attach primitives touches supply. The wing's own supply remains base-related (the carrier).
- Persistence (Confirmed): the wing writer `1000533d0` writes `army` (0x289d) = `*(wing+0x950)+8` (group key) (only if `+0x950 != 0`; coverage `+0x958 == 0` is then written as `0x30b5 = 0`), the reader restores via `FUN_100050150`. So the attach survives save/load without the sidecar.

## 3. Automatic detach and dangling pointer risks

Confirmed automatic detaches (all call `FUN_1009595b0(group, wing)`, which asserts `IsWingAttached`, calls `FUN_100050150(wing, 0)` and removes the wing from `group+0x70` by swap-compact, decrementing `group+0x7c`):

| Event | Where | Detach? |
|---|---|---|
| wing deleted | `CAirWing` destructor `100049f00`: `if (wing+0x950) FUN_1009595b0(wing+0x950, wing)` | yes (Confirmed). Also removes the wing from the base via `FUN_1009ed2a0` and from the owner container list at `FUN_1012603b0` (name) |
| group deleted | the cleanup function in `COrdersGroup.c` (the function around line 47; loops `i = +0x7c .. 1`, `FUN_1009595b0(group, group[+0x70][i-1])`, then `+0x197 = 1`) | yes (Confirmed for the loop; that this function is the destructor/disband is **Inferred**, the header was not read). The plugin deletes an empty army with `FUN_100af2e70` / `FUN_100af2ea0`; engine army-delete conditions about attached wings were not read (**Not found**). |
| wing sent on transfer | `CStratAirTransferCommand` (token flag `+0x35`, `FUN_10004a310`) | yes when the command's flag `+0x35 == 0` (default) (Confirmed) |
| transfer cancelled | `CStratAirCancelTransferCommand` Execute `100a243b0` | yes when flag `+0x2c == 0` (Confirmed) |
| mission enabled for the wing | `CStratAirEnableMissionCommand` Execute `100a21a50` | yes when flag `+0x5c == 0` (Confirmed) |
| explicit | `CDetachAirWingFromArmyCommand` `100a29720`, `FUN_10004a310` | yes |
| wing moved by deploy (`CDeployAirWingCommand`) | not read | **Not found** |
| wing's ship sunk / captured / transferred to another country, fleet change | the ship's wings are deleted or moved by the air-base code; the detach then happens through the wing destructor if deleted. A wing that survives but changes base (ship lost, wing relocated by the engine) keeps `wing+0x950` | **Not found** that the engine drops the army link on base change except through the transfer commands above |

Consequences:
- **Not detached when the carrier leaves the task force.** The engine has no notion of the link between the ship and the army, so removing a ship from a fleet keeps the wing attached. The plugin must detach (section 4).
- Manual player actions (transfer, mission enable, detach) remove the link; the sync must not fight the player on every cycle (section 4, claimed set).

Dangling-pointer risks:
1. `group+0x70` entries are raw `CAirWing*`. They are kept consistent by the wing destructor and group destructor above; no dangling there as long as everything goes through the engine functions. Danger: **never write `group+0x70/+0x7c` or `wing+0x950` by hand** (attach = `100965550`, detach = `10004a310`).
2. The plugin side: never cache `CAirWing*`, group pointers or the pool vectors across cycles; wings are freed on loss/reorganisation. The existing code resolves groups from the saved group key every time (`amph_group_ptr`); do the same and re-walk ship -> base -> pools each cycle. Copy the wing list of a group into a local vector before detaching in a loop (detach compacts `group+0x70` in place, swap-compact in the base list `FUN_1009ed2a0`).
3. The pool vector (`slot+0xb8`) and slot array (`base+0x30`, `base+0x3c`) can be reallocated by the engine at any time on other threads? (the game logic runs on the main thread when the plugin poll runs; the existing missile code reads them from the main thread and from a background reload thread, the latter writes only wing counts). Keep the sync on the main thread, inside the existing poll next to `amph_army_sync`.
4. `FUN_1009ea270` and `HasAccess` asserts: the slot for the player may be null (no wings of the player on that ship). Read `base+0x30[idx]` yourself and skip null instead of calling `FUN_1009ea270` (which returns `slot+0xb8`, i.e. garbage if the slot is null in release builds).
5. Fleet pointer: the existing `amph_resolve(fk)` resolves the task force by key every time; `fleet+0x340/+0x34c` (ship array/count) is Confirmed-runtime from `analyze_fleet`.
6. Group deleted by the plugin with a live wing list is safe (destructor detaches). But the cleanup should not run while the wings' own destructors run (no concurrency on the main thread).
7. Armies with a `+0x39` flag (army groups) refuse attachments (status 3); the sidecar-accepted group is always the plain one, fine.

## 4. Plan for `amph_wings_sync()`

### 4.1 Design

Call from the existing amphibious poll right after `amph_army_sync()` (main thread; same context in which `amph_army_sync` already calls `FUN_100958e30` and `FUN_100af7110`). Throttle: every 2.5 s of wall time (like `amph_army_sync`) plus an early exit when nothing relevant changed.

```
amph_wings_sync():
  if (!g_amph_rebound || g_tf_army.empty()) return;
  every 2.5 s:
  for (tfKey, groupKey) in g_tf_army:
      tf = amph_resolve(tfKey);   g = amph_group_ptr(groupKey);        // both re-resolved every time
      if (!tf || !g) continue;
      wanted = {};                                                       // wings of the ships of this task force
      n = rd32(tf+0x34c); arr = rd64(tf+0x340);
      for each ship in arr[0..n):
          require vtable == CShip (0x10351a380) and rd64(ship+0x6f0) == tf    (cheap sanity)
          base = rd64(ship+0x6f8); require ptr_like and rd64(base+0x68) == 0 and rd32(base+0x7c) == 0   // ship base, hangar kind
          slot = base+0x30[idx(playerTag)] with idx = FUN_1012781e0(&tag); skip if null or idx >= rd32(base+0x3c)
          for each pool in slot+0xb8/+0xc4 (vtable 0x1034ac6c0): for each wing in pool +0x28/+0x34 (and the other 4 vectors if P2 shows wings there):
              require vtable CAirWing (0x1034ac5f8)
              require owner tag (wing+0x95c, fallback via +0x30 chain) == player tag
              wanted.insert(wing)
      // attach
      for wing in wanted:
          cur = rd64(wing+0x950)
          if (cur == g) { claimed.insert(wingKey); continue; }
          if (FUN_1009654a0(g, wing) != 4) continue;            // pure read, safe
          if (cur != 0 && !claimed.contains(wingKey)) continue;   // the player attached it elsewhere: leave it alone
          if (user_detached.contains(wingKey) && same base as when we attached) continue;   // do not fight a manual detach
          FUN_100965550(g, wing);       // detaches from any old group, sets wing+0x950, appends to group+0x70
          claimed.insert(wingKey)
      // detach (only wings we claimed or that sit on a ship base)
      list = copy of group+0x70[0..group+0x7c)
      for wing in list:
          if wing in wanted: continue
          if wing is based on a ship base (follow wing+0x40 key -> base -> base+0x68 == 0) and not in wanted:   // carrier wing whose ship left this task force (or was sunk/moved)
              FUN_10004a310(wing); claimed.erase(wingKey)
          // wings based on land (player-attached ground-support wings) are never touched
```

Details and reasons:
- **What to call, in which order.** Test `FUN_1009654a0(g, wing)` first, then `FUN_100965550(g, wing)` for result 4 only (Confirmed: both pure/idempotent patterns the engine command itself uses, `100a28dc0`). Detach with `FUN_10004a310(wing)` (= `FUN_1009595b0(wing+0x950, wing)`, null-safe). Order within a cycle: attach pass over a stable snapshot, then detach pass over a copy of `group+0x70`.
- **Why direct primitives, not commands.** Same reason as `amph_army_sync` (no command funnel needed for single player, no sidecar needed because the engine persists the link on the wing, `army` key). Command route (0x392c/0x392d through the funnel `FUN_10284d480`) is the safer fallback if a probe shows UI desync or if replays matter. The funnel command carries wing refs (`+0x28` vector of keys, wing key = `wing+0x18`/`+0x1c`? the command resolves `lookup(key) - 0x10`).
- **Main-thread safety.** Do it in the same poll as `amph_army_sync` (main thread). Never from the background reload thread of the missile plugin. Do not hold wing or group pointers across cycles.
- **Avoid doing it every frame.** (a) 2.5 s wall timer; (b) a cheap dirty signature per task force: `(ship count, XOR of ship pointers, army key, game day)`; walk the wing pools only when the signature changed or every 10 s as a safety net (the player can detach/transfer wings anytime). The walk is tens of reads per ship (about the 0.5 us each measured for `mach_vm_read_overwrite`), so even unthrottled it costs less than the 2.6 ms of the missile scan; the per-cycle cost over a normal task force (20 ships, 4 wings each) is below 0.1 ms.
- **Claimed set instead of a sidecar.** Keep an in-memory `std::set<uint64_t>` of wing keys the plugin attached. Rebuild after load from the engine's persisted state: any wing in `group+0x70` of a task force army whose base is a ship base counts as claimed (the engine restored the link). A wing the player detached (or a mission/transfer command detached) is not in `group+0x70`; re-attaching it every 2.5 s would fight the player. Rule: on detection of "was claimed, now cur == 0, still on the same ship base" mark `user_detached[wingKey] = ship key` and skip until the wing's ship changes (or the task force changes). The `CStratAirEnableMissionCommand` / transfer path detaches wings by default, so this matters: enabling a mission on a carrier wing detaches it (Confirmed, flag `+0x5c == 0`). Decide with the owner whether a mission assignment should win (recommended) or the attachment should be forced.
- **Detach when the ship leaves the task force.** Covered by the "carrier wing not in wanted" pass: the ship is no longer in `fleet+0x340` (or fleet changed), so its wings drop out of `wanted`, and since their base is a ship base they are detached. Wings based on land stay (player attachments). Also run the detach pass for a task force army whose task force disappeared: iterate the groups of `g_tf_army` entries whose `tf` resolves to null and detach every ship-based wing before the group is deleted (not strictly needed: the group destructor detaches wings, but cleaner and keeps the wing list in the UI consistent).
- **Ordering with army creation.** The army only exists once a division is embarked (`amph_army_sync` creates it lazily). A task force without embarked divisions has no army and gets no wings attached (by design). When the army is deleted because empty, the engine detaches the wings (destructor loop); the next cycle sees no army and does nothing.
- **Country filter.** Only wings of the player's tag, and only task forces of the player (amphibious plugin already restricts `g_tf_army` to the player's fleets). A carrier with allied wings (their slot is another country) is not touched.
- **Training wings** return status 2 and wrong-type wings 1: skip silently (log once per wing key). Wings in a transfer (`wing+0x58/+0x5c` deployment, `wing+0x60` target) can be attached; the transfer commands detach them later by default (see above).
- **Missile wings on launcher ships** have base kind 1; the sync requires kind 0 (hangar) so they are never attached. A carrier that also has a launcher base is `real_carrier` and never kind 1 by the plugin's guard.

### 4.2 Gameplay caveat to tell the owner

An attached wing only supports combats that involve units of its army (FUN_100029990 filter). The task force army holds embarked divisions, so a carrier wing attached to it will support the divisions after they land (their `unit+0xc0` is still the army, Confirmed by the amph plugin: "stay in it after landing"). Before landing it supports nothing (no land combat). So the ecosystem works as "ship -> divisions -> aircraft" only for the support missions of that army; the wing's other missions (air superiority, naval strike) are unaffected (Inferred, only one evaluation function read).

### 4.3 Unknowns: ONE batched in-game probe (log only, no mouse, no writes)

Console command `mk_wings2` (extend phase13) run once in a save with a Wasp/Tarawa task force that has embarked divisions (amphibious army present) and at least one carrier with aircraft:

- P1. For one wing per player ship base (kinds 0): log `wing+0x40/+0x44`, `wing+0x78/+0x7c`, `wing+0x80`, `wing+0x95c`, `wing+0x950`, `wing+0x958`, `wing+0x99`, and the base `base+8`, `base+0x18/+0x24` (first 4 entries and their vtables), to settle which wing field names the base and whether the `base+0x18` list holds the base's wings.
- P2. For each ship of the amphibious task force: `ship+0x5f2`, `ship+0x348`, `base+0x78`, `base+0x7c`, slot index for the player tag, and for each of the five pool vectors (+0x28,+0x78,+0xc8,+0x118,+0x168) the count and first wing vtable; wing count `+0x74` and the equipment names (via `FUN_1011f0600`); this answers "does a helicopter ship hold CAirWings and in which vector".
- P3. `FUN_1009654a0(army, wing)` result for every player wing (read-only call: reads `group+0x39`, `wing+0x99`, the `+0x570` mask, group list) plus the raw mask `*(*(*(wing+0x30)+0x20)+0x570)` for each wing, to map the 0x20a000 bits to real wing types (fighter, CAS, naval bomber, helicopter) and to confirm carrier wings are attachable.
- P4. `COrdersGroup` of one existing army: `+0x70/+0x78/+0x7c`, plus `FUN_100050120` of wings. If the owner pre-attaches one wing by hand in the UI, check that `wing+0x950 == group` and the list entry matches, and that the wing's save key is the group key at `group+8`.
- P5 (optional, single write, undone): attach one eligible carrier wing to the amphibious army with `FUN_100965550` and detach with `FUN_10004a310` in the same tick, log `wing+0x950`, `group+0x7c` before/after, check the army badge tooltip count (screenshot is not needed; log is enough). Then after confirmation: does the ship leaving the task force (disband one ship by hand) leave the wing attached (expected: yes), and does enabling a mission on the wing detach it (expected: yes).
- P6. Whether `FUN_100af2e70` (delete empty army) deletes an army that still has attached wings and what happens to its wings (expected: destructor detaches).

### 4.4 Not found / not decided

- A task force -> wings list; the engine's own "wings of this fleet" aggregate (UI code for the fleet air total not located).
- The type-bit names of the `0x20a000` / `0x4207` masks; which wing types helicopters and carrier planes have in MD (MD `helicopter_operator_hull_*` / `module_light_flight_deck_*` files are not under this folder's `common/`).
- Supply/organisation effects of an attached wing; the exact mission types affected by `FUN_100029990` beyond the combat filter.
- How base changes (wing redeployed by the engine, ship sunk) interact with `wing+0x950` other than through the destructor and the transfer/mission commands.
- Multiplayer/replay safety of the direct primitives (single player assumed, as for `amph_army_sync`).
- Whether pool vectors other than `+0x28` hold carrier wings (P2).
