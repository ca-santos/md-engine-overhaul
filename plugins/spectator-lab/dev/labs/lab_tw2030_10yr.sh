#!/bin/bash
# Autonomous 10-year compressed spectator test (2000.01 -> 2010.02) for Total War 2030 / Millennium Dawn.
# Usage:
#   ./lab_tw2030_10yr.sh [--submod-dir PATH] [--target-hours N] [--start-tag TAG] [--resume-autosave]
# Default target-hours: 61408344 (2010-02-01 01:00). 2000-01-01 01:00 = 61320000.

set -euo pipefail
LABS_DIR="$(cd "$(dirname "$0")" && pwd)"
# shellcheck source=lib_spectator.sh
source "$LABS_DIR/lib_spectator.sh"

SUBMOD_DIR="${TW_SUBMOD:-/Users/caue/Workspace/total-war-2030-submod}"
TARGET_HOURS="${TARGET_HOURS:-61408344}" # 2010-02-01 01:00
START_TAG="${START_TAG:-LUX}"
START_SPEED="${START_SPEED:-5}"
RESUME_AUTOSAVE=0
MAX_RESTARTS=5
POLL_SECS=20
REARM_STEP_HOURS=336       # re-arm 30-day global flag every 14 game days
CHECKPOINT_STEP_HOURS=17520 # run aiprod/aiscan every 2 game years

while [ $# -gt 0 ]; do
  case "$1" in
    --submod-dir) SUBMOD_DIR="$2"; shift 2;;
    --target-hours) TARGET_HOURS="$2"; shift 2;;
    --start-tag) START_TAG="$2"; shift 2;;
    --resume-autosave) RESUME_AUTOSAVE=1; shift;;
    *) spec_die "unknown arg: $1";;
  esac
done

[ -d "$SUBMOD_DIR/common/on_actions" ] || spec_die "submod on_actions dir not found: $SUBMOD_DIR/common/on_actions"

TS="$(date +%Y%m%d_%H%M%S)"
RUN_DIR="$SPEC_NF_ROOT/build/labs/tw2030_10yr_${TS}"
BACKUP_DIR="$RUN_DIR/backup"
DYLIB_DIR="$RUN_DIR/dylibs"
STAGED_SCRIPT="$SUBMOD_DIR/common/on_actions/zz_tw2030_10yr_sim.txt"
mkdir -p "$RUN_DIR" "$BACKUP_DIR" "$DYLIB_DIR"

cleanup() {
  spec_log "Cleaning up staged test script and restoring saves..."
  rm -f "$STAGED_SCRIPT"
  spec_restore_state "$BACKUP_DIR"
}
trap cleanup EXIT

spec_backup_state "$BACKUP_DIR"
cp "$SPEC_PLUGIN_DIR/dev/mod/zz_tw2030_10yr_sim.txt" "$STAGED_SCRIPT"
spec_log "Staged $STAGED_SCRIPT"

spec_precompile_injectors "$DYLIB_DIR"

CRASH_COUNT_0=$(spec_count_crashes)
RESTARTS=0
LAUNCHED_ONCE=0
LAST_REARM_H=0
LAST_CKPT_H=0
START_WALL=$(date +%s)

launch_and_arm() {
  local mode="$1" # newgame | save
  local attempt=0
  while [ $attempt -lt 3 ]; do
    attempt=$((attempt + 1))
    local run_log="$RUN_DIR/hoi4_launch_${RESTARTS}_${attempt}.out"
    if [ "$mode" = "newgame" ]; then
      spec_log "Launching fresh game (-start_tag=$START_TAG -start_speed=$START_SPEED)..."
      spec_launch_hoi4 "$run_log" "-start_tag=$START_TAG" "-start_speed=$START_SPEED"
    else
      spec_log "Resuming autosave (-continuelastsave) at speed 5..."
      spec_launch_hoi4 "$run_log" "-continuelastsave"
    fi
    if spec_wait_game_ready "$DYLIB_DIR/clock.dylib" "$mode" 180; then
      spec_fire_dylib "$DYLIB_DIR/observe.dylib" | tee -a "$RUN_DIR/inject.log"
      spec_fire_dylib "$DYLIB_DIR/setflag.dylib" "tw2030_10yr_sim_active" | tee -a "$RUN_DIR/inject.log"
      spec_fire_dylib "$DYLIB_DIR/unpause.dylib" | tee -a "$RUN_DIR/inject.log"
      return 0
    fi
    spec_log "Launch attempt $attempt failed or crashed; retrying..."
    spec_close_game
  done
  return 1
}

if [ "$RESUME_AUTOSAVE" -eq 1 ]; then
  launch_and_arm "save" || spec_die "failed to start game from autosave"
else
  launch_and_arm "newgame" || spec_die "failed to start new game"
fi
LAUNCHED_ONCE=1

