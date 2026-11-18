---
name: hoi4nf-port-platform
description: Plan or implement support for another operating system or another game build - string-anchored function discovery, signature files, ABI shims, offset self-tests, loader per platform. Use when asked to make the native layer work on Linux or Windows, or to survive a game update.
---

# Port to another platform or build

Read `docs/platform-notes.md` and `docs/roadmap.md` (steps 3 to 5) first.

## Order of work
1. **Prove the cheapest signal.** On the new executable check: architecture, compiler and standard library (string layout, vtable layout), calling convention, whether run-time inline hooking works. Probe with a tiny loader that only logs.
2. **Function index.** Analyse the new executable (Ghidra export like `re-lab/out/`). Do not assume addresses or layouts from macOS.
3. **Anchor discovery.** For each hook write a recipe: anchor string, how to reach the function, expected prologue. Store results in `signatures/<os>/<build>.json`, separate from code. Validate uniqueness (the signature must match exactly one place).
4. **ABI shims.** Wrap game calls, memory reads and string setting; plugin code must not use `mach_*` or System V assumptions directly.
5. **Loader.** Linux `LD_PRELOAD` (or a copy patcher), Windows proxy DLL. Keep the plugin manifest, activation and logging identical.
6. **Self-tests.** Each plugin validates its offsets after the game state exists; a failure disables that plugin only and logs why.
7. **First plugin to port:** `peace-safeguard` (small), then the pieces of `missile-system` that do not depend on layouts you have not verified.

## Acceptance
Same hook list resolved on the reference build by anchors alone; the loader refuses unknown builds with a message; `./hoi4nf test` green; a real start logs the plugin decisions; verification log updated.

## Do not
Recompile the game (see `docs/platform-notes.md`); publish addresses of builds you did not analyse; copy game code into the repository.
