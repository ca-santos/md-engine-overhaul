# Amphibious operations with physical embarkation: plan (rev 3, 2026-11-21)

Supersedes `amphibious_operations_plan.md` (Gemini draft) and the earlier `re-lab/plans/amphibious-native-plan.md`. Facts are in `amphibious-engine-notes.md` (static analysis only; nothing below is run-time verified until a phase says so). Status: PLAN. Written in English per this folder's rule.

## 1. Requirements (agreed with the owner)

R1. **Physical embarkation is mandatory.** Troops embark on specific ships of a task force at any time (not only when an invasion is planned), and the loaded task force sails across the ocean.
R2. The native engine may be rewritten where needed; that is not a restriction.
R3. Capacity is a **weight** (the engine's own division transport weight), by **supporting task force**, read from the ships' real modules (Amphibious Transport Dock, Multipurpose Helicopter Assault, Landing Helicopter Assault, advanced variants).
R4. Without an amphibious ship, troops still move by **convoys with a severe penalty**.
R5. Player strict, AI soft (AI keeps the engine limit, gets the penalty without amphibious ships and a bonus with them).
R6. Connectors (well deck) reduce the landing penalty; aircraft/helicopter spots reduce preparation time; neither blocks.
R7. Single player only for the native layer; MD script changes must keep working without it. MD changes live in `/Users/caue/Workspace/md-expansion` (submod); originals are read from `/Volumes/Secundario/Games/steamapps/workshop/content/394360/2777392649`.

## 2. Key finding that shapes the design

The engine already has the container we need. A division at sea is `unit+0x2f0 != 0` pointing to a `CNavalUnitTransfer`, whose unit list is **saved and loaded by the engine** (`naval_transport` blocks in `CStrategicNavy`). What it lacks is (a) any link to a ship/task force, (b) a way for the transfer to move with a task force instead of the unit's own path and convoys, (c) a capacity source other than the country convoy pool. So embarkation is an **EXTEND** of an existing system, not a new parallel registry. We do not invent another "embarked units" list.

## 3. Architecture

### 3.1 Embarked group = a `CNavalUnitTransfer` bound to a task force
- **Embark (any time, in port):** create a transfer via the engine path of `FUN_100a48ef0` / `1008aec00` (units get `+0x2f0`), as a non-invasion group whose target is the port it sits in. Capacity is checked against the task force lift (3.3), not the convoy pool. The transfer requests **zero convoys** (no pool consumption, no `TRANSPORT_NOT_ENOUGH`).
- **Binding:** `transfer <-> task force` link kept by the plugin and persisted (3.5).
- **Sailing:** the task force is moved by the engine's own naval orders. Each tick (main thread, `idle_tick`) the plugin mirrors the task force province to the embarked units with `SetLocation` (`1019241b0`), clears their own path, and keeps the transfer's `target_provinces` equal to the task force destination so that arrival in port runs the engine's normal arrival code (`1008afbe0` removes arrived units). The unit's own mover (`1019231c0`) and its sea-gate are satisfied because `+0x2f0 != 0`.
- **Disembark in port:** cancel via `1008af080` / `101922c90`, or by arrival.
- **Amphibious assault:** keep the engine invasion pipeline (order type 3, `invasion_group`, `on_naval_invasion`, landing penalty, floating harbor). Replace only the transport checks: `FUN_100911a90` (`LACK_TRANSPORT`), `CanTransport` `101929270`, the convoy check inside `100a48ef0`, and the cap getter `FUN_101236bc0`, so the units to land are the embarked ones and the capacity comes from the supporting task force.
- **Combat:** embarked units must suffer when their ship is hit or sunk: map ship damage/loss to the engine's cargo damage `1008b0960` (today driven only by convoy loss `1008b0c70`). Naval combat currently represents a transfer as virtual `CConvoyShip` objects; with warship-borne troops the carrying ship itself is the target.

### 3.2 Why not the alternatives
- Script-only (delete and recreate divisions): loses organisation, experience, equipment; rejected.
- A parallel mod registry that hides divisions: conflicts with the "do not mutate engine registries" lessons and is unnecessary because transfers already do the job.

### 3.3 Capacity (weight)
- Demand: `unit weight = *(*(unit+0x138)+0x2a0)` (fixed point x1e5), via the pure getter `1019290f0`; same currency as `1001bd000` (`ceil/1e5` = convoys).
- Supply: sum over the ships of the task force of a lift value per ship read from its **real modules**. Module identity uses the already-working `comp_slots` (`0x1009e99a0`) / `comp_list` (`0x1009f8c30`) reads from `missile-system`; hull/module -> lift table in `data/amph_lift.tsv` keyed by MD ids (`helicopter_operator_hull_1..6`, `module_light_flight_deck_1/2/3/future_1/2`). The table is rewritten as a single weight column plus a connector column and an aircraft-spots column (R6). No heuristics by ship name or `lg_attack` (the Gemini prototype's approach is dropped).
- Units: lift is expressed in the same fixed-point weight so a heavy division consumes more than a marine brigade without categories.

### 3.4 Penalty and bonuses
- No amphibious ship (R4/R5): MD-side script (submod) applies a dynamic modifier to countries with no `helicopter_operator` ships (`has_navy_size`), using existing modifiers only (negative `amphibious_invasion`, higher `naval_invasion_prep_days`, lower `naval_invasion_division_cap`). Works for AI and in multiplayer.
- Connectors and aircraft spots feed the landing penalty and preparation time natively (or via a per-invasion modifier if the penalty hook cannot be reached; decided after the landing probes).

### 3.5 Persistence
- The engine saves the transfer and its units. We only need to persist the `transfer <-> task force` link (and any per-embark metadata). Preferred: Option A of the engine notes (hook writer/reader of `CNavalUnitTransfer` or `CTaskForce`, emit a dynamic token). Fallback: side file keyed by save and unit id. Whichever is chosen is gated by the probes P0.9/P0.10. Without the link the transfer loads as a plain transfer (graceful degradation).

### 3.6 UI
- Embark/disembark button and a lift panel on the task force header using the confirmed `ui_tf_ctor` / `ui_tf_refresh` hooks and the `phase16_ui` button recipe; tooltips use the engine string recipe (not `std::string` casts). `CNavyTheaterTaskForceItem` already casts a transfer ref for the UI, so showing embarked groups next to task forces may need little new UI.
- Order screen: show capacity vs demand in weight.

### 3.7 AI
- AI uses the same transfer path (it already creates transfers); soft rules per R5. AI task force composition (LHA/LPD roles) is handled in the submod (`naval_lhd` role wiring).

## 4. Phases and gates

**P-1. Stabilise the prototype (safety, no features).** In `plugins/amphibious-ops`: `activation: manual` (it changes gameplay); enforcement default OFF; remove the name/attack heuristics; fix tooltip writes to the engine-string recipe; keep `mk_amph` as a report only. Gate: `./hoi4nf check` clean; plugin loaded active and inactive without errors.

**P0. Read-only probes** (STATUS 2026-11-21: module identity done and confirmed, see engine notes section 7; transfer lifecycle partly done, see engine notes section 8) (`amph_probe.cc`, logs `A0 ...`; automated session, no user input, saves backed up). Items are the numbered unknowns of the engine notes (1-10). Gate: a "confirmed" update of the engine notes. Decisive items: (3) transfer validity with target = current province, (5) teleport safety of embarked units, (1)/(2) location/speed at sea, (9)/(10) save and hook relocatability. If (3) or (5) fail we change the embark container design (e.g. keep a non-transfer state) before any gameplay code.

**P1. Vertical slice: embark in port, sail, disembark in port** (console `mk_embark` / `mk_disembark`, no UI yet, fixed test capacity). Gate: units follow the task force across an ocean in an observer run, no crash, no stuck units, convoy pool untouched.

**P2. Capacity from real modules in weight** + embark checks + tooltips. Gate: ATD < MPH < LHA ordering visible, matches the designer.

**P3. Assault integration:** replace the transport checks on the invasion order, link to supporting task force, landing with embarked units. Gate: an invasion executes with units landing from ships; `on_naval_invasion` fires; engine pipeline untouched otherwise.

**P4. Persistence of the binding.** Gate: save mid-voyage, reload, units still follow the task force.

**P5. Combat coupling:** ship damage/loss -> embarked unit damage. Gate: sinking a loaded ship hurts/kills its cargo proportionally.

**P6. UI:** buttons, panel, order-screen capacity.

**P7. Helicopters / aircraft spots / connectors effects** (prep time, landing penalty).

**P8. AI behaviour and balance** (with the submod: deck balance, penalty modifiers, AI templates, loc).

MD submod work (`md-expansion`), parallel and independent of the native phases: M1 distinct deck stats using existing stats only (small override file for `module_light_flight_deck_*`, to be tested instead of replacing the whole `MD_ship_modules.txt`), M2 no-amphibious-ship penalty modifiers, M3 AI taskforce wiring, loc refresh (the current `mk_amph_l_english.yml` numbers do not match any model), first commit of the submod (currently staged, no commits).

## 5. Rules for all native work here
- Feature flag env var, default OFF; single player only; recompute from engine state; never mutate engine registries in place; guard every read; run commands from `idle_tick` (main thread); never hold a lock while calling an original; a function has one replacement across plugins (`./hoi4nf check`).
- Test without asking the owner to restart or play repeatedly (`./hoi4nf inject`, observer sessions); back up saves and logs before each run; kill by PID.
- Report facts in `docs/` with Confirmed/Hypothesis; say what was not found.

## 6. Risks
- The transfer container may refuse a "non-moving, target = current province" state or be deleted by `1008af3b0` (P0 item 3).
- Units in sea provinces must render and behave in combat/air/supply; unknown until probes.
- Hooking writers/readers needs relocatable prologues (probe).
- Intermittent unsolved load crash (~1 in 13): repeat any suspicious result before blaming the plugin.
- Multiplayer: commands bypass the queue; native layer is single player only by design.
