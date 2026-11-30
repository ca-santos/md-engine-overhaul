# air-overhaul: dev folder (diagnostics, lab scripts, injector snippets)

Diagnostics and tests for `air-overhaul` live here and are kept across features (owner decision 2026-11-23).

## Layout
- `ao_dev.inc`: included inside `src/air_overhaul.cc`; provides `ao_diag_log` / `NF_AO_DIAG=1` hourly orbit summaries and `mk_ao_dump()`.
- `inject/`: injector snippets run with `./hoi4nf inject plugins/air-overhaul/dev/inject/<file>.cc`:
  - `awacs_probe.cc`: dumps `mk_ao_dump()` and inspects player AWACS wing count, wing size, IC cost, range, and air superiority.
  - `ao_war_inspect.cc`: read-only lookup of `VEN` tag, air wings, and `WarGoalTypeDatabase`.
  - `ao_war_p2.cc`: Phase 2 war test driver (`BRA -> VEN` war declaration, disables AI, assigns `VEN` fighter wings to orbit regions to test evasion and `enemy_in_orbit=1` interception).
  - `ao_combat_dbg.cc`, `ao_combat_dbg2.cc`, `ao_combat_dbg3.cc`: read-only inspection of `CAirMission` paths, damage (`+0xb0`), `CCountryAirData` region lists, and aircraft `air_attack`/`air_defence`/`speed` stats.
- `labs/`: automated game verification scripts.
