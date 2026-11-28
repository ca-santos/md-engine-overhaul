---
name: hoi4nf-add-plugin
description: Create or modify a native plugin in hoi4-new-features (scaffold, plugin.json, hooks.tsv, build, install, test with the plugin active and inactive). Use when adding a feature that needs native code, or changing a plugin's hooks, activation rule or settings.
---

# Add or change a plugin

Read `docs/plugin-guide.md` and `docs/plugin-manifest.md` first; `docs/architecture.md` explains why hooks are written into a copy of the executable.

## Steps
1. `./hoi4nf new-plugin <id>` (lowercase, digits, `-`). It creates `plugins/<id>/{plugin.json,hooks.tsv,README.md,src/<id>.cc}`.
2. Numbers: if the feature has balance tables or tunable numbers, put them in `plugins/<id>/data/balance.json` (one file per plugin, copied by `./hoi4nf install`, read with `nf_balance.h`; skill `hoi4nf-balance-data`, `docs/balance-data.md`), with the old values as compiled defaults. Not in C++ source.
3. Pick the activation: gameplay feature -> `requires_mods` with the exact descriptor `name` of its submod; developer tool -> `manual`; harmless console utility -> `always`.
3. Find the target functions with the skill `hoi4nf-find-function`. Add one line per function to `hooks.tsv` (`name<TAB>0xaddr`). A function can have only one replacement across ALL plugins: run `./hoi4nf check`.
4. Write `MK_ORIG` and `MK_HOOK` in the source. Always call the original unless the feature intentionally replaces it. Guard every pointer read with `rd()` (mach_vm_read_overwrite). Cap logging with a counter.
4b. If the plugin reads game structures, export `nf_selftest` (see `docs/plugin-guide.md` section 7): vtables inside the executable, plausible storages; it runs at load time, before the game state exists.
5. `./hoi4nf check && ./hoi4nf build` (needed after ANY hook list change) `&& ./hoi4nf install`.
6. Force the plugin for development in `local/local.json` (`force_active`). Test twice: active, and with `NF_DEACTIVATE=<id>` (the game must behave as vanilla). Check `build/game/modkit/modkit.log` for `plugin <id>: ACTIVE|inactive` (or type `mk_status` in the game console).
7. Update the plugin `README.md` (what it hooks and why, settings, verified vs not verified, evidence levels) and `docs/verification-log.md`.

## Pitfalls
- `hoi4nf install` warns when the merged hook list differs from the last build: run `build` again, otherwise new hooks never run.
- Hooks run on the game's threads at high frequency; no blocking, no unbounded logging.
- Real missiles/stockpile changes in tests alter the save: back it up first.
- Do not hook a function another plugin or the core already hooks, and do not modify another feature plugin directly to share hooks or UI containers. Use `plugins/shared/` (`nf_shared.h`, skill `hoi4nf-shared-hooks`) to dispatch shared hooks and host shared GUI helpers.

## Diagnostics and tests stay in the plugin (owner decision 2026-11-23)
Keep a plugin's diagnostics, lab scripts and injector snippets after the feature is finished: new features reuse them. Layout: `plugins/<plugin>/dev/` with a `README.md`, `*.inc` diagnostic entry points included at the end of the plugin source inside `extern "C"`, `inject/` (flow injector and probes) and `labs/` (automated game sessions). Production code keeps only small `volatile int` switches. Example: `plugins/amphibious-ops/dev/`.
