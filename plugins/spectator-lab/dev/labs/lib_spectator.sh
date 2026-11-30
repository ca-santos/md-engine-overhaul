#!/bin/bash
# Shared bash library for autonomous spectator-lab runs.
# Enforces save/continue_game.json backup & restore, precompiled injectors,
# crash detection, speed-5 observer startup, and clean process teardown.

SPEC_LABS_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
SPEC_PLUGIN_DIR="$(cd "$SPEC_LABS_DIR/../.." && pwd)"
SPEC_NF_ROOT="$(cd "$SPEC_PLUGIN_DIR/../.." && pwd)"
SPEC_MODKIT_DIR="$SPEC_NF_ROOT/build/game/modkit"
SPEC_MODKIT_LOG="$SPEC_MODKIT_DIR/modkit.log"
SPEC_HOI4_DOCS="$HOME/Documents/Paradox Interactive/Hearts of Iron IV"
SPEC_SAVES_DIR="$SPEC_HOI4_DOCS/save games"
SPEC_LOGS_DIR="$SPEC_HOI4_DOCS/logs"
SPEC_CRASHES_DIR="$SPEC_HOI4_DOCS/crashes"
SPEC_CONTINUE_JSON="$SPEC_HOI4_DOCS/continue_game.json"
SPEC_INJECT_TMP="/private/tmp/nf_inject"

spec_log() {
  printf '[%s] %s\n' "$(date '+%H:%M:%S')" "$*"
}

spec_die() {
  printf 'ERROR: %s\n' "$*" >&2
  exit 1
}

spec_count_crashes() {
  if [ -d "$SPEC_CRASHES_DIR" ]; then
    find "$SPEC_CRASHES_DIR" -mindepth 1 -maxdepth 1 -type d | wc -l | tr -d ' '
  else
    echo 0
  fi
}

