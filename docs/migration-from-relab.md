# Migration from `re-lab/modkit`

`re-lab/modkit` stays as it is and keeps working. It is the research workbench (probes, observer sessions, test scripts, saves backups). `hoi4-new-features` is the product-shaped version.

| re-lab/modkit | hoi4-new-features |
|---|---|
| `modkit` bash CLI, one flat `mods/` directory, profiles (`profiles/*.mods`), hook files per research topic | `hoi4nf`, core mods + plugins with manifests, merged hook list, activation rules |
| `src/loader.c` loads every `mods/*.dylib` | `core/src/loader.c` loads core mods always and plugin dylibs only when the activation rule holds |
| `mods_src/phaseN_*.cc` (phase numbers are history) | `plugins/missile-system/src/*.cc` (same code, same phase numbers in log lines `P10`..`P31`), `plugins/peace-safeguard`, `plugins/dev-research` |
| `hooks/*.tsv` (launcher, combat_probe, ui, ...) | one `hooks.tsv` per plugin, `core/hooks.tsv` |
| `profiles/uifeature.mods` | `local/local.json` `force_active` (dev) and the playset (players) |
| `tools/observer_session.sh` (relaunch on load hang, screenshots, keys) | still in re-lab; it drives the re-lab build. Port to `hoi4nf` is a step 2 item |
| `types/generated/defines_storage.h` | `core/include/defines_storage.h` (copy; regenerate with re-lab's tool) |
| `out/hoi4_index6.tsv` (Ghidra function index) | still read from `re-lab/out/` (`NF_INDEX`) |

## What changed in the code
- Only the loader (plugin directories, playset gating, English log messages) and the include path of `defines_storage.h`. Plugin sources are copies of the re-lab sources; behaviour is identical when the plugin is active.
- `phase18_navprobe.cc` lost its `nav_mapmode` hook (the production Back button uses `ui_mapmode`).
- The two test mods of the first phases (`replace_round`, `shadow_conv`) and the early probes were not carried over.

## Both builds side by side
Each has its own `build/game` mirror (APFS clones). They can coexist; do not run both games at once. `re-lab/modkit/modkit` skips the `hoi4-new-features` folder when it clones the game root, so the two builds do not nest.

## Which one to use
Use `re-lab/modkit` for research sessions that need its scripts (observer sessions, probes). Use `hoi4-new-features` to play with the features and to develop plugins. Fixes to plugin code should be made in `hoi4-new-features/plugins/...` and, until the re-lab scripts are ported, copied back if a research session needs them.
