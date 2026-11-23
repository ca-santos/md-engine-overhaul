#!/bin/bash
# Chip lab: embark in port with the flow injector (no UI clicks) and photograph the game window itself. Shots in build/shots8
NF="$(cd "$(dirname "$0")/../../../.." && pwd)"; cd "$NF" || exit 1
LOG=build/game/modkit/modkit.log; REP=build/lab_report8.txt; : > "$REP"; D="$HOME/Documents/Paradox Interactive/Hearts of Iron IV"; RESTORE_SRC="$HOME/Documents/hoi4-save-backups/amph-20261121-1552/continue_game.json"
restore_save() { [ -f "$RESTORE_SRC" ] && cp -c "$RESTORE_SRC" "$D/continue_game.json"; }
say() { echo "$*" | tee -a "$REP"; }
export MK_UI_CMDS="$NF/build/cmds8.txt" MK_UI_OUT="$NF/build/out8.txt" MK_UI_SHOTS="$NF/build/shots8"; mkdir -p build/shots8; rm -f build/shots8/*; : > build/cmds8.txt; : > build/out8.txt; rm -f "$D/amph_bound.txt" 2>/dev/null
pgrep -x hoi4 >/dev/null && { say "game already running"; exit 1; }
restore_save; nohup ./hoi4nf run --yes -- -continuelastsave > build/run.out 2>&1 &
for i in $(seq 1 80); do grep -q "P25 idle hook tick 1" "$LOG" 2>/dev/null && [ "$(find "$LOG" -mmin -4 | wc -l)" = 1 ] && break; sleep 3; done
grep -q "P25 idle hook tick 1" "$LOG" || { say "game did not load"; restore_save; exit 2; }; sleep 20
flow() { pgrep -x hoi4 >/dev/null || { say "GAME DIED before: $1"; restore_save; exit 3; }; echo "$1" > /private/tmp/nf_flow_cmd; local n; n=$(wc -l < "$LOG"); ./hoi4nf inject plugins/amphibious-ops/dev/inject/amph_flow.cc >/dev/null 2>&1; sleep "${2:-5}"; tail -n +$((n+1)) "$LOG" | grep "INJ FLOW" | grep -v "no command" | sed 's/^\[[0-9:]*\] INJ FLOW //' | tee -a "$REP"; }
cmd() { echo "$1" >> build/cmds8.txt; sleep "${2:-3}"; }
winshot() { local id; id=$(/tmp/ss/wid 2>/dev/null); screencapture -x -l "$id" "build/shots8/$1.png"; }
cmd front 2
say "== before embark"; flow "cam 1562" 4; winshot a_before
flow "sel 3" 40; flow "embark" 20; flow "cam 1562" 4; sleep 6; winshot b_port_after_embark
grep "\[amph\] chips" "$LOG" | tail -5 | tee -a "$REP"
kill -9 $(pgrep -x hoi4) 2>/dev/null; sleep 1; restore_save; say "done"
