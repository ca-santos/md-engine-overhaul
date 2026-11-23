#!/bin/bash
# Chip lab: embark in port with the flow injector (no UI clicks) and photograph the game window itself. Shots in build/shots31
NF="$(cd "$(dirname "$0")/../../../.." && pwd)"; cd "$NF" || exit 1
LOG=build/game/modkit/modkit.log; REP=build/lab_report31.txt; : > "$REP"; D="$HOME/Documents/Paradox Interactive/Hearts of Iron IV"; RESTORE_SRC="$HOME/Documents/hoi4-save-backups/amph-20261121-1552/continue_game.json"
restore_save() { [ -f "$RESTORE_SRC" ] && cp -c "$RESTORE_SRC" "$D/continue_game.json"; }
say() { echo "$*" | tee -a "$REP"; }
export MK_UI_CMDS="$NF/build/cmds31.txt" MK_UI_OUT="$NF/build/out31.txt" MK_UI_SHOTS="$NF/build/shots31"; mkdir -p build/shots31; rm -f build/shots31/*; : > build/cmds31.txt; : > build/out31.txt; rm -f "$D/amph_bound.txt" "$D"/amph_bound_*.txt 2>/dev/null
pgrep -x hoi4 >/dev/null && { say "game already running"; exit 1; }
restore_save; nohup ./hoi4nf run --yes -- -continuelastsave > build/run.out 2>&1 &
for i in $(seq 1 80); do grep -q "P25 idle hook tick 1" "$LOG" 2>/dev/null && [ "$(find "$LOG" -mmin -4 | wc -l)" = 1 ] && break; sleep 3; done
grep -q "P25 idle hook tick 1" "$LOG" || { say "game did not load"; restore_save; exit 2; }; sleep 20
flow() { pgrep -x hoi4 >/dev/null || { say "GAME DIED before: $1"; restore_save; exit 3; }; echo "$1" > /private/tmp/nf_flow_cmd; local n; n=$(wc -l < "$LOG"); ./hoi4nf inject plugins/amphibious-ops/dev/inject/amph_flow.cc >/dev/null 2>&1; sleep "${2:-5}"; tail -n +$((n+1)) "$LOG" | grep "INJ FLOW" | grep -v "no command" | sed 's/^\[[0-9:]*\] INJ FLOW //' | tee -a "$REP"; }
toggle() { ./hoi4nf inject tools/inject/unpause.mm >/dev/null 2>&1; sleep 2; }
speed() { for k in 1 2 3 4; do ./hoi4nf inject /private/tmp/nf_speed.mm >/dev/null 2>&1; sleep 1; done; }
cmd() { echo "$1" >> build/cmds31.txt; sleep "${2:-3}"; }
winshot() { for t in 1 2 3 4; do local id; id=$(/tmp/ss/wid 2>/dev/null); screencapture -x -l "$id" "build/shots31/$1.png" 2>/dev/null && return; sleep 2; done; }
sleep 30
say "== embark, snapshot, forget the table, rebind from the snapshot"
flow "seltf" 6; flow "cam 1562" 6
flow "sel 3" 5; flow "embark" 5; flow "rows" 2
flow "reload" 6; flow "rows" 2
flow "liftloss 95" 3; sleep 3
flow "sel 3" 5; flow "embark" 5; flow "rows" 2
flow "reload" 6
grep "test reload\|sidecar\|row [0-9]*:\|lift loss" "$LOG" | sed 's/^\[[0-9:]*\] //' | cut -c1-200 | tail -30 | tee -a "$REP"
kill -9 $(pgrep -x hoi4) 2>/dev/null; sleep 2; restore_save; say "done"
