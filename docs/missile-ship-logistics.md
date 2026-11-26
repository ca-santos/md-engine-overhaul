# Missile ship logistics: no resupply at sea, reload in port

Rules asked by the owner (2026-11-18) and how they are implemented in `plugins/missile-system/src/mk_raids.h`. Evidence levels as in `missile-raids.md`.

## 1. Rules
1. A launcher ship (submarine or surface ship with missile wings) is NEVER resupplied automatically at sea. The game's wing reinforcement from the stockpile is stopped for ships that are not in a friendly port.
2. In a friendly port (an owned or allied naval base) the game's normal resupply works and the wings fill up.
3. A ship that runs low on missiles goes to port BY ITSELF, alone (never its whole fleet), reloads, and only then returns to its fleet.
4. A new empty missile slot (the owner picks a missile type with "Select a rocket") stays empty (0/4) until the ship is in port.

## 2. What the game does NOT have (Confirmed by reading code and localisation)
- There is no automatic "return to port for fuel or supply" for ships. Out of fuel the navy only suffers penalties (speed, range, attack, torpedo; `alert_out_of_fuel_delayed_*` strings). `CTaskForce::HasLowSupply` is implemented for armies only; for the navy it is the base version that says "Unit type has not implemented HasLowSupply". The AI has fuel rules (`NAI::*FUEL*`), the player's fleets do not.
- The only automatic trip of a ship to a port is the REPAIR pipeline (a damaged ship detaches and sails alone to the nearest friendly repair port, waits there and rejoins). The owner accepted using this machinery with "must reload" as an extra trigger (repair means damaged ships; here only the trip logic is reused).

## 3. No resupply at sea (hook `wing_cap`, `FUN_10004dc20(wing)` = wing capacity)
- Why: the game refills a wing while its count is below its capacity, anywhere (launcher bases behave like rocket sites). The UI shows "Deploying from stockpile".
- Failed approaches (do not repeat): (a) undo every increase and return the equipment to the stockpile each few ticks: the wing flickers and "Deploying from stockpile" stays on screen (the guard still exists, off by default, `MK_GUARD_REVERT=1`); (b) report capacity = count to everybody: an empty wing then has capacity 0 and the game DROPS it (the ship loses the slot; the rocket picker "adds and removes" the wing); (c) report 1 for an empty wing: every new slot leaks one missile (shows 1/4).
- What works (Confirmed): the capacity function is asked from many places; only the supply code is told "full". They are identified by the caller's return address (`__builtin_return_address(0) - slide`, the hook is entered by a jump so it is the original caller): request priority `FUN_100054ad0` (+71 bytes), "can receive" `FUN_100054b20` (+430), receive routines `FUN_100055640` (+435) and `FUN_100055810` (+365). The hourly update `FUN_10004ed70` (which drops a wing without capacity), the excess return `FUN_10004f180` and all interface code (return address >= `0x101000000`) see the real capacity. The frozen set (wings of launcher ships not in port) is a lock-free double-buffered hash table rebuilt by `guard_tick` on the main thread.
- Test (Confirmed): an emptied wing at sea stays at 0, the ship keeps its slots, nothing arrives in 20 s of game time; in port the same ship refills.

## 4. In port = friendly port (`ship_in_port`)
`ship.fleet (+0x6f0) -> fleet+0x1f0 = province`, `province+0x188` = owner. At sea the owner is 0 (Confirmed, province 2757 owner 0). In port the owner is the player (133) or a country of the player's faction (`FUN_1012560c0(countryA, &tagB)` true when both share the faction pointer `country+0xd30 -> +0x2c0`). Confirmed with the player's port (a ship ended in province 12140, owner 133, and reloaded); the allied case is Inferred.

## 5. The trip to port (hooks `fleet_update`, `repair_count`, `repair_detach`, `repair_tick`, `port_find`)
How the game does it (Confirmed by reading `FUN_100ac78e0` and following calls):
- `FUN_100ac78e0(fleet)` is the per-tick fleet update. With the fleet activity (`fleet+0x4b0`) at 0 ("none") and its cooldown (`+0x710`) at 0 it calls `FUN_100ad1250(fleet)`, the number of ships that want repair (zero when the repair mode `+0x45c` is 0 or 5). If that is above 0: when the fleet option `+0x4ec` is off or all ships are counted, `FUN_100ad1c60(fleet, 0)` sends the WHOLE fleet; otherwise `FUN_100ad14d0(fleet, n)` detaches the n most damaged ships (weight = max strength `FUN_1009d7bf0` minus strength `+0x6c0`, sorted by `FUN_100adc1e0`) into their own force (`FUN_100ad31b0`) that sails alone to a repair dock found by `FUN_100ad53e0`. Both ask the port finder `FUN_100ad3a50(fleet, flag)`, which counts the damaged ships and returns no port when there are none (an undamaged ship never gets a destination).
- Per tick the repair activity is handled by `FUN_100ad1ca0(fleet)`: it keeps the trip going while some ship has `strength < max` or `ship+0x8c4 != 0` (damaged critical parts), and when none does it ends the activity and the ship rejoins its fleet.

