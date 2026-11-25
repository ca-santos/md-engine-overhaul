# Manifest reference

## `plugins/<id>/plugin.json`
| Field | Required | Meaning |
|---|---|---|
| `id` | yes | lowercase letters, digits and `-`; must equal the directory name |
| `name` | yes | human readable name |
| `version` | yes | plugin version (semantic) |
| `description` | no | one or two sentences |
| `activation` | yes | `always`, `requires_mods` or `manual` (`always` is reserved for pass-through infrastructure like `shared` or non-gameplay tools) |
| `requires_mods` | for `requires_mods` | list of mod names (all must be enabled); matches `name="..."` of the `.mod` descriptor or the file stem |
| `sources` | yes | list of source files relative to the plugin directory (`.cc`, `.c`, `.mm`); each becomes one dylib |
| `hooks` | yes | hook list file, normally `hooks.tsv` |
| `game_builds` | recommended | supported builds `{os, arch, uuid}`; informational today (the loader checks the UUID globally), enforced per plugin in a later step |
| `reference` | no | path of the detailed documentation |

## `plugins/<id>/hooks.tsv`
Tab separated, `#` starts a comment: `<hook name>\t<address>`. The name is `[a-z][a-z0-9_]*` and must match the `MK_HOOK(<name>, ...)` symbol; the address is `0x` plus 6 to 9 hex digits, unslid. Names and addresses must be unique across core and all plugins.

## Optional exports of a plugin dylib
- `int nf_selftest(char *msg, size_t cap)`: self-test, see `architecture.md`.
- `mkhook_<name>` and `mkhook_orig_<name>`: a hook and its original-function pointer.

## `core/hooks.tsv`
Same format, for core mods (today only `ext_cmds`).

## `local/local.json` (not versioned)
`{ "force_active": ["id", ...] }` plugins to load regardless of the playset (development).

## `build/game/modkit/plugins.runtime` (generated)
`plugin<TAB>id<TAB>activation<TAB>dylib dir<TAB>mod1|mod2` and `force<TAB>id`. Written by `./hoi4nf install`; read by the loader.