CUR_H=$(spec_read_hours "$DYLIB_DIR/clock.dylib" || echo 0)
LAST_REARM_H="${CUR_H:-0}"
LAST_CKPT_H="${CUR_H:-0}"
spec_log "Simulation started at hours=$CUR_H ($(spec_format_hours "$CUR_H")), target=$TARGET_HOURS ($(spec_format_hours "$TARGET_HOURS"))"

# Baseline checkpoint
spec_fire_dylib "$DYLIB_DIR/aiprod.dylib" >> "$RUN_DIR/checkpoints.log" || true
spec_fire_dylib "$DYLIB_DIR/aiscan.dylib" >> "$RUN_DIR/checkpoints.log" || true

while true; do
  sleep "$POLL_SECS"
  if ! pgrep -x hoi4 >/dev/null 2>&1; then
    RESTARTS=$((RESTARTS + 1))
    spec_log "WARNING: hoi4 process exited unexpectedly (restart $RESTARTS/$MAX_RESTARTS)"
    spec_latest_crash_summary | tee -a "$RUN_DIR/crashes.log"
    if [ "$RESTARTS" -gt "$MAX_RESTARTS" ]; then
      spec_log "Exceeded max restarts ($MAX_RESTARTS). Archiving logs and aborting."
      break
    fi
    # Preserve partial logs before restarting (hoi4nf run rotates logs)
    mkdir -p "$RUN_DIR/partial_${RESTARTS}"
    cp -f "$SPEC_MODKIT_LOG" "$RUN_DIR/partial_${RESTARTS}/modkit.log" 2>/dev/null || true
    cp -f "$SPEC_LOGS_DIR/game.log" "$RUN_DIR/partial_${RESTARTS}/game.log" 2>/dev/null || true
    cp -f "$SPEC_LOGS_DIR/error.log" "$RUN_DIR/partial_${RESTARTS}/error.log" 2>/dev/null || true
    launch_and_arm "save" || { spec_log "Relaunch failed."; break; }
    CUR_H=$(spec_read_hours "$DYLIB_DIR/clock.dylib" || echo 0)
    LAST_REARM_H="${CUR_H:-$LAST_REARM_H}"
    continue
  fi

  CUR_H=$(spec_read_hours "$DYLIB_DIR/clock.dylib" || echo "")
  [ -n "$CUR_H" ] || continue
  spec_log "Progress: hours=$CUR_H ($(spec_format_hours "$CUR_H")) / $TARGET_HOURS"

  if [ "$((CUR_H - LAST_REARM_H))" -ge "$REARM_STEP_HOURS" ]; then
    spec_fire_dylib "$DYLIB_DIR/setflag.dylib" "tw2030_10yr_sim_active" >> "$RUN_DIR/inject.log" || true
    LAST_REARM_H="$CUR_H"
  fi

  if [ "$((CUR_H - LAST_CKPT_H))" -ge "$CHECKPOINT_STEP_HOURS" ]; then
    spec_log "Running 2-year AI prod/scan checkpoint at $(spec_format_hours "$CUR_H")..."
    spec_fire_dylib "$DYLIB_DIR/aiprod.dylib" >> "$RUN_DIR/checkpoints.log" || true
    spec_fire_dylib "$DYLIB_DIR/aiscan.dylib" >> "$RUN_DIR/checkpoints.log" || true
    LAST_CKPT_H="$CUR_H"
  fi

  if [ "$CUR_H" -ge "$TARGET_HOURS" ]; then
    spec_log "Target reached at $(spec_format_hours "$CUR_H")!"
    break
  fi
done

# Final telemetry & log capture
spec_fire_dylib "$DYLIB_DIR/aiprod.dylib" >> "$RUN_DIR/checkpoints.log" || true
spec_fire_dylib "$DYLIB_DIR/aiscan.dylib" >> "$RUN_DIR/checkpoints.log" || true
spec_close_game

cp -f "$SPEC_MODKIT_LOG" "$RUN_DIR/modkit.log" 2>/dev/null || true
cp -f "$SPEC_LOGS_DIR/game.log" "$RUN_DIR/game.log" 2>/dev/null || true
cp -f "$SPEC_LOGS_DIR/error.log" "$RUN_DIR/error.log" 2>/dev/null || true

END_WALL=$(date +%s)
CRASH_COUNT_1=$(spec_count_crashes)
spec_log "Finished in $((END_WALL - START_WALL))s. Restarts=$RESTARTS, New crashes=$((CRASH_COUNT_1 - CRASH_COUNT_0))"

python3 "$LABS_DIR/parse_spectator_report.py" \
  --run-dir "$RUN_DIR" \
  --restarts "$RESTARTS" \
  --new-crashes "$((CRASH_COUNT_1 - CRASH_COUNT_0))" \
  --wall-secs "$((END_WALL - START_WALL))" \
  --out "$RUN_DIR/report.md"

spec_log "Report written to $RUN_DIR/report.md"