What the plugin adds:
- `guard_tick` (once per game hour) builds `g_needy`: launcher ships below `MK_IDLE_RETURN_BELOW` (default 0.5) of their missile slots, not in port, not committed to a raid, that have carried missiles before (`peak > 0`: a launcher left empty on purpose is not sent). `MK_IDLE_RETURN=off` disables.
- `fleet_update` (hook of `FUN_100ac78e0`): if the fleet contains needy ships, `g_reload_fleet = fleet` for the duration of the call and, when only some ships need it, the fleet option `+0x4ec` is switched on and restored afterwards, so ONLY those ships detach (the fleet stays where it is).
- `repair_count` (`FUN_100ad1250`): when it answers 0 and `g_reload_fleet` is this fleet it answers the number of needy ships and registers them in `g_trip` (ship -> game hour).
- `repair_detach` (`FUN_100ad14d0`): during the call the needy ships have their strength lowered to half of the maximum so they weigh as the most damaged; restored right after.
- `port_find` (`FUN_100ad3a50`): for `g_reload_fleet` (or while our own command runs, `g_force_port`) the search is redone with one damaged ship: `FUN_100ad7420(fleet, fleet+0x1d8, province id, 1, flag)` gives the port id (= the province id of the naval base), turned into the port object by gamestate vfn `+0x58` as the original does.
- `repair_tick` (`FUN_100ad1ca0`): for a ship in `g_keep` (trip ships whose missiles are below 90% of the slots) `ship+0x8c4` is raised to 1 during the call, so the activity does not end; without this the detached ship rejoined its fleet at once, without sailing (it looked undamaged because the lowered strength had been restored). `g_trip` entries end when the ship is at 90% of its slots, after 20 game days, or when it no longer exists (`P55 ... is full again: reload trip finished`).
- The after-combat return (`rtb_queue` / `rtb_run`, command `CNavyDetachShipsAndRepairCommand`) still exists for ships that retreated or fell under 25% of their starting missiles after a combat.

Tests (Confirmed in the real game with the injector): the Porter (empty slot) got the repair activity and the Nitze (one ship of a 23-ship fleet drained to 40 of 160) was detached ALONE (the fleet kept 22 ships) with activity 1; earlier runs showed a ship reaching a friendly province (owner 133) and ending with 4 of 4 missiles, and `P55 ... full again` closing the trip. Submarines: the code is hull independent but no save with a missile submarine was available (Not tested).

## 6. Things that did not work (kept for the record)
- A manual `CNavalMoveCommand` (`FUN_10087a8d0`: `+0x28` fleet keys, `+0x34` count, `+0x40` target province id, `+0x44/+0x45` flags) stores the destination (`fleet+0x24`) but a fleet on a naval mission keeps circling: 33 orders, never arrived. A repeated order every few game hours only made it worse.
- `CNavalMissionMoveCommand` (`FUN_100879030`) with mission id 0 CRASHES the game (null mission, `FUN_101280470(null)`). Do not call it with an invalid mission id.
- Ordering the repair command for an undamaged ship returns no port (see the port finder above).
- Requiring "not in combat" for the return (the set `g_active_ships` of phase12): ships stay in it forever when the combat end hook does not run, so they never left.
- Using the idle detection "same province as at the previous check": a patrol or a big sea province gives false answers both ways.

## 7. Switches (environment variables)
`MK_IDLE_RETURN=off`, `MK_IDLE_RETURN_BELOW=<0..1>` (default 0.5), `MK_GUARD_REVERT=1` (old undo guard), `MK_RETURN=off` (after-combat return), `MK_RETURN_BELOW` (default 0.25). Dev switches: `/private/tmp/nf_cap_log` (log the callers of the capacity function), `/private/tmp/nf_cap_empty0` (capacity 0 for empty frozen wings; makes the wing vanish, for experiments only), `/private/tmp/nf_mag_dump` (log the magazine).

## 8. Submarine in port (2026-11-26)
Confirmed in the running game: the missile submarine USS Boise (SSN-764) in an owned port (province owner = player) had one wing emptied (4 missiles taken with `draininport.cc`); with the game running for about 40 game hours the wing was full again (4 of 4) with no help from the plugin. The wing was refilled with the BGM-109C variant although it carried the D before (the game picks the entry it chooses, the plugin does not). The stockpile had 3575 C and 2001 D, so a missing stockpile was not the cause of the owner's report ("submarine in port does not reload"); the report was not reproduced and the owner later saw it working. Tools in `plugins/missile-system/dev/inject/`: `subreload.cc` (per ship: in port, wings, real capacity, game hour), `stockdump.cc` (missile stockpile), `draininport.cc` (take 4 missiles from the ship named in `/private/tmp/nf_shipname`, default Boise). The game was paused at the start of the test: log `mk::hours()` and unpause with `tools/inject/unpause.mm` (see `docs/lessons-learned.md`).
