#!/bin/bash
set -euo pipefail

DOCS="$HOME/Documents/Paradox Interactive/Hearts of Iron IV"
CRASHES_DIR="$DOCS/crashes"
CRASH_LOG="$DOCS/crash_watch.log"
GAME_DIR="/Volumes/Secundario/Games/steamapps/common/Hearts of Iron IV - Native MD"
MODKIT_LOG="$GAME_DIR/hoi4-new-features-perf/build/game/modkit/modkit.log"
[ -f "$MODKIT_LOG" ] || MODKIT_LOG="$GAME_DIR/hoi4-new-features/build/game/modkit/modkit.log"
ERROR_LOG="$DOCS/logs/error.log"

initial_crashes_count=$(ls -1d "$CRASHES_DIR"/hoi4_* 2>/dev/null | wc -l | tr -d ' ')
initial_crash_log_lines=0
if [ -f "$CRASH_LOG" ]; then
    initial_crash_log_lines=$(wc -l < "$CRASH_LOG" | tr -d ' ')
fi
initial_modkit_lines=0
if [ -f "$MODKIT_LOG" ]; then
    initial_modkit_lines=$(wc -l < "$MODKIT_LOG" | tr -d ' ')
fi

echo "=== CRASH WATCHDOG STARTED ==="
echo "Monitoring crashes in: $CRASHES_DIR (base count: $initial_crashes_count)"
echo "Monitoring log: $CRASH_LOG (base lines: $initial_crash_log_lines)"
echo "Waiting for HOI4 process..."

# 1. Wait for HOI4 to appear
pid=""
while [ -z "$pid" ]; do
    pid=$(pgrep -x hoi4 2>/dev/null || true)
    sleep 1
done

echo "HOI4 detected running (PID: $pid). Game is running."
echo "Monitoring execution in real-time until crash or termination..."

# 2. Monitor loop
crash_detected=0
reason=""

while kill -0 "$pid" 2>/dev/null; do
    # Check if a new crash directory appeared
    current_crashes_count=$(ls -1d "$CRASHES_DIR"/hoi4_* 2>/dev/null | wc -l | tr -d ' ')
    if [ "$current_crashes_count" -gt "$initial_crashes_count" ]; then
        crash_detected=1
        reason="New crash folder detected in Paradox crashes directory"
        break
    fi

    # Check if crash_watch.log has new SIGNAL or ASSERT
    if [ -f "$CRASH_LOG" ]; then
        current_lines=$(wc -l < "$CRASH_LOG" | tr -d ' ')
        if [ "$current_lines" -gt "$initial_crash_log_lines" ]; then
            if tail -n +$((initial_crash_log_lines + 1)) "$CRASH_LOG" | grep -qE "(SIGNAL|ASSERT|HEAPWATCH CORRUPTION)"; then
                crash_detected=1
                reason="SIGNAL or ASSERT or HEAP CORRUPTION logged in crash_watch.log"
                break
            fi
        fi
    fi

    sleep 1
done

if [ "$crash_detected" -eq 0 ]; then
    reason="HOI4 process ($pid) terminated"
fi

echo "=== EVENT DETECTED: $reason ==="
echo "Waiting 3 seconds for crash report generation..."
sleep 3

echo ""
echo "==================== [CRASH WATCH LOG] ===================="
if [ -f "$CRASH_LOG" ]; then
    tail -n +$((initial_crash_log_lines + 1)) "$CRASH_LOG" || true
else
    echo "crash_watch.log not found"
fi

echo ""
echo "==================== [LATEST CRASH DUMP] ===================="
latest_crash_dir=$(ls -1td "$CRASHES_DIR"/hoi4_* 2>/dev/null | head -1 || true)
if [ -n "$latest_crash_dir" ] && [ -d "$latest_crash_dir" ]; then
    echo "Directory: $latest_crash_dir"
    if [ -f "$latest_crash_dir/exception.txt" ]; then
        cat "$latest_crash_dir/exception.txt"
    fi
else
    echo "No crash directory found"
fi

echo ""
echo "==================== [MODKIT LOG (TAIL)] ===================="
if [ -f "$MODKIT_LOG" ]; then
    tail -n 40 "$MODKIT_LOG" || true
fi

echo ""
echo "==================== [ERROR LOG (TAIL)] ===================="
if [ -f "$ERROR_LOG" ]; then
    tail -n 30 "$ERROR_LOG" || true
fi

echo ""
echo "=== WATCHDOG COMPLETED ==="
exit 0
