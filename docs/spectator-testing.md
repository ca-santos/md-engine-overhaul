# Autonomous Spectator Testing (`spectator-lab`)

This guide documents how to run unattended AI-vs-AI spectator tests and multi-year compressed simulations using `plugins/spectator-lab/`, without UI clicks, without mouse interference, and with automatic save restoration and crash recovery.

## 1. Architecture & Verified Primitives

| Primitive | Mechanism | Evidence |
|---|---|---|
| Headless new-game launch | Launch `./hoi4nf run --yes -- -start_tag=LUX -start_speed=5` | **Confirmed**: skips country selection menu and lands directly in `2000.01.01 01:00` at Speed 5. |
| Save-based launch | Copy target save to `save games/zz_spec_test.hoi4`, point `continue_game.json` to it, launch `./hoi4nf run --yes -- -continuelastsave` | **Confirmed**: avoids altering original saves; `trap EXIT` restores `autosave.hoi4` and `continue_game.json`. |
| Programmatic observer mode | Call `ConsoleCmd_observe` (`0x10015b3f0 + slide`) with a 64-byte zeroed output buffer (`observe.cc` / `mk_spec_observe`) | **Confirmed**: verified by `lldb` disassembly and runtime `INJ observe: ok=1 msg='Now observing.'`. |
| Mouse-free unpause + speed 5 | Post `Space` (keyCode 49) and `'5'` (keyCode 23) `NSEvent`s to `[NSApp postEvent:atStart:]` (`unpause.mm`) | **Confirmed**: unpauses game and sets Speed 5 without moving or seizing the user's cursor. |
| Injector mode vs Prod mode | `/private/tmp/nf_inject/go` is enabled by `./hoi4nf run --yes` and disabled by `NF_PROD=1` (`./hoi4nf run-prod`) | **Confirmed**: `core/src/loader.c` skips the injector watcher under `NF_PROD=1`. Always use `run --yes` with `NF_DEACTIVATE=dev-research` for labs. |
| Precompiled dylib injection | Compile each `.cc`/`.mm` probe once into `.dylib` and write its path to `/private/tmp/nf_inject/go` | **Confirmed**: eliminates repeated `clang++` spawns during 10-year polling loops (<0.5s per call). |
| Global script flag lifetime | `setflag.cc` calls `0x102c02480` (intern token) and `0x1006b7a90` (set flag for `days = 30`) | **Confirmed**: flags set by `setflag.cc` expire after 30 in-game days; long runs must re-arm every 14 game days (`336` hours). |
| Scripted `O(N^2)` pulse prevention | Gate global `on_monthly`/`on_daily` lab pulses to a single existing tag (`USA`, fallback `SOV`, `CHI`) | **Confirmed**: ungated `on_monthly` fires once per country (~220x/month), causing severe stalls. |
| Compressed era persistence | Name staged script `zz_*.txt` so its `on_monthly` runs alphabetically *after* `tw2030_on_actions.txt`, clearing old era flags and enforcing the simulated era | **Confirmed**: prevents calendar-date checks (`< 2025`) in the base mod from reverting forced Era 2/3/4 flags. |

## 2. Game Clock Math
`mk::hours()` returns hours since 5000 BC without leap years (`core/include/mk_sdk.h`):
- `2000-01-01 01:00` = `(2000 + 5000) * 365 * 24` = `61,320,000`
- `2010-02-01 01:00` = `((2010 + 5000) * 365 + 31) * 24` = `61,408,344`
- `REARM_STEP_HOURS = 336` (14 game days, safely inside the 30-day `setflag.cc` TTL)
- `CHECKPOINT_STEP_HOURS = 17520` (2 game years between `aiprod`/`aiscan` sweeps)

## 3. Running Labs Autonomously

### Prerequisites
1. `./hoi4nf install` has been run after any plugin C++ edit (and `./hoi4nf build` if any `hooks.tsv` changed). `spectator-lab` itself has an empty `hooks.tsv`, so it never requires a rebuild.
2. Steam is running and no `hoi4` process is currently active (`pgrep -x hoi4`).
3. The active Paradox playset includes Millennium Dawn + the target submod (`Total War 2030` or `MD Expansion`).

