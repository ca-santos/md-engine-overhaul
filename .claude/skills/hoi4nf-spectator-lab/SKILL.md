---
name: hoi4nf-spectator-lab
description: Run unattended AI-vs-AI spectator simulations (10-year compressed eras or fast Era 4 war smoke labs) using plugins/spectator-lab/ without stealing the mouse, leaving test artifacts, or overwriting user saves.
---

# Autonomous Spectator Lab (`spectator-lab`)

Read `docs/spectator-testing.md` for verified engine addresses, clock math, and report fields. Read `hoi4nf-research-before-test` before designing any new probe.

## When to use
- Full mod-lifecycle validation (Peace -> Hybrid/Proxy -> Arms Race -> Total War) across years.
- Fast Era 4 war/limiter/AI smoke checks on an existing save.
- Long-run crash/stability/performance regressions (`P60` crash-watch, `P80` perf-optimizer, `P53` missile raids, `P17` naval combat).

## Commands

### 10-year compressed run (`2000.01 -> 2010.02`)
```bash
plugins/spectator-lab/dev/labs/lab_tw2030_10yr.sh \
  --submod-dir /Users/caue/Workspace/total-war-2030-submod
```

### Fast Era 4 + War smoke test (~4-5 min)
```bash
plugins/spectator-lab/dev/labs/lab_tw2030_era_war.sh \
  --save "/path/to/save.hoi4" \
  --submod-dir /Users/caue/Workspace/total-war-2030-submod \
  --wait-secs 150
```

## Non-negotiable invariants
1. **Never use `run-prod` for injected labs**: `NF_PROD=1` disables `/private/tmp/nf_inject/go`. The lab scripts automatically use `./hoi4nf run --yes` with `NF_ACTIVATE=spectator-lab` and `NF_DEACTIVATE=dev-research` (so the mouse-stealing UI driver stays off).
2. **Never skip save & `continue_game.json` backup/restore**: `lib_spectator.sh` handles this via `trap cleanup EXIT`, and removes temporary `zz_tw2030_*.txt` scripts and `zz_spec_*.hoi4` saves when done.
3. **Global flags expire in 30 days**: `setflag.cc` calls `0x1006b7a90` with `days = 30`. Multi-month runs must re-arm flags every 14 game days (`336` hours); `lab_tw2030_10yr.sh` does this automatically.
4. **Never leave `hoi4` running**: labs must close `hoi4` at completion (`spec_close_game`) unless the user explicitly asked to keep it open.
5. **Check all 3 logs via `report.md`**: inspect `build/labs/<run_id>/report.md` (`modkit.log`, `game.log`, `error.log`, `crashes/`) and `checkpoints.log` before declaring any pass.
