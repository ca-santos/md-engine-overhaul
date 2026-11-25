---
name: hoi4nf-shared-hooks
description: Move or add engine hooks and GUI utilities that multiple plugins share into plugins/shared/ instead of coupling feature plugins directly. Use when two plugins need the same game function, UI container/tick, or helper code.
---

# Shared hooks and cross-plugin functionality

Owner rule: never modify another feature plugin directly just to piggyback on its hooks or call its code. Shared hooks and shared utilities live in `plugins/shared/` (`docs/shared-plugin.md`).

## When to use `plugins/shared/`
- A second plugin needs an engine function already hooked by another plugin (`./hoi4nf check` forbids duplicate hook addresses across plugins).
- A new hook is a natural extension point (main loop tick, map mode change, task force / ship row / division designer UI ctor/refresh/tooltip, save/load).
- GUI or memory helper logic is reused by more than one plugin (button binding, show/hide widget, localisation lookup, `set_text`).

## Steps to consume an existing shared hook
1. `#include "nf_shared.h"` (automatically on `-I` via `tools/nf_plugins.py compile`).
2. Register your static callback in a `__attribute__((constructor))` function using `nf::shared::on_<hook>(...)`.
3. Never assume another feature plugin is loaded; `nf::shared` returns `false` cleanly if `shared` is inactive.

## Steps to promote a hook from an existing plugin (or add a new shared hook)
1. Check `plugins/*/hooks.tsv` to confirm whether another plugin already hooks the address.
2. Add the hook entry (`name<TAB>0xaddr`) to `plugins/shared/hooks.tsv`, and remove it from the original plugin's `hooks.tsv` if migrating.
3. Add a thread-safe listener vector (`add_unique` + `snapshot`), `nf_shared_on_<hook>(...)` C export, and `MK_ORIG`/`MK_HOOK` dispatcher in `plugins/shared/src/shared.cc`.
   - Use **pre** and/or **post** callbacks if callers need to wrap the original (e.g. `on_tf_refresh_pre` + `on_tf_refresh`, `on_row_tooltip_pre` returning `bool` to short-circuit + `on_row_tooltip_post`).
   - Remember `hoi4nf-hook-safety`: snapshot the listener vector before calling listeners so no mutex is held across `mkhook_orig_*` or callbacks.
4. Add the typed wrapper `nf::shared::on_<hook>(...)` to `plugins/shared/include/nf_shared.h`.
5. Update the migrating plugin (if any) to register its callback via `nf::shared::on_<hook>` instead of `MK_HOOK`.
6. Update `docs/shared-plugin.md` and run `./hoi4nf check && ./hoi4nf test && ./hoi4nf build && ./hoi4nf install` (`hooks.tsv` changed, so `build` is mandatory).
