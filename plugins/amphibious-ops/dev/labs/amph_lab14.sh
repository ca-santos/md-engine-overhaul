#!/bin/bash
# Chip lab: embark in port with the flow injector (no UI clicks) and photograph the game window itself. Shots in build/shots14
NF="$(cd "$(dirname "$0")/../../../.." && pwd)"; cd "$NF" || exit 1
LOG=build/game/modkit/modkit.log; REP=build/lab_report14.txt; : > "$REP"; D="$HOME/Documents/Paradox Interactive/Hearts of Iron IV"; RESTORE_SRC="$HOME/Documents/hoi4-save-backups/amph-20261121-1552/continue_game.json"
restore_save() { [ -f "$RESTORE_SRC" ] && cp -c "$RESTORE_SRC" "$D/continue_game.json"; }
say() { echo "$*" | tee -a "$REP"; }
export MK_UI_CMDS="$NF/build/cmds14.txt" MK_UI_OUT="$NF/build/out14.txt" MK_UI_SHOTS="$NF/build/shots14"; mkdir -p build/shots14; rm -f build/shots14/*; : > build/cmds14.txt; : > build/out14.txt; rm -f "$D/amph_bound.txt" 2>/dev/null
pgrep -x hoi4 >/dev/null && { say "game already running"; exit 1; }
restore_save; nohup ./hoi4nf run --yes -- -continuelastsave > build/run.out 2>&1 &
for i in $(seq 1 80); do grep -q "P25 idle hook tick 1" "$LOG" 2>/dev/null && [ "$(find "$LOG" -mmin -4 | wc -l)" = 1 ] && break; sleep 3; done
grep -q "P25 idle hook tick 1" "$LOG" || { say "game did not load"; restore_save; exit 2; }; sleep 20
flow() { pgrep -x hoi4 >/dev/null || { say "GAME DIED before: $1"; restore_save; exit 3; }; echo "$1" > /private/tmp/nf_flow_cmd; local n; n=$(wc -l < "$LOG"); ./hoi4nf inject plugins/amphibious-ops/dev/inject/amph_flow.cc >/dev/null 2>&1; sleep "${2:-5}"; tail -n +$((n+1)) "$LOG" | grep "INJ FLOW" | grep -v "no command" | sed 's/^\[[0-9:]*\] INJ FLOW //' | tee -a "$REP"; }
toggle() { ./hoi4nf inject tools/inject/unpause.mm >/dev/null 2>&1; sleep 2; }
speed() { for k in 1 2 3 4; do ./hoi4nf inject /private/tmp/nf_speed.mm >/dev/null 2>&1; sleep 1; done; }
cmd() { echo "$1" >> build/cmds14.txt; sleep "${2:-3}"; }
winshot() { for t in 1 2 3 4; do local id; id=$(/tmp/ss/wid 2>/dev/null); screencapture -x -l "$id" "build/shots14/$1.png" 2>/dev/null && return; sleep 2; done; }
sleep 30; winshot s0_loaded

flow "sel 3" 6
flow "embark" 4
flow "seltf" 6; flow "cam 1562" 8; winshot s3_naval_view
flow "orgtrace 3000" 1
U=$(grep "orgtrace unit0" "$LOG" | head -1 | sed 's/.*unit0 \([0-9a-f]*\).*/\1/'); say "unit0 = $U"
PID=$(pgrep -x hoi4 | head -1)
( /usr/bin/python3 /tmp/ss/orgwatch.py /Applications/Xcode.app/Contents/SharedFrameworks/LLDB.framework/Resources/Python $PID $U 40 > build/lldb_org.out 2>&1 & )
sleep 6
toggle; speed; sleep 40
pkill -9 -f debugserver; pkill -9 -x lldb; kill -CONT $PID 2>/dev/null
grep -c "ENGINE WRITE" build/lldb_org.out | tee -a "$REP"
kill -9 $(pgrep -x hoi4) 2>/dev/null; sleep 1; restore_save; say "done"
