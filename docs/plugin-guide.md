# Writing a plugin

## 1. Scaffold
```
./hoi4nf new-plugin my-feature
```
Creates `plugins/my-feature/` with `plugin.json`, `hooks.tsv`, `src/my_feature.cc` (a console command example) and `README.md`.

## 2. Decide the activation
- A feature that changes gameplay belongs to a mod: `activation: "requires_mods"` with the exact `name` of the submod in `requires_mods`.
- A developer tool: `manual`.
- A harmless utility (only acts when the user types a command): `always`.

## 3. Find the game function to hook
Use the skill `hoi4nf-find-function` (workflow: Ghidra export in `re-lab/out/src`, string anchors, logging probes with a backtrace, differential checks in a probe session). Record each finding in the plugin README with its evidence level (Confirmed / Inferred).

## 4. Declare and write the hook
`hooks.tsv`: `<hook name><TAB><0xaddress>` (unslid address from the Ghidra export; the loader adds the slide).
```cpp
#include "mk_sdk.h"
extern "C" {
MK_ORIG(my_hook, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(my_hook, uintptr_t, (uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d, uintptr_t e, uintptr_t f)) {
    uintptr_t r = mkhook_orig_my_hook(a, b, c, d, e, f);   // run the original first or last, as the feature needs
    // ... your logic; read memory with rd(); never dereference an unvalidated pointer ...
    return r;
}
}
```
Rules: guard every pointer read; keep hooks fast; do not take locks that the game thread may hold; log with `mk_log`; use a budget counter so a hot hook does not flood the log (a hook can run 70 times per second).

## 5. Console commands
`MK_COMMAND(id, "mk_name", "help text", mk::NoArgs / mk::TakesArgs) { ... reply.say(...); }` (see `core/include/mk_sdk.h`). The command table is created by `mk_core`.

## 6. Build and test
```
./hoi4nf check && ./hoi4nf build && ./hoi4nf install && ./hoi4nf run --yes -- -continuelastsave
```
Force the plugin while developing (`local/local.json`). Read `modkit.log`. For visual features use the in-process driver of the `dev-research` plugin (screenshots and key presses; see the skill `hoi4nf-probe-session`).

## 7. Self-test (recommended for any plugin that reads game structures)
Export `extern "C" __attribute__((visibility("default"))) int nf_selftest(char *msg, size_t cap)` in one of the plugin's sources (the missile plugin's is at the end of `phase10_launcher_capacity.cc`). It runs at load time, before the game state exists, and must only read the executable image and static storages. Return 0 when ok, non-zero with a message when the build does not match; the plugin is then disabled instead of crashing the game.

## 8. Before declaring it done
- README of the plugin: what it hooks and why, settings, verified vs not verified.
- No hook shared with another plugin (`./hoi4nf check`). Use `plugins/shared/` (`nf_shared.h`, skill `hoi4nf-shared-hooks`) for hooks or GUI helpers shared across plugins.
- Test with the plugin active and inactive (`NF_DEACTIVATE`): the game must behave as before when inactive.
- Document environment variables (name, default, meaning).
