# Balance data files

Rule (owner, 2026-11-27): every balance table and every tunable number of a plugin lives in a data file next to the plugin, not in the C++ source. The owner edits numbers without a rebuild, the numbers are readable and reviewable as data, and the wiki and the docs can print them from the same file. Skill: `hoi4nf-balance-data`.

## Where
- One file per plugin: `plugins/<plugin-id>/data/balance.json`. `./hoi4nf install` copies `plugins/<id>/data/` to `<modkit>/plugins/<id>/data/` (already done by `tools/nf_plugins.py compile`), next to the dylibs.
- Exception kept as it is: `plugins/amphibious-ops/data/meu_config.json` is the balance/configuration file of amphibious-ops (it existed before this rule; it uses the same loader conventions). A new plugin with numbers creates `balance.json`.
- A plugin with no tunable numbers has no file (`shared`, `crash-watch` today).

## Format
- JSON object, `"version": 1`, one section per feature (for example `"air_launch"`). JSON has no comments: notes go into keys that start with `_` (`"_about"`), which the loaders skip. Numbers are plain numbers; a table by level is an array in level order.
- Keys must be stable names from the game data (module names, equipment names, raid type names), not display texts; a display text can be added as `"name"` for people.
- A missing file, a missing key or an array of the wrong length is NOT an error for the game: the code keeps its compiled DEFAULTS (kept in the source as the fallback and as the documentation of the original numbers) and writes one line to `modkit.log` (`P70 balance.json ...`).

## How the plugin reads it (`plugins/shared/include/nf_balance.h`, `nf_json.h`)
- `nf::DataFile` + `nf::data_refresh(file, plugin, "balance.json", anchor)`: finds the file, parses it with the shared JSON parser (`nf_json.h`, moved from `amphibious-ops/meu_json.h`, namespace `nf::json`; `amph::json` is an alias), and reloads when the mtime/size changed (checked every 2 s at most). `generation` goes up at every load, so derived tables are rebuilt only then.
- Lookup order: env `NF_DATA_DIR/<file>`, then the owner's override `~/Documents/Paradox Interactive/Hearts of Iron IV/nf_data/<plugin>/<file>` (a file there wins over the installed one; delete it to go back), then the `data/` directory next to the dylib (found with `dladdr` on an address of the plugin).
- Editing the installed copy (`build/game/modkit/plugins/<id>/data/balance.json`) or the override takes effect the next time the plugin asks for the tables (open the window again); no restart. The source file in `plugins/<id>/data/` is what is committed: copy a tested change back (or edit the source and run `./hoi4nf install`).
- An injector snippet is not in the plugin directory: set `NF_DATA_DIR` to the installed `data` directory (see `plugins/missile-system/dev/inject/planecap.cc`), and compile with `-I plugins/shared/include` (done by `./hoi4nf inject`).

## Migrated so far
| Plugin | File | Section | What |
|---|---|---|---|
| missile-system | `data/balance.json` | `air_launch` | missiles per slot by module and level (land and carrier fuselages), cap per aircraft by fuselage size, families cruise / hypersonic / ballistic / nuclear (`mk_airstrike.h`; plan and owner decisions: `missile-air-launch-plan.md`). The nuclear family is ready but every number is 0 |
| missile-system | `data/balance.json` | `strike` | salvo strength (`ref_attack`, `ref_speed`, speed bonus, `full_ratio`), SAM / interceptor duel (`defence`), building damage (`hits_per_level` by raid type, default, level cap), the economic target list (`mk_strike.h`, `strike::tune()`; since 2026-11-27) |
| missile-system | `data/balance.json` | `ai_wings` | wings the AI gives its launcher ships: cells per wing, wings per base, wings per step, nuclear deterrence (`mk_aiwings.h`; the export `mk_ai_wings_max` overrides the file when above 0) |
| amphibious-ops | `data/meu_config.json` | (whole file) | roles, thresholds, recipes, effects (older file, same conventions) |

## Still in the C++ source
Operational limits that are not gameplay balance: the pace of `aiw::step` and `world_step` (countries per tick, time budgets, commands per tick), UI geometry, the engine layout offsets. The stat slot numbers (`S_RANGE` ...) are engine facts.

## Checklist when adding a number
1. Is it a gameplay number (damage, capacity, range factor, cost, chance, threshold)? Then it goes to the file; layout offsets, hook addresses and engine facts do not.
2. Add the key to `plugins/<id>/data/balance.json` with a `_about` that says where it is used and the unit.
3. Keep the old value as the compiled default; read the file through `nf::data_refresh`; log once when loaded or when a key is ignored.
4. Test: the value as installed, a changed value, a broken file (must fall back and log). `./hoi4nf install` copies the file.
5. Record the owner's decision (with the date) in the feature doc, not in the C++ comment.
