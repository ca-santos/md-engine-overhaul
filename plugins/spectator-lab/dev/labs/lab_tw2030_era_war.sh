#!/bin/bash
# Fast Era 4 + Multi-Theater War smoke lab (~4-5 minutes) on a copy of an existing save.
# Usage:
#   ./lab_tw2030_era_war.sh --save "/path/to/save.hoi4" [--submod-dir PATH] [--wait-secs 150]

set -euo pipefail
LABS_DIR="$(cd "$(dirname "$0")" && pwd)"
# shellcheck source=lib_spectator.sh
source "$LABS_DIR/lib_spectator.sh"

SUBMOD_DIR="${TW_SUBMOD:-/Users/caue/Workspace/total-war-2030-submod}"
SAVE_PATH=""
WAIT_SECS=150

while [ $# -gt 0 ]; do
  case "$1" in
    --save) SAVE_PATH="$2"; shift 2;;
    --submod-dir) SUBMOD_DIR="$2"; shift 2;;
    --wait-secs) WAIT_SECS="$2"; shift 2;;
    *) spec_die "unknown arg: $1";;
  esac
done

[ -n "$SAVE_PATH" ] || spec_die "--save <path.hoi4> is required"
[ -f "$SAVE_PATH" ] || spec_die "save not found: $SAVE_PATH"
[ -d "$SUBMOD_DIR/common/on_actions" ] || spec_die "submod on_actions dir not found: $SUBMOD_DIR/common/on_actions"

TS="$(date +%Y%m%d_%H%M%S)"
RUN_DIR="$SPEC_NF_ROOT/build/labs/tw2030_war_${TS}"
BACKUP_DIR="$RUN_DIR/backup"
DYLIB_DIR="$RUN_DIR/dylibs"
STAGED_SCRIPT="$SUBMOD_DIR/common/on_actions/zz_tw2030_dbg_probe.txt"
TEMP_SAVE="$SPEC_SAVES_DIR/zz_spec_test.hoi4"
mkdir -p "$RUN_DIR" "$BACKUP_DIR" "$DYLIB_DIR"

cleanup() {
  spec_log "Cleaning up staged probe script and temporary save..."
  rm -f "$STAGED_SCRIPT" "$TEMP_SAVE"
  spec_restore_state "$BACKUP_DIR"
}
trap cleanup EXIT

spec_backup_state "$BACKUP_DIR"
cp "$SAVE_PATH" "$TEMP_SAVE"
cat > "$SPEC_CONTINUE_JSON" <<'JSON'
{
  "title": "zz_spec_test",
  "filename": "save games/zz_spec_test.hoi4"
}
JSON

cp "$SPEC_PLUGIN_DIR/dev/mod/zz_tw2030_dbg_probe.txt" "$STAGED_SCRIPT"
spec_precompile_injectors "$DYLIB_DIR"

CRASH_COUNT_0=$(spec_count_crashes)
START_WALL=$(date +%s)

spec_launch_hoi4 "$RUN_DIR/hoi4_launch.out" "-continuelastsave"
spec_wait_game_ready "$DYLIB_DIR/clock.dylib" "save" 180 || spec_die "failed to load save"

spec_fire_dylib "$DYLIB_DIR/observe.dylib" | tee -a "$RUN_DIR/inject.log"
spec_fire_dylib "$DYLIB_DIR/setflag.dylib" "tw2030_dbg_snapshot" | tee -a "$RUN_DIR/inject.log"
spec_fire_dylib "$DYLIB_DIR/unpause.dylib" | tee -a "$RUN_DIR/inject.log"
sleep 10
spec_fire_dylib "$DYLIB_DIR/setflag.dylib" "tw2030_dbg_force_era4" | tee -a "$RUN_DIR/inject.log"

spec_log "Running Era 4 war stress test for ${WAIT_SECS}s..."
sleep "$WAIT_SECS"

spec_fire_dylib "$DYLIB_DIR/setflag.dylib" "tw2030_dbg_snapshot" | tee -a "$RUN_DIR/inject.log"
sleep 5
spec_fire_dylib "$DYLIB_DIR/aiprod.dylib" >> "$RUN_DIR/checkpoints.log" || true
spec_fire_dylib "$DYLIB_DIR/aiscan.dylib" >> "$RUN_DIR/checkpoints.log" || true
spec_close_game

cp -f "$SPEC_MODKIT_LOG" "$RUN_DIR/modkit.log" 2>/dev/null || true
cp -f "$SPEC_LOGS_DIR/game.log" "$RUN_DIR/game.log" 2>/dev/null || true
cp -f "$SPEC_LOGS_DIR/error.log" "$RUN_DIR/error.log" 2>/dev/null || true

END_WALL=$(date +%s)
CRASH_COUNT_1=$(spec_count_crashes)

python3 "$LABS_DIR/parse_spectator_report.py" \
  --run-dir "$RUN_DIR" \
  --restarts 0 \
  --new-crashes "$((CRASH_COUNT_1 - CRASH_COUNT_0))" \
  --wall-secs "$((END_WALL - START_WALL))" \
  --out "$RUN_DIR/report.md"

spec_log "Era 4 war smoke lab complete. Report: $RUN_DIR/report.md"