spec_latest_crash_summary() {
  local dir
  dir=$(ls -1td "$SPEC_CRASHES_DIR"/*/ 2>/dev/null | head -n 1 || true)
  [ -n "$dir" ] || { echo "no crash directory found"; return; }
  echo "crash_dir=${dir%/}"
  if [ -f "$dir/exception.txt" ]; then
    grep -E "Exception|Address|Fault|Application|Date" "$dir/exception.txt" | head -n 8 || true
  fi
}

spec_close_game() {
  if pgrep -x hoi4 >/dev/null 2>&1; then
    spec_log "Closing hoi4..."
    pkill -x hoi4 >/dev/null 2>&1 || true
    local i=0
    while [ $i -lt 15 ] && pgrep -x hoi4 >/dev/null 2>&1; do
      sleep 1
      i=$((i + 1))
    done
    if pgrep -x hoi4 >/dev/null 2>&1; then
      pkill -9 -x hoi4 >/dev/null 2>&1 || true
      sleep 1
    fi
  fi
}

# Back up autosave.hoi4 and continue_game.json into $1 (created if missing).
# Never modifies the user's full backup archive if one already exists.
spec_backup_state() {
  local bdir="$1"
  mkdir -p "$bdir"
  if [ -f "$SPEC_CONTINUE_JSON" ]; then
    cp "$SPEC_CONTINUE_JSON" "$bdir/continue_game.json"
  fi
  if [ -f "$SPEC_SAVES_DIR/autosave.hoi4" ]; then
    cp "$SPEC_SAVES_DIR/autosave.hoi4" "$bdir/autosave.hoi4"
  fi
  spec_log "Backed up autosave + continue_game.json to $bdir"
}

spec_restore_state() {
  local bdir="$1"
  spec_close_game
  rm -f "$SPEC_SAVES_DIR"/zz_spec_*.hoi4 2>/dev/null || true
  if [ -f "$bdir/continue_game.json" ]; then
    cp "$bdir/continue_game.json" "$SPEC_CONTINUE_JSON"
  fi
  if [ -f "$bdir/autosave.hoi4" ]; then
    cp "$bdir/autosave.hoi4" "$SPEC_SAVES_DIR/autosave.hoi4"
  fi
  spec_log "Restored autosave + continue_game.json from $bdir"
}

# Precompile injector snippets once so runtime firing takes <0.5s with zero clang++ overhead.
spec_precompile_injectors() {
  local outdir="$1"
  local inj_src="$SPEC_PLUGIN_DIR/dev/inject"
  mkdir -p "$outdir" "$SPEC_INJECT_TMP"
  local common_flags=(
    -arch x86_64 -std=c++17 -O1 -Wall
    -dynamiclib -undefined dynamic_lookup -framework Cocoa
    -I "$SPEC_NF_ROOT/core/include"
    -I "$SPEC_NF_ROOT/plugins/missile-system/src"
    -I "$SPEC_NF_ROOT/plugins/shared/include"
  )
  for name in observe clock setflag aiprod aiscan; do
    clang++ "${common_flags[@]}" -o "$outdir/${name}.dylib" "$inj_src/${name}.cc" \
      || spec_die "failed to compile ${name}.cc"
  done
  clang++ "${common_flags[@]}" -o "$outdir/unpause.dylib" "$inj_src/unpause.mm" \
    || spec_die "failed to compile unpause.mm"
  spec_log "Precompiled 6 injector dylibs into $outdir"
}

# Fire a precompiled .dylib into the running game via /private/tmp/nf_inject/go.
# Optional 2nd arg: global flag name to write into /private/tmp/nf_flag_name.
spec_fire_dylib() {
  local dylib="$1"
  local flag_name="${2:-}"
  pgrep -x hoi4 >/dev/null 2>&1 || return 1
  if [ -n "$flag_name" ]; then
    printf '%s\n' "$flag_name" > /private/tmp/nf_flag_name
  fi
  mkdir -p "$SPEC_INJECT_TMP"
  local before
  before=$(wc -l < "$SPEC_MODKIT_LOG" | tr -d ' ')
  printf '%s\n' "$dylib" > "$SPEC_INJECT_TMP/go"
  local i=0
  while [ $i -lt 40 ]; do
    sleep 0.5
    i=$((i + 1))
    if tail -n +$((before + 1)) "$SPEC_MODKIT_LOG" 2>/dev/null | grep -qE "INJ done|INJ dlopen failed|INJ no nf_inject_main"; then
      break
    fi
  done
  tail -n +$((before + 1)) "$SPEC_MODKIT_LOG" 2>/dev/null | grep "INJ" | sed 's/^\[[0-9:]*\] //' || true
}

spec_read_hours() {
  local clock_dylib="$1"
  local out
  out=$(spec_fire_dylib "$clock_dylib" || true)
  printf '%s\n' "$out" | sed -n 's/.*hours=\([0-9][0-9]*\).*/\1/p' | tail -n 1
}

# Wait until hoi4 has loaded a game (new game or save) and injector responds with hours > 0.
# Returns 0 on ready, 1 if hoi4 died or timed out.
spec_wait_game_ready() {
  local clock_dylib="$1"
  local mode="${2:-newgame}" # newgame | save
  local timeout_s="${3:-180}"
  local elapsed=0
  sleep 20 # avoid false "GAME DIED" during initial launch
  elapsed=20
  while [ $elapsed -lt $timeout_s ]; do
    if ! pgrep -x hoi4 >/dev/null 2>&1; then
      return 1
    fi
    if [ "$mode" = "save" ]; then
      if grep -qE "CONFERENCE WINDOW OPENED|a game was loaded" "$SPEC_MODKIT_LOG" 2>/dev/null; then
        local h
        h=$(spec_read_hours "$clock_dylib")
        if [ -n "$h" ] && [ "$h" -gt 0 ] 2>/dev/null; then
          return 0
        fi
      fi
    else
      local h
      h=$(spec_read_hours "$clock_dylib")
      if [ -n "$h" ] && [ "$h" -gt 0 ] 2>/dev/null; then
        return 0
      fi
    fi
    sleep 3
    elapsed=$((elapsed + 3))
  done
  return 1
}

# Launch hoi4 cleanly with spectator-lab active and dev-research disabled (no mouse stealing).
spec_launch_hoi4() {
  local run_out="$1"
  shift
  spec_close_game
  local prev_act="${NF_ACTIVATE:-}"
  if [ -n "$prev_act" ]; then
    export NF_ACTIVATE="${prev_act},spectator-lab"
  else
    export NF_ACTIVATE="spectator-lab"
  fi
  export NF_DEACTIVATE="dev-research"
  (
    cd "$SPEC_NF_ROOT" || exit 1
    nohup ./hoi4nf run --yes -- "$@" > "$run_out" 2>&1 &
  )
}

# Format game hours -> YYYY-MM-DD HH:00 (no leap years, 5000 BC epoch, matches mk_sdk.h)
spec_format_hours() {
  python3 - "$1" <<'PY'
import sys
h = int(sys.argv[1])
ml = [31,28,31,30,31,30,31,31,30,31,30,31]
days, hour = divmod(h, 24)
year = -5000 + days // 365
doy = days % 365
m = 0
while m < 11 and doy >= ml[m]:
    doy -= ml[m]
    m += 1
print(f"{year:04d}-{m+1:02d}-{doy+1:02d} {hour+1:02d}:00")
PY
}
