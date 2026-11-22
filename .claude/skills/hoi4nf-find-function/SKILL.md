---
name: hoi4nf-find-function
description: Locate and validate the game function or object field that implements a behaviour in the Hearts of Iron IV executable, so it can be hooked. Use before writing a hook, when a hook fires on the wrong path, or when a game update moved things.
---

> Process rule: read `hoi4nf-research-before-test` first. Exhaust the code search, then run one batched test; do not test one guess at a time.

# Find a game function

Facts already known are in `docs/engine-facts.md`: check there first (offsets, GUI patterns, selection, combat, stockpile).

## Static first (no game run)
1. The Ghidra pseudo-C export is in `re-lab/out/src/{class,named,anon}/*.c` (one file per address prefix, functions marked `// ==== <addr> FUN_<addr>`); the function index is `re-lab/out/hoi4_index6.tsv`.
2. Anchor on strings that must exist: grep the pseudo-C for a GUI element name, a console command, an error message or an effect keyword (`grep -n '"back_from_ship_list"' re-lab/out/src/anon/*.c`). The function that calls the lookup with that string is usually the builder or the refresher of that screen.
3. Follow callers/callees by grepping `FUN_<addr>`. Prefer small functions with clear arguments. A function whose first bytes are a normal prologue (`55 48 89 e5 41 57`, at least 6 bytes of whole instructions) can be hooked; others are refused by the patcher.
4. Class hints: `re-lab/types/classes/`. Script keywords and effects: `re-lab/tools/script_effects_triggers.tsv`; console commands: `re-lab/tools/console_commands.tsv`.

## Runtime evidence (only when static reading is not enough)
Use the skill `hoi4nf-probe-session`: a logging-only hook with the six-argument pass-through pattern prints the first calls (arguments, a short `backtrace()`), so you learn who calls the function and with what. Group as many questions as possible in one session; a session costs the user time.

## Validate before relying on it
- Confirm the object layout with several instances (vtable inside the executable, plausible counts).
- Confirm the function runs on the path you care about (the first handler you find is often the wrong one: compare the backtrace with the user's action).
- Record each finding with an evidence level (Confirmed / Inferred) in the plugin README or `docs/engine-facts.md`.

## Typical mistakes seen in this project
Hooking the wrong click handler (use a backtrace), calling a tooltip-owner registration on an incompatible owner (crash), assuming a freshly built popup shows its state (it is built once; state must be reapplied), flipping a base kind in place (corrupted a country list and crashed the daily update).
