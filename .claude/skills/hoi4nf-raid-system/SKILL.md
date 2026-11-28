---
name: hoi4nf-raid-system
description: Map of the raid engine (units, requirements, status cache, creation, launch, success chance, setup window) and of the salvo planner built on it. Use when changing raids, the salvo panel, reservations or the raid scripts.
---
# Raid system

Read `docs/missile-raids.md` first (mechanism, hook table, data), then the notes `docs/raid-engine-notes-*.md` (static reading by agents; treat offsets as Inferred until seen).

Source: `plugins/missile-system/src/mk_magazine.h` (inventory of launcher ships and wings, `take_variant`, `wing_give`), `mk_raids.h` (hooks `raid_amt`, `cache_update`, `raid_create`, `raid_launch`, `raid_end`, `raid_slot11`, `raid_valid`, reservation, snapshot), `mk_raidui.h` (panel). Submod: `md-expansion/interface/military_raids/country_raids_view.gui`, `common/raids/mk_ship_missile_strikes.txt`, `common/scripted_effects/mk_salvo_effects.txt`.

Facts to remember
- Unit = one air wing; wing = lookup(key) - 0x10; composition = wing + 0x1c8; requirement tested per wing by `FUN_10152bec0`; re-tested every raid tick (failure cancels).
- Pool = launcher ships of one strategic region (`FUN_100ac2c30(fleet)` gives the region). Fake composition lists: `+8/+0x14` groups, `+0x20/+0x2c` variants.
- Reserve at creation (`raid_create`), refund on cancel before launch (`raid_end`), flag `mk_salvo_missiles` at launch for the damage script.
- Panel: do not use `FUN_1014e7740`; store unit, step 2, `FUN_1014e7aa0` once.
- Script traps: `modifier` blocks belong to `ai_will_do`; the base mod clamps damage to 1; keep the base raid files original.
- Test: open the raid window once on a target, then `tools/inject/autoraid.cc`, unpause, click the red Launch button.

Open items: per-ship range, refund and ship-loss paths, the 17 new raids, panel size, submarines.

## Air-launched missiles (2026-11-27; plan, owner decisions and Phase 0 results: `docs/missile-air-launch-plan.md`)
- Model without UI: `plugins/missile-system/src/mk_airstrike.h` (bases -> wings -> aircraft variants -> modules -> missiles per slot, reach: the missile range first, then the aircraft radius = stat slot 43). Wing -> base: `lookup(pool+0x14)` of the pool in the flat list `container+0x58`; modules of a variant at `variant+0xa8`. The country base list `container+0x28` is NOT all bases.
- Balance numbers are in `plugins/missile-system/data/balance.json` (section `air_launch`): skill `hoi4nf-balance-data`.
- Panel tabs Launchers / Planes (`mk_raidui.h`): the Planes tab is still a test stub using the game's eligible units; Phase 2 connects it to the model and needs a hook on the raid requirement so that any wing with capacity can be the unit.
- Probes: `dev/inject/{airmodel,planecap,fighters,poolref,wingloc}.cc`. An injector that calls game functions with the raid manager idle (step 0) crashes the game: check `step == 1` first (`docs/lessons-learned.md`).

## Added 2026-11-26 (details: `docs/missile-raids.md`, `docs/raid-engine-notes-ui.md`)
- A reserved raid's requirement is satisfied by a fake composition built from the missiles really reserved (`g_resv[..].takes`), not from `g_last`; a wrong group made the game cancel raids 2 to 5 s after creation (`raid_canceled_no_unit`).
- `raid_valid` logs the failing sub-check for any raid with a reservation. `raid_slot11` logs the salvo ratio; its "NO salvo" lines are other raids evaluated by the UI.
- Map icons and targets: an icon is a province record (`*(M+0x160)`), a target has its own list of raid types (`*(M+0x148)`); `building` targets are one per province, `state` targets one per state. Raid types of the mod without a base counterpart (rail_way, infrastructure, internet_station, industrial_complex, arms_factory, fuel_silo, dockyard) therefore use `state = { <building> > 0 }`; they share the state row (window `raid_map_details_window.gui` has 9 slots per row, the submod copy) and have their own icons (`make_raid_icons.sh`).
- Tools: `dev/inject/raidicons.cc` (dump icons and targets, mod-only targets, lone icons), `dev/inject/raidchance.cc` (success chance factor by factor of a live raid; written, not yet run).
- Open: the success chance dropped from 75% to 11% once after creating a raid (not reproduced; salvo key ruled out).


## Raid balance (2026-11-27)
Preparation, re-enable (per TARGET) and the AI defines live in `md-expansion/tools/raid_balance.json`; `apply_raid_balance.py` writes the raid files and `zz_mk_raid_balance.lua` into the submod and the mod the game loads. Rules and the table: `docs/raid-balance.md`. Read the values in the running game with `dev/inject/raidtimes.cc` (type object `+0xa88` prepare, `+0xa84` re-enable).

## Success and disaster vs salvo size (2026-11-28)
The salvo term (`air_defence` factor, `raid_slot11` in `mk_raids.h`) keeps growing past `full_ratio` (balance.json `strike.over_ratio_max`, `over_bonus`) and the same factor is injected into the `disaster` block of the launcher raids by `md-expansion/tools/apply_raid_balance.py` (`disaster_salvo` in `raid_balance.json`). Details and open questions (clamping): `docs/raid-balance.md` last section. Run `./hoi4nf` log checks before `build`: build deletes `modkit.log`.
