# amphibious-ops: main-thread lag from the national lift scan (report of 2026-11-23)

Found while testing the missile raid panel in the worktree `hoi4-new-features` (not the worktree of this plugin). The build used there carried an OLDER copy of `plugins/amphibious-ops` (the two copies differ: `src/amphibious_ops.cc`, `hooks.tsv`, `plugin.json`, `README.md`, `data/amph_lift.tsv`), so check first whether the current source of this worktree still shows it (see "Open questions").

## Symptom
The game freezes for stretches, comes back, freezes again; the in-game clock stops while some actions still work. Seen twice:
- 08:2x, after a long session (376 % CPU of the process).
- 10:35, right after the owner switched the player country to another country (console `tag`) and back (the process was at 91 % CPU and the interface was "absurdly" slow).

## Evidence (macOS `sample <pid> 5`, 5 s on the main thread, Rosetta)
| Frames | Samples of 3426 |
|---|---|
| `amphibious_ops.dylib` `mkhook_order_invasion_ready` | 3301 (96 %) |
| inside it, `amph::get_player_national_lift(std::vector<amph::FleetLiftData>*)` | 2337 + 202 + smaller entries |
| `amph::analyze_ship`, `amph::read_std_string` | a few |
| the missile plugin (`phase12_combat_probe.dylib`) | not significant in that sample |

`modkit.log` shows the cost of the scan from the plugin itself, about every 5 s:
`[amph] Memory scan: 2262 ships scanned -> 61 amph ships across 6 task forces (National Lift: 904 pts)`
(earlier in the day: `2247 ships scanned -> 49 amph ships across 5 task forces`, every ~7 s). That is 2262 ships found in the whole process, 61 amphibious.

Turning the plugin off in the running game stopped the scans at once (below) and its frames disappeared from the sample.

## What the code does (copy that was running)
- Hook 2 `order_invasion_ready` (COrder::CheckNavalInvasionReady, `0x100911a90`) calls `amph::get_player_national_lift(nullptr, &national_cap)` on every call.
- `get_player_national_lift` calls `scan_vtables(VT_FLEET + slide, VT_SHIP + slide, fleets_found, ships_found, 10000)` and then `analyze_ship()` for every ship found (all countries, not only the player), reading each ship through `mach_vm_read_overwrite`.
- The copy in the other worktree has a cache (`g_cached_*`, TTL 2500 ms) used when `out_fleets == nullptr`; the copy that ran here did not show it.

## Why it can still freeze with a TTL
1. A scan of 2262 ships through `mach_vm_read_overwrite` takes longer than the TTL (the hook was in the scan for ~96 % of the samples), so the cache is expired again on the next call: the main thread is in the scan almost all the time.
2. Callers that pass `out_fleets != nullptr` (reports, UI) bypass the cache by design.
3. The scan covers every country, but only the player's fleets are used.

## Suggested fixes (not done)
- Do not scan the heap on the main thread in a hook: enumerate the player's fleets/ships from the country container like `mag::player_ships` in `plugins/missile-system/src/mk_magazine.h` (country air container list `+0x28`, then the ship base), which touches only the player's ships.
- Or run the scan on a worker thread and let the hook read the last result; refresh it when the fleet list changes.
- Make the TTL independent of the scan time (measure the scan: if it took T ms, wait at least 20 x T before the next one).
- Add a perf counter around the scan (there is already `PerfScope` in the worktree source) and log the duration in the `[amph] Memory scan` line.

## How to reproduce / measure
1. Load a late save with thousands of ships (2262 here), have at least one naval invasion order pending or the order UI open.
2. `sample $(pgrep -x hoi4) 5 -file /tmp/s.txt` and look at the main thread: `mkhook_order_invasion_ready` / `get_player_national_lift`.
3. Count the `[amph] Memory scan` lines in `modkit.log` per minute.

## How to turn it off for now
- In a running game (no restart, nothing lost): `MK_AMPH=off` is read by the hooks on every call. From the other worktree: `./hoi4nf inject tools/inject/ampoff.cc` (snippet: `setenv("MK_AMPH", "off", 1)`).
- At launch: `NF_DEACTIVATE=amphibious-ops ./hoi4nf run --yes -- -continuelastsave` (`docs/architecture.md`, activation rules).

## Open questions
- Is the TTL cache already in the plugin source that was installed? Compare `plugins/amphibious-ops/src/amphibious_ops.cc` of both worktrees before changing anything.
- Does switching the player country (console `tag`) leave state in the plugin (`g_cached_*`, `g_ui_observed_fleets`) that keeps the scan running? The lag started after that switch, but that is a timing observation, not a proven cause.
- Time per scan on this machine: not measured separately (the log has no duration).
