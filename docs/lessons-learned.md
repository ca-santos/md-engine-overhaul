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

## 7. Research first, test once (amphibious chips, 2026-11-22)
About 40 game restarts were spent on the embarked-division chips. Rules that come out of it (also in `CLAUDE.md` and the skill `hoi4nf-research-before-test`):

**Cost.** One run is 4 to 5 minutes: about 85 s to load the 150 MB save, 20 to 30 s for the interface to settle, the scripted steps, the measuring time. The owner reads every result and gets angry at narrow tests ("why not all tests at once?").

**What actually found the causes (all by reading code or one broad measurement):**
- Items of the map counters are pooled and only refreshed when something changes; port ship rows are a second class (`CNavalMissionUnitItem`) with another list layout and per-widget tooltip registration.
- The tooltip object is a `std::string` the handlers append to; colour markup must come from localisation keys through `FUN_10281c840`.
- The flickering organisation bar was an engine rule: `STRATEGIC_REDEPLOY_ORG_RATIO` (0.3 in MD) clamps org of units in a non-invasion naval transfer in `FUN_100080bd0`. Found by looking at the defines text ("Ratio of max org while strategic redeployment"), then at who reads that define's global.

**What wasted time:** one hypothesis per run (sprite swap, bucket override, hop mirroring, 1x1 sprite, scans); sampling at the same point where the plugin repairs the value (cannot see what the UI sees); running without checking that the new hooks were built (`install` does not load new hooks, `build` does), or that the plugin loaded at all; two labs running at once; a game left stopped under a debugger; a memory scan (5.5 s) on a timer that froze the game.

**Process, in order:**
1. Write down the question and every plausible cause (at least five when unknown).
2. Search the code for each one (class, constructor, vtable, writers and readers of the value, defines, tooltip, refresh). Record Confirmed / Inferred / Not found.
3. Build one instrumented version that logs all candidates at once (object class of every item seen, change log of every candidate field, every hook entry, window captures at each step) with exported switches for alternatives.
4. Run one script that covers every scenario (port, sea, stationary, sailing, paused, top speed).
5. Read all of the output, decide, and only then change code. If something is still unknown, add it to the next broad run together with everything else that is open.
6. Ask the owner for one final confirmation of what only a person can judge.

**Machine rules:** never use the UI driver (front, scroll, click, shot) while the owner uses the computer: it takes the mouse. Use the injector, the log and `screencapture -l <window id>`. Window id: largest on-screen window of owner `hoi4` (`CGWindowListCopyWindowInfo`, `plugins/amphibious-ops/dev/labs/amph_lab11.sh`). Kill a stuck game with `pkill -9 -f debugserver; kill -CONT <pid>; kill -9 <pid>`. Do not run two lab scripts at once.

**Tools that now exist** (see `docs/amphibious-engine-notes.md` sections 13 to 15): the lab scripts `plugins/amphibious-ops/dev/labs/amph_lab11.sh` .. `amph_lab21.sh`, flow commands `sel`, `embark`, `seltf`, `tf <province>`, `cam`, `chipdump`, `tiptest`, `orgtrace`, `lldb` Python watch script pattern, `refs.py`-style RIP-relative reference scan, vtable reader in Python.

## Count the reads, not the cost of a read (2026-11-23)
A scan that reads thousands of fields with `mach_vm_read_overwrite` (0.5 us each) took 48 ms per scan and ran three times per cycle. Reading arrays in one call, resolving the expensive objects only for the few that matter, sharing one scan between the callers and giving background slices a time budget cut the plugin from 10.6 % of the main thread to 0.6 %. Measure with `sample <pid> 5` first, then A/B the old and new header inside the running game with an injector snippet (`docs/missile-raids.md`, performance section).

## Keep the diagnostics (owner decision, 2026-11-23)
Diagnostics, lab scripts and injector snippets written to find a problem are kept in `plugins/<plugin>/dev/` instead of being removed when the feature works: the next feature (here: army per task force, landing picker, origin hooks) reused the flow injector, the sea probe, the war flag and the lab skeleton and saved a day of work. The cost is a few exported functions in a separate `.inc` file; production code keeps only `volatile int` switches. See `plugins/amphibious-ops/dev/README.md` and `CLAUDE.md`.

## A diagnostic gated by transient state never fires (2026-11-26)
The `raid_valid` diagnostic (which sub-check of a canceled raid failed) only ran while `g_pending.valid` was set, but `g_pending` is cleared at raid creation, so the diagnostic was silent in exactly the case it was written for. Gate a diagnostic on state that survives until the event (here: the raid has a reservation in `g_resv`). When a diagnostic prints nothing, check its gate before concluding "nothing failed".

## Compare the old and the new method in the same run (2026-11-26)
For the canceled reserved raid the fix and the old code were both evaluated once and logged side by side (`P53 reserved requirement ... -> 1; old g_last fake -> 0`). One run then proved the cause and the fix; no second run was needed. Do this whenever a fix replaces a computation: keep the old one as a logged fallback for a while.

## A paused game proves nothing about time (2026-11-26)
A reload test that waits real seconds while the game is paused says nothing. Log the game hour (`mk::hours()`) in every probe; the injector `tools/inject/unpause.mm` toggles the pause by posting the space key to the game window (no mouse), so time-based tests can be run and the game paused again.

