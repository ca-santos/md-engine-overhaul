# spectator-lab: dev folder (scenarios, injectors, autonomous labs)

All test scenarios, meters, and autonomous lab runners live here so future runs reuse the exact same validated pipeline.

## Layout
- `spectator_dev.inc`: C helper exports compiled into `spectator-lab` (`mk_spec_hours`, `mk_spec_player_country`, `mk_spec_observe_now`, `mk_spec_set_global_flag`).
- `mod/`: Temporary Clausewitz `on_actions` scripts staged into a submod ONLY for the duration of a lab run and removed by `trap cleanup EXIT`:
  - `zz_tw2030_10yr_sim.txt`: Compresses Peace -> Era 2 Hybrid/Proxy -> Cyber/Resources -> Era 3 Arms Race -> Era 4 Total War across `2000.01 - 2010.02` with half-yearly `TW2030_10Y` and `TW2030_WAR` log snapshots. Activated only when `tw2030_10yr_sim_active` is set.
  - `zz_tw2030_dbg_probe.txt`: Instant `tw2030_dbg_snapshot` and `tw2030_dbg_force_era4` probe for fast Era/War smoke labs.
- `inject/`: All runtime meters and controls (precompiled once per lab run into `.dylib`s for sub-second firing):
  - `observe.cc`: Enters observer mode via `ConsoleCmd_observe` (`0x10015b3f0`).
  - `clock.cc`: Reads `mk::hours()` and formatted calendar date.
  - `unpause.mm`: Posts Space + `'5'` to HOI4's `NSApp` event queue without touching the mouse.
  - `setflag.cc`: Sets any script-known global flag from `/private/tmp/nf_flag_name` for 30 game days.
  - `aiprod.cc`: Scans every country's production lines and missile factory allocation.
  - `aiscan.cc`: Scans every country's launcher bases, hangars, wings, and missile stockpiles (writes `/private/tmp/nf_ai_scan_<hour>*.tsv`).
- `labs/`:
  - `lib_spectator.sh`: Shared library for save/sidecar backup & restore, injector precompilation, crash detection, launch retries, and shutdown.
  - `lab_tw2030_10yr.sh`: Autonomous 10-year compressed spectator run with 14-day flag re-arming, 2-year `aiprod`/`aiscan` checkpoints, crash auto-restart at speed 5, and report generation.
  - `lab_tw2030_era_war.sh`: Fast ~4-5 minute Era 4 war smoke test on a copied save.
  - `parse_spectator_report.py`: Parses `modkit.log`, `game.log`, and `error.log` into `report.md`.

## Safety Rules
1. Never run two games concurrently; always use `lib_spectator.sh` (`spec_backup_state` / `spec_restore_state` via `trap EXIT`).
2. Never use the mouse-stealing UI driver (`NF_DEACTIVATE=dev-research` is enforced by `lib_spectator.sh`).
3. Never use `./hoi4nf run-prod` when injecting: `NF_PROD=1` disables `/private/tmp/nf_inject/go`. Use `./hoi4nf run --yes` with `NF_ACTIVATE=spectator-lab` and `NF_DEACTIVATE=dev-research`.
4. Never leave `zz_tw2030_*.txt` inside a submod folder or `zz_spec_*.hoi4` inside `save games/` after a test.
