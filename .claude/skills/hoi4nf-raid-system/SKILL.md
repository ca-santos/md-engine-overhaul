---
name: hoi4nf-raid-system
description: Map of the raid engine (units, requirements, status cache, creation, launch, success chance, setup window) and of the salvo planner built on it. Use when changing raids, the salvo panel, reservations or the raid scripts.
---
# Raid system

Read `docs/missile-raids.md` first (mechanism, hook table, data), then the notes `docs/raid-engine-notes-*.md` (static reading by agents; treat offsets as Inferred until seen).

Source: `plugins/missile-system/src/mk_magazine.h` (inventory of launcher ships and wings, `take_variant`, `wing_give`), `mk_raids.h` (hooks `raid_amt`, `cache_update`, `raid_create`, `raid_launch`, `raid_end`, `raid_slot11`, `raid_valid`, reservation, snapshot), `mk_raidui.h` (panel). Submod: `submod-missile-vls/interface/military_raids/country_raids_view.gui`, `common/raids/mk_ship_missile_strikes.txt`, `common/scripted_effects/mk_salvo_effects.txt`.

Facts to remember
- Unit = one air wing; wing = lookup(key) - 0x10; composition = wing + 0x1c8; requirement tested per wing by `FUN_10152bec0`; re-tested every raid tick (failure cancels).
- Pool = launcher ships of one strategic region (`FUN_100ac2c30(fleet)` gives the region). Fake composition lists: `+8/+0x14` groups, `+0x20/+0x2c` variants.
- Reserve at creation (`raid_create`), refund on cancel before launch (`raid_end`), flag `mk_salvo_missiles` at launch for the damage script.
- Panel: do not use `FUN_1014e7740`; store unit, step 2, `FUN_1014e7aa0` once.
- Script traps: `modifier` blocks belong to `ai_will_do`; the base mod clamps damage to 1; keep the base raid files original.
- Test: open the raid window once on a target, then `tools/inject/autoraid.cc`, unpause, click the red Launch button.

Open items: per-ship range, refund and ship-loss paths, the 17 new raids, panel size, submarines.
