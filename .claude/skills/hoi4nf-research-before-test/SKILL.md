---
name: hoi4nf-research-before-test
description: Mandatory process before any in-game run for the native plugins: exhaust the code search first, then run ONE batched test that covers every plausible cause. Use before writing a probe, before restarting the game, before asking the owner to look at anything.
---
# Research the code first, then test once with everything

Why this skill exists: on 2026-11-22 the amphibious chips took about 40 game restarts. Each run costs 4 to 5 minutes (about 85 s to load the save, 20 to 30 s to settle, the steps, the measuring time) and the owner pays for every one. Most runs tested one guess. The causes were found by reading code (the pooled counter items, the second counter class, per-widget tooltips, the organisation clamp in `FUN_100080bd0`) or by one broad measurement, never by the narrow guesses.

## Rule 1: extensive code search before any run
Do all of this first and write down what was found (Confirmed / Inferred / Not found):
1. **The class and its tables.** Find the constructor, the vtable and the binding function of every class involved. Read the vtable from the binary (a short Python script over the Mach-O segments, see `docs/amphibious-engine-notes.md` section 14) instead of guessing slots. Two classes can share one gui skin (`CUnitCounterItem` and `CNavalMissionUnitItem`).
2. **Who writes and who reads the value.** For a number that looks wrong, search the defines (`common/defines/*.lua`, the game and the mod) for the rule that could produce it, find the define's global (the Lua reader function stores a pointer), then list the code that reads that global (`refs.py`-style scan for RIP-relative references). The reader is usually the function to hook.
3. **The tooltip and the UI of the thing.** A tooltip handler, a refresh function and a constructor binding each decide something different; read all three.
4. **Disassemble what the decompiler lacks.** Some handlers are missing from the decompiled listing. `lldb -b -o "disassemble -s <addr> -c N" <binary>` works on the patched copy (the first instruction of a hooked function is the hook jump).
5. **Search the engine's own examples** (other plugins, `phase16_ui.cc`, the lessons) for a recipe before inventing one.
6. If an owner screenshot or a log line contradicts the model, stop and re-read the code that produces it before running anything.

Only when this is exhausted and the cause is still open, write a test. Say in the reply what was searched and not found.

## Rule 2: one batched test per question
A test is expensive, so a test must answer every open question at once:
- List every plausible cause first (at least 5 when you do not know). Instrument **all** of them in the same build: log changes of every candidate field, every hook entry, the class of every object seen, the state of every flag.
- Prefer a broad dump over a narrow probe: scan the object and its pointed objects for fields that change, log every item the hook sees with its class, run the diagnostic call for every candidate item. A broad scan that costs 5 s once is better than five runs.
- Put several scenarios in one run: port and sea, stationary and sailing, one division and many, paused and running at top speed. Take window captures at each step.
- Make parameters exported globals (`volatile int mk_...`) so alternatives are switched by the injector without a rebuild.
- Check before the run, not after: the plugin loaded (`modkit.log` shows `1 dylib(s)` and `hook <name> -> plugin ...` for every hook, and the expected hook count), the right build is installed (`./hoi4nf build` when `hooks.tsv` changed, `install` only for source changes), no old `hoi4` process (state `TX` under a debugger needs `pkill -9 debugserver` then `kill -CONT`), the save and `continue_game.json` restored.
- After the run, read **all** of the output before the next change. Do not start another run for one more field; add it to the next broad run together with whatever else is still unknown.

## Rule 3: the owner is not a test bench and the mouse is not yours
- Verify yourself with the log, the injector and a window capture of the game (`screencapture -l <window id>`, see `plugins/amphibious-ops/dev/labs/amph_lab11.sh`). The UI driver (front, scroll, click, shot) takes the owner's mouse: do not use it while the owner works.
- Ask the owner for one final confirmation of what only a person can judge, and say exactly what to look at. Never ask for a test of a hypothesis.
- When the owner reports a problem, first reproduce it in your own run (including the state it needs: sailing, top speed, the right map view) and measure it. A measurement taken at the same point where your own repair runs cannot see what the UI sees.

## Checklist before pressing run
- [ ] Code search done and written down (what was found, what was not found).
- [ ] Every plausible cause is instrumented in this build.
- [ ] All scenarios are in one script; captures at each step.
- [ ] `build` or `install` as the change requires; hook count and plugin load verified in the log.
- [ ] No leftover game process; saves restored.
- [ ] I know what each possible output would mean and what I do next for each.

## Keep what you wrote for the test (owner decision 2026-11-23)
The batched probe, its flow-injector commands and the lab script are kept in `plugins/<plugin>/dev/` after the feature works. Reuse and extend them for the next question before writing new ones.

## Rule 4 (added 2026-11-27): shared windows and the "double check" the owner asks for
When a change touches a window, gui or hook that other features use (the aircraft "Create new Air Wing" window shares everything with the launcher one):
1. List the other users of the same gui file and hook, and write what each hook does for them.
2. Diff any copied `.gui` against the Millennium Dawn copy, not only the vanilla one.
3. Prove every lookup used as a gate (log its result once; compare with the decompile).
4. Check that a hide really hides (children, not only the container) on a window that is not yours.
5. If a symptom survives one fix, stop fixing: bisect (remove the gui; `MK_WW=off`) or ask the owner a multiple choice question about the exact symptom.
Cost of skipping this on 2026-11-27: five restarts and an angry owner. See `docs/missile-wing-window-research.md` section 12.