### A. 10-Year Compressed Simulation (`2000.01 -> 2010.02`)
```bash
plugins/spectator-lab/dev/labs/lab_tw2030_10yr.sh \
  --submod-dir /Users/caue/Workspace/total-war-2030-submod
```
What it does automatically:
1. Backs up `autosave.hoi4` and `continue_game.json` to `build/labs/tw2030_10yr_<ts>/backup/`.
2. Copies `dev/mod/zz_tw2030_10yr_sim.txt` into `$SUBMOD_DIR/common/on_actions/` (removed automatically by `trap EXIT`, even on abort).
3. Precompiles `observe.cc`, `clock.cc`, `unpause.mm`, `setflag.cc`, `aiprod.cc`, `aiscan.cc`.
4. Starts HOI4 with `NF_ACTIVATE=spectator-lab NF_DEACTIVATE=dev-research` and `-start_tag=LUX -start_speed=5`.
5. Enters observer mode (`observe.dylib`), sets `tw2030_10yr_sim_active`, unpauses at Speed 5 (`unpause.dylib`).
6. Polls `clock.dylib` every 20s:
   - Re-arms `tw2030_10yr_sim_active` every 14 game days.
   - Captures `aiprod.dylib` + `aiscan.dylib` every 2 game years.
   - On crash: archives partial `modkit.log`/`game.log`/`error.log` + `crashes/` summary, relaunches `-continuelastsave` at Speed 5 in observer mode (up to 5 restarts).
7. At target date (`2010.02`), runs final `aiprod`/`aiscan`, closes `hoi4`, generates `report.md` via `parse_spectator_report.py`, deletes the staged `zz_tw2030_10yr_sim.txt`, and restores `autosave.hoi4` + `continue_game.json`.

### B. Fast Era 4 + Multi-Theater War Smoke Lab (~4-5 min)
```bash
plugins/spectator-lab/dev/labs/lab_tw2030_era_war.sh \
  --save "/Users/caue/Documents/Paradox Interactive/Hearts of Iron IV/save games/BRA ATUAL.hoi4" \
  --submod-dir /Users/caue/Workspace/total-war-2030-submod \
  --wait-secs 150
```
Loads a disposable copy `zz_spec_test.hoi4`, takes a `TW2030_DBG_SNAP` baseline, forces Era 4 + multi-theater wars (`CHI` vs `TAI`/`USA`, `SOV` vs `UKR`, `PER` vs `ISR`), runs for `150s`, takes a post-war snapshot + `aiprod`/`aiscan`, closes `hoi4`, and generates `report.md`.

## 4. Reading the Output (`report.md`)
Every run stores its artifacts under `build/labs/<run_id>/`:
- `report.md`: parsed summary containing:
  - Wall duration, restart count, new `crashes/` folder delta.
  - `P60` (`crash-watch`) safeguard activations and any caught signals.
  - `P80` (`perf-optimizer`) AI Hourly avg/max latency, time-slice skip %, and autosave sync/async lines.
  - `P17` naval combats, `P53` missile raids, `P61` AWACS swaps.
  - Chronological `TW2030_10Y` metrics per major (`mils`, `civs`, `nav`, `divs`, `pp`, `stab`, `ws`, `war`, `div_lim`).
  - Filtered `TW2030` errors vs deduplicated base-mod `error.log` noise.
- `checkpoints.log` & `/private/tmp/nf_ai_scan_<hour>*.tsv`: detailed AI missile/production dumps.
- `partial_*/`: preserved logs from any intermediate run before an auto-restart.

## 5. Clausewitz Script Pitfalls for Test Probes
When extending `dev/mod/*.txt`:
- Never use `>=` or `<=` on `date` triggers; HOI4 accepts only `>` and `<`.
- Never use `stability` as a trigger; Millennium Dawn / HOI4 requires `has_stability` (while `[?stability]` works in `log = "..."`).
- Avoid `every_country` inside `on_monthly`/`on_daily` unless gated inside a single-country `if` block (`tag = USA` fallback `SOV`/`CHI`).
- Check Millennium Dawn 2.0.3 tags before scripting wars (`PER` not `IRN`, `NGR` Niger, `NIG` Nigeria, `MAL` Mali, `MAY` Malaysia, `IND` Indonesia).
