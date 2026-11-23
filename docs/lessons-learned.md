# Lessons learned (process and findings)

From the long session of 2026-11-18 that produced the salvo planner and the ship logistics. These are rules for the next agent, most of them written after the owner corrected something.

## 1. Working with the owner
- **Do not make the owner a test bench.** About 30 restart-and-click rounds were spent. Build the tools first (the injector, `tools/inject/`), reproduce the flow yourself, and ask for a test only for what only a human can judge (feel, visuals, clicks the driver cannot do).
- **Obey a correction literally and immediately.** "Repair is for broken ships" was ignored for two rounds because a justification was offered instead. If a correction conflicts with what you found, say so in one short message with the evidence, then follow the instruction. The owner's later answer ("use the repair path, but read the code properly and only for individual ships") came after the evidence was shown.
- **Do not claim a rule exists in the game before you saw it in the code.** The assumed "fuel/supply return" does not exist for ships (see `missile-ship-logistics.md` section 2). Say "I did not find it" with the search that was done.
- **Lowering numbers to make something pass is not a fix** (the requirement of the base raids was set to 10, then 4). Find why the engine test fails.
- Report what was tested and what was not, per item. The owner reads the table.
- The owner wants scope kept to what was asked, and wants decisions presented with a recommendation, not a survey.

## 2. Reverse engineering
- Static reading gets the structure, runtime gets the truth. Offsets inferred by agents were off (composition `0x1b8` vs `0x1c8`), a unit key resolves to the object header `+0x10`, and "per wing vs per base" was only settled by the code path (lambda iterating wings).
- Useful moves: find a string (`FindStringRefs.java`), follow callers (`CallersByAddr.java`), search stores to a field (`DispSearch.java <lo> <hi> <disp>`), read the per-tick function and the "who calls this" list before touching anything, and log the return address of a hook (`__builtin_return_address(0) - slide`) to learn who asks (used to separate the supply callers of the wing capacity from the callers that drop wings).
- A function can be observed without changing behaviour with a logging hook that has a trigger file (`/private/tmp/nf_*`) and a budget; the probes of the research plugin were removed once the real hook took the address.
- Read the whole function that decides, not only the call you hooked: `FUN_100ad3a50` (port finder) looked like "find a port" and silently returned none for undamaged ships; `FUN_100ad1ca0` (repair tick) ended the trip when nothing was damaged.
- A temporary change of game data around one call (strength lowered for the detach weight, `ship+0x8c4` raised during the repair tick) is acceptable when it is restored right after on the same thread and documented.

## 3. Hooks
See the skill `hoi4nf-hook-safety`: never call the original under a lock, mind re-entrancy, keep state per dylib (shared state means one dylib), name header globals with a prefix, the hook is entered by a jump so the return address is the caller's.

## 4. Testing without restarting
The loop that finally worked: `./hoi4nf install` (or `build` when the hook list changed), start the game once with a loop that retries the intermittent load crash, then use the injector for everything else: create the raid, empty a wing, dump the magazine, read fleets and provinces, call game functions, with the driver only to unpause (`key 49`), set speed (`key 24 =`), take screenshots and click buttons. Do not leave the owner's game in a modified state: restore `continue_game.json`, delete copied saves, keep backups.

## 5. Design findings worth remembering
- A game system built around one unit type (air wings for raids) can be bent by replacing the data it reads (a fake composition) instead of replacing the system.
- Engine caches (the raid status cache) must be invalidated when the plugin changes what they were computed from.
- Reserve resources when a long action is created, not when it fires (combat drained the missiles during the preparation).
- Reuse the game's own pipeline for movement of units (the repair trip) and change only the trigger and the termination condition; manual orders are overridden by missions.
- The game refills wings anywhere unless its supply callers are told otherwise; answering a capacity question differently per caller is cleaner than undoing changes afterwards.

## Count the reads, not the cost of a read (2026-11-23)
A scan that reads thousands of fields with `mach_vm_read_overwrite` (0.5 us each) took 48 ms per scan and ran three times per cycle. Reading arrays in one call, resolving the expensive objects only for the few that matter, sharing one scan between the callers and giving background slices a time budget cut the plugin from 10.6 % of the main thread to 0.6 %. Measure with `sample <pid> 5` first, then A/B the old and new header inside the running game with an injector snippet (`docs/missile-raids.md`, performance section).
