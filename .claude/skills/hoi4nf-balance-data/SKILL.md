---
name: hoi4nf-balance-data
description: Keep balance tables and tunable numbers of a plugin in an external data file (plugins/<id>/data/balance.json) instead of C++ source: format, loader (nf_balance.h), defaults, reload, test. Use whenever a feature has a table of numbers, a level or year table, capacities, caps, damage or range factors, or the owner gives balance values.
---
# Balance data in files

Full rule and reference: `docs/balance-data.md` (read it once). Loader: `plugins/shared/include/nf_balance.h` and `nf_json.h`. Sections today in missile-system: `air_launch`, `strike`, `ai_wings` (`strike::tune()` in `mk_strike.h` reads the last two; `mk_airstrike.h` `tables()` the first). Working example: `plugins/missile-system/src/mk_airstrike.h` (`tables()`) with `plugins/missile-system/data/balance.json`.

## Do this
1. **Every gameplay number goes to the plugin's file**, `plugins/<plugin-id>/data/balance.json`, one file per plugin (amphibious-ops keeps `meu_config.json`). Tables, caps, factors, thresholds, per-level values, per-family values. Not in the file: hook addresses, struct offsets, UI geometry.
2. JSON, `"version": 1`, one named section per feature. Notes in `"_about"` keys (JSON has no comments). Key names are the game's names (module, equipment, raid type); add `"name"` for the display text.
3. In the source keep the old numbers as **compiled defaults** (fallback when the file is missing, a key is absent or an array has the wrong length) and read the file with `nf::data_refresh(df, "<plugin>", "balance.json", (void *)&some_function)`; rebuild derived tables only when `df.generation` changed; log one line (`P70 balance.json ...`) on load or failure. Never crash or refuse to work because of the file.
4. `./hoi4nf install` copies `data/` next to the dylibs; no `build` needed for a number. Editing `build/game/modkit/plugins/<id>/data/balance.json` takes effect when the window is opened again (mtime check every 2 s). The committed copy is `plugins/<id>/data/balance.json`.
5. Test three states: as installed, one number changed, a broken file (falls back and logs). An injector snippet sets `NF_DATA_DIR` to the installed `data` directory.
6. When the owner sends a table in chat: transcribe it into the file (keep the owner's level and family layout), recompute the checks he gave (aircraft totals, real-life comparisons) and report differences; write the decision with its date in the feature doc (`docs/...`), and link the file instead of repeating the table in the doc when it is long.
7. The wiki and the docs read the numbers from the file (`tools/wiki_tables.py` for the player wiki), never retype them.

## Traps
- A number moved into the file must keep its value; do not "fix" it during the move.
- `nf::json` has no comments, no trailing commas.
- The owner override (`~/Documents/Paradox Interactive/Hearts of Iron IV/nf_data/<plugin>/<file>`) wins over the installed file: check it when a changed number seems ignored.
- A key the code does not know is ignored silently apart from the load log; spell module and equipment names exactly as in the game data.