## Another session can wipe the build directory (2026-11-26)
Two Claude sessions (or the owner) working in this folder can run `./hoi4nf build` while a test is running: it recreates `build/game/modkit`, the plugins folder and `modkit.log` vanish (the running game keeps writing to a deleted file, nothing can be read) or the game starts without plugins. Before and after a start check `ls build/game/modkit` (needs `plugins`, `mods`, `modkit.log`), the plugin load lines (`1 dylib(s)` / `loaded (N hook(s))`) and the hook count; run `./hoi4nf install` after a `build`. Ask the owner that nobody builds during a test.

## Game functions that index tables by id have no bounds check (2026-11-26)
`FUN_101277ac0` (country by id) reads `table[id]` with no check; an id read through a stale pointer right after loading a save crashed the game (SIGSEGV at `0x101277bf7`, about 5 s after the load). Validate every id that comes from memory (`ship_in_port` now rejects owners outside 1..4095) before passing it to a game lookup.

## Fix the data before writing a hook (2026-11-26)
The blank space in the "Plan Raid" window, the lone map icons and the repeated rows had one cause in the data: raid types with `target_type = building` create a target per province. Moving seven raid types to `state = { ... }` removed 68 lone icons with no native code. Before hooking the window, count what the data produces (dump tool `plugins/missile-system/dev/inject/raidicons.cc`) and see whether the data can be changed.

## Read the AI before adding code for it (2026-11-26)
The first guess was that the AI never fills ships. Two readings (`aiscan.cc`, 22 game days apart) showed that the engine already refills AI wings from the stockpile, that the gaps were the empty marked types without stock, 109 bases with no wing, one wing per ship and a one-factory production. Each gap needed a different fix (data, native wing creation, strategy values). A probe that dumps every country once costs 30 ms and answered five questions.

## Prove a game command for another country with ONE object first (2026-11-26)
`dev/inject/aicreate.cc` posts one command for one ship; the first version crashed the game, the second proved the queue accepts a command for an AI country. The module was written only after that. A bad argument in a loop would have crashed the game on the first daily tick of a start.

## Force the situation that the feature needs (2026-11-26)
AI raids need a war. A debug on_action that reacts to a global flag set from the injector (`dev/mod/zz_mk_dbg_war.txt`, `dev/inject/setflag.cc`) started three wars in a loaded save, showed the raids in 100 real seconds and also exposed a waste (20 missiles on a target that needs 40 hits per level). Back up the autosave first and remove the debug script afterwards.

## Stock is shared between land and ship launchers (2026-11-26)
Missiles given at the start were taken by land launchers first. Giving more stock does not give ships priority; decide whether that matters before adding priority code (the owner wanted the AI to fill over time).

## 2026-11-27: an injector that calls a game function with an idle raid manager crashed the game again
`dev/inject/airmodel.cc` called `FUN_101551dd0(unit, country, type)` and `strike::dist_from_base(.., mgr+0x58)` while the raid manager was idle (step 0, type 0): SIGSEGV in `nf_inject_main`. The same rule was already in `docs/missile-raids.md` (probes that call game functions need an active raid). Rule: an injector that uses `mgr+0x50` / `mgr+0x58` must first check `step == 1` and a valid type pointer and return otherwise (done in `airmodel.cc`); do the check before the first game call, not after.

## 2026-11-27: do not hand a fix to the owner before checking the window you did not mean to change
The launcher wing window shares its gui and its hooks with the aircraft window. Four rounds were spent because each fix was tested only on the launcher side. Before asking for a run: (1) list every window that uses the same gui/hook, (2) for each hook say what it does when the window is not yours, (3) diff any copied `.gui` against the MD copy (`Millennium-Dawn/interface/`), (4) when a symptom survives a fix, bisect (remove the gui, or set `MK_WW=off`) instead of guessing again. Details: `docs/missile-wing-window-research.md` section 12.

## 2026-11-27: a lookup that gates behavior must be proven, not assumed
`builder_window` read `**builder`; the decompile showed `*builder` is the window. The wrong lookup returned 0, which silently closed the gate. Log the result of a lookup the first time it runs and compare with the decompile.

## 2026-11-27: hiding a container does not hide its children
Hide each icon/text. Test the hide on another window and look at it (the owner's screenshot showed my bars in aircraft windows).

## 2026-11-27: find out where the game really loads a file from before editing it
The salvo panel was "fixed" three times in `submod-missile-vls/` while the game loaded `/Users/caue/Workspace/md-expansion`. Check the loaded mod path (`~/Documents/Paradox Interactive/Hearts of Iron IV/mod/*.mod`) and `diff -q` the copy before claiming a UI change is done. Skill `hoi4nf-deploy-mod`.

## 2026-11-27: read the owner's data field instead of guessing a rule
The aircraft picture was guessed per archetype twice (two wrong results, four restarts). One read-only probe showed the model path at `variant+0x440`. When the owner says "per model", dump the object first.

## 2026-11-27: a screenshot of the old version is not a failure of the new one
The game showed the previous layout because it had started before the files were copied. Compare file times with the start time before analysing a screenshot.

## 2026-11-27: running `install` with the game open destroys the log you need
The running game keeps writing to an unlinked `modkit.log`. Install, restart, then read.

## 2026-11-27: diff the owner's re-exported screen against the loaded one before touching code
Names, positions, element types and parents. It found elements dropped outside the window, buttons turned into icons and stale positions before any run.
