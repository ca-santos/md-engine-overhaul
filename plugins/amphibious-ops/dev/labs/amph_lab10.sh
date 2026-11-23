#!/bin/bash
# Chip lab: embark in port with the flow injector (no UI clicks) and photograph the game window itself. Shots in build/shots10
NF="$(cd "$(dirname "$0")/../../../.." && pwd)"; cd "$NF" || exit 1
LOG=build/game/modkit/modkit.log; REP=build/lab_report10.txt; : > "$REP"; D="$HOME/Documents/Paradox Interactive/Hearts of Iron IV"; RESTORE_SRC="$HOME/Documents/hoi4-save-backups/amph-20261121-1552/continue_game.json"
restore_save() { [ -f "$RESTORE_SRC" ] && cp -c "$RESTORE_SRC" "$D/continue_game.json"; }
say() { echo "$*" | tee -a "$REP"; }
export MK_UI_CMDS="$NF/build/cmds10.txt" MK_UI_OUT="$NF/build/out10.txt" MK_UI_SHOTS="$NF/build/shots10"; mkdir -p build/shots10; rm -f build/shots10/*; : > build/cmds10.txt; : > build/out10.txt; rm -f "$D/amph_bound.txt" 2>/dev/null
pgrep -x hoi4 >/dev/null && { say "game already running"; exit 1; }
restore_save; nohup ./hoi4nf run --yes -- -continuelastsave > build/run.out 2>&1 &
for i in $(seq 1 80); do grep -q "P25 idle hook tick 1" "$LOG" 2>/dev/null && [ "$(find "$LOG" -mmin -4 | wc -l)" = 1 ] && break; sleep 3; done
grep -q "P25 idle hook tick 1" "$LOG" || { say "game did not load"; restore_save; exit 2; }; sleep 20
flow() { pgrep -x hoi4 >/dev/null || { say "GAME DIED before: $1"; restore_save; exit 3; }; echo "$1" > /private/tmp/nf_flow_cmd; local n; n=$(wc -l < "$LOG"); ./hoi4nf inject plugins/amphibious-ops/dev/inject/amph_flow.cc >/dev/null 2>&1; sleep "${2:-5}"; tail -n +$((n+1)) "$LOG" | grep "INJ FLOW" | grep -v "no command" | sed 's/^\[[0-9:]*\] INJ FLOW //' | tee -a "$REP"; }
cmd() { echo "$1" >> build/cmds10.txt; sleep "${2:-3}"; }
winshot() { for t in 1 2 3 4; do local id; id=$(/tmp/ss/wid 2>/dev/null); screencapture -x -l "$id" "build/shots10/$1.png" 2>/dev/null && return; sleep 2; done; }
sleep 30; cmd front 2
winshot s0_loaded
flow "cam 1562" 5; winshot s1_cam
flow "sel 3" 6; winshot s2_selected
flow "embark" 3; cmd "shot s3_embarked" 2
flow "chipdump" 10; cmd "shot s3b" 3
cmd "shot s4_later" 4
grep "chip dump" "$LOG" | cut -c1-300 | tee -a "$REP"
kill -9 $(pgrep -x hoi4) 2>/dev/null; sleep 1; restore_save; say "done"
