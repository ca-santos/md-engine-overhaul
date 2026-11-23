#!/bin/bash
# Chip lab: embark in port with the flow injector (no UI clicks) and photograph the game window itself. Shots in build/shots24
NF="$(cd "$(dirname "$0")/../../../.." && pwd)"; cd "$NF" || exit 1
LOG=build/game/modkit/modkit.log; REP=build/lab_report24.txt; : > "$REP"; D="$HOME/Documents/Paradox Interactive/Hearts of Iron IV"; RESTORE_SRC="$HOME/Documents/hoi4-save-backups/amph-20261121-1552/continue_game.json"
restore_save() { [ -f "$RESTORE_SRC" ] && cp -c "$RESTORE_SRC" "$D/continue_game.json"; }
say() { echo "$*" | tee -a "$REP"; }
export MK_UI_CMDS="$NF/build/cmds24.txt" MK_UI_OUT="$NF/build/out24.txt" MK_UI_SHOTS="$NF/build/shots24"; mkdir -p build/shots24; rm -f build/shots24/*; : > build/cmds24.txt; : > build/out24.txt; rm -f "$D/amph_bound.txt" 2>/dev/null
pgrep -x hoi4 >/dev/null && { say "game already running"; exit 1; }
restore_save; nohup ./hoi4nf run --yes -- -continuelastsave > build/run.out 2>&1 &
for i in $(seq 1 80); do grep -q "P25 idle hook tick 1" "$LOG" 2>/dev/null && [ "$(find "$LOG" -mmin -4 | wc -l)" = 1 ] && break; sleep 3; done
grep -q "P25 idle hook tick 1" "$LOG" || { say "game did not load"; restore_save; exit 2; }; sleep 20
flow() { pgrep -x hoi4 >/dev/null || { say "GAME DIED before: $1"; restore_save; exit 3; }; echo "$1" > /private/tmp/nf_flow_cmd; local n; n=$(wc -l < "$LOG"); ./hoi4nf inject plugins/amphibious-ops/dev/inject/amph_flow.cc >/dev/null 2>&1; sleep "${2:-5}"; tail -n +$((n+1)) "$LOG" | grep "INJ FLOW" | grep -v "no command" | sed 's/^\[[0-9:]*\] INJ FLOW //' | tee -a "$REP"; }
cmd() { echo "$1" >> build/cmds24.txt; sleep "${2:-3}"; }
winshot() { for t in 1 2 3 4; do local id; id=$(/tmp/ss/wid 2>/dev/null); screencapture -x -l "$id" "build/shots24/$1.png" 2>/dev/null && return; sleep 2; done; }
sleep 30
winshot d0_loaded
flow "cam 1562" 6; winshot d1_port
flow "modestart" 8; winshot e2_mode_naval_view
flow "sel 3" 6; winshot e3_divisions_selected
flow "cam 1562" 5; winshot e4_cam_again
flow "dimalpha 4" 4; winshot e5_alpha4
flow "dimalpha 8" 2
sleep 3; flow "modecancel" 5; winshot e6_after_cancel
grep "\[amph\] dim:\|embark mode" "$LOG" | cut -c1-260 | tail -14 | tee -a "$REP"
kill -9 $(pgrep -x hoi4) 2>/dev/null; sleep 1; restore_save; say "done"
