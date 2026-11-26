---
name: hoi4nf-ship-logistics
description: How launcher ships are kept without automatic resupply at sea, go to a friendly port alone to reload and come back (capacity hook, repair-pipeline reuse). Use when touching resupply, ship trips, the rocket picker or fleet hooks.
---
# Ship logistics

Read `docs/missile-ship-logistics.md`. Summary of what is true:
- The game has NO low fuel or supply return for ships; the only automatic port trip is the repair pipeline. The owner accepted reusing it, per ship, with "must reload" as the trigger.
- No resupply at sea: hook `wing_cap` (`FUN_10004dc20`) tells only the supply callers (`FUN_100054ad0`, `FUN_100054b20`, `FUN_100055640`, `FUN_100055810`) that the wing is full, for wings of ships not in a friendly port. Empty slots must keep real capacity for the other callers or the game drops the wing.
- In port = fleet province owner is the player or in the player's faction (`ship_in_port`).
- Trip: `g_needy` (hourly) -> hooks `fleet_update`, `repair_count`, `repair_detach` (temporary half strength), `port_find`, `repair_tick` (`ship+0x8c4` raised for ships in `g_keep` until 90% of the slots). Only the needy ship detaches (fleet option `+0x4ec` switched on temporarily).
- Do not: undo increases in a loop, send manual move orders to ships on a mission, call mission commands with invented ids, use "idle" heuristics based on positions, hold a lock while calling an original.
- Switches: `MK_IDLE_RETURN`, `MK_IDLE_RETURN_BELOW`, `MK_GUARD_REVERT`, `MK_RETURN`.
- Test with `tools/inject/drainnamed.cc`, `emptyone.cc`, `missionid.cc`, `portcheck.cc` and game time; see `hoi4nf-test-in-game`.

## Submarines and tools (2026-11-26)
- A missile submarine in an owned port refills a wing by itself in about 40 game hours (Confirmed with USS Boise; the game may choose another variant than the wing had). Details in `docs/missile-ship-logistics.md` section 8.
- Probes in `plugins/missile-system/dev/inject/`: `subreload.cc` (ship state, wings, capacity, game hour), `stockdump.cc` (stockpile), `draininport.cc` (empty a wing to test a reload).
- A time-based test needs the game running: log `mk::hours()` and unpause with `tools/inject/unpause.mm` (posts the space key, no mouse).
