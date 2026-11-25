# shared: central hook dispatcher and UI helpers

Provides a single owner for engine hooks that multiple plugins need (`idle_tick`, `ui_tf_ctor`, `ui_tf_refresh`, `ui_row_ctor`, `ui_row_refresh`, `ui_row_tooltip`, `ui_mapmode`) and shared GUI utilities (`nf_shared.h`).

- **Activation:** `always` (loaded before other plugins in `plugins.runtime`).
- **Pass-through:** when no plugin registers a callback on a hook, the hook only calls the original function.
- **Console:** `mk_shared` prints listener counts per hook.
- **Documentation:** `docs/shared-plugin.md` and skill `hoi4nf-shared-hooks`.
