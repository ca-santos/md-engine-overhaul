# Shared plugin (`plugins/shared/`)

Owner rule (2026-11-25): do not modify another plugin directly when two plugins need the same engine hook, UI container, or helper utility. Put shared hooks and utilities in `plugins/shared/` instead, so feature plugins stay decoupled and can be enabled independently.

## Design
- **Manifest (`plugins/shared/plugin.json`)**: `activation: "always"`. `tools/nf_plugins.py runtime` sorts `shared` first in `plugins.runtime`, so `shared.dylib` is `dlopen`ed before every other plugin.
- **Pass-through when unused**: every hook calls the original game function and dispatches to registered listeners only if any plugin registered one. If no feature plugin is active, `shared` changes nothing in the game.
- **Client bridge (`plugins/shared/include/nf_shared.h`)**: added automatically to `-I` by `tools/nf_plugins.py compile`. Resolves `../shared/shared.dylib` relative to the caller's dylib via `dladdr` + `dlopen(..., RTLD_NOLOAD | RTLD_NOW)` (because `loader.c` loads plugins with `RTLD_LOCAL`). Safe no-op if `shared` is inactive.

## Shared hooks currently hosted
| Hook | Address | Dispatcher callbacks |
|---|---|---|
| `idle_tick` | `0x1007a95b0` | `nf::shared::on_idle(void (*)())` (post-original) |
| `ui_tf_ctor` | `0x101e13200` | `nf::shared::on_tf_ctor(void (*)(uintptr_t entry, uintptr_t cont))` |
| `ui_tf_refresh` | `0x101e1a360` | `nf::shared::on_tf_refresh_pre(...)` and `on_tf_refresh(...)` (post-original) |
| `ui_row_ctor` | `0x101de55c0` | `nf::shared::on_row_ctor(void (*)(uintptr_t row, uintptr_t cont))` |
| `ui_row_refresh` | `0x101de88e0` | `nf::shared::on_row_refresh(void (*)(uintptr_t row, uintptr_t ship))` |
| `ui_row_tooltip` | `0x101de71d0` | `on_row_tooltip_pre(...)` (return true to override) and `on_row_tooltip_post(...)` (return true if appended) |
| `ui_mapmode` | `0x10081a1c0` | `nf::shared::on_mapmode(void (*)(uint32_t mode))` (pre-original) |

## Shared GUI & memory helpers
- `nf::shared::rd`, `nf::shared::vfn`, `nf::shared::find_in`
- `nf::shared::bind_button`
- `nf::shared::set_visible` (vfn `+0x78`/`+0x80`) and `nf::shared::show_widget` (vfn `+0x78`/`+0x80` + flag `0x10` at `+0x65`)
- `nf::shared::set_text`, `nf::shared::loc`

## Verification
- Console command: `mk_shared` prints listener counts per hook.
- Self-test (`nf_selftest`): checks the helper function addresses (`0x101e1b900`, `0x10281c840`, `0x1029624a0`) are readable inside the executable.
