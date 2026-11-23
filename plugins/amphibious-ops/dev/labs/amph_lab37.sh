#!/bin/bash
# Chip lab: embark in port with the flow injector (no UI clicks) and photograph the game window itself. Shots in build/shots37
NF="$(cd "$(dirname "$0")/../../../.." && pwd)"; cd "$NF" || exit 1
LOG=build/game/modkit/modkit.log; REP=build/lab_report37.txt; : > "$REP"; D="$HOME/Documents/Paradox Interactive/Hearts of Iron IV"; RESTORE_SRC="$HOME/Documents/hoi4-save-backups/amph-20261121-1552/continue_game.json"
restore_save() { [ -f "$RESTORE_SRC" ] && cp -c "$RESTORE_SRC" "$D/continue_game.json"; for f in "$HOME/Documents/hoi4-save-backups/sidecars"/amph_bound*.txt; do [ -f "$f" ] && cp "$f" "$D/"; done; }
say() { echo "$*" | tee -a "$REP"; }
export MK_UI_CMDS="$NF/build/cmds37.txt" MK_UI_OUT="$NF/build/out37.txt" MK_UI_SHOTS="$NF/build/shots37"; mkdir -p build/shots37; rm -f build/shots37/*; : > build/cmds37.txt; : > build/out37.txt; SCB="$HOME/Documents/hoi4-save-backups/sidecars"; mkdir -p "$SCB"; cp -n "$D"/amph_bound*.txt "$SCB"/ 2>/dev/null; rm -f "$D/amph_bound.txt" "$D"/amph_bound_*.txt 2>/dev/null   # the owner's sidecars are kept in $SCB and put back by restore_save
pgrep -x hoi4 >/dev/null && { say "game already running"; exit 1; }
restore_save; nohup ./hoi4nf run --yes -- -continuelastsave > build/run.out 2>&1 &
for i in $(seq 1 80); do grep -q "P25 idle hook tick 1" "$LOG" 2>/dev/null && [ "$(find "$LOG" -mmin -4 | wc -l)" = 1 ] && break; sleep 3; done
grep -q "P25 idle hook tick 1" "$LOG" || { say "game did not load"; restore_save; exit 2; }; sleep 20
flow() { pgrep -x hoi4 >/dev/null || { say "GAME DIED before: $1"; restore_save; exit 3; }; echo "$1" > /private/tmp/nf_flow_cmd; local n; n=$(wc -l < "$LOG"); ./hoi4nf inject plugins/amphibious-ops/dev/inject/amph_flow.cc >/dev/null 2>&1; sleep "${2:-5}"; tail -n +$((n+1)) "$LOG" | grep "INJ FLOW" | grep -v "no command" | sed 's/^\[[0-9:]*\] INJ FLOW //' | tee -a "$REP"; }
toggle() { ./hoi4nf inject tools/inject/unpause.mm >/dev/null 2>&1; sleep 2; }
speed() { for k in 1 2 3 4; do ./hoi4nf inject /private/tmp/nf_speed.mm >/dev/null 2>&1; sleep 1; done; }
cmd() { echo "$1" >> build/cmds37.txt; sleep "${2:-3}"; }
winshot() { for t in 1 2 3 4; do local id; id=$(/tmp/ss/wid 2>/dev/null); screencapture -x -l "$id" "build/shots37/$1.png" 2>/dev/null && return; sleep 2; done; }
sleep 30
say "== beach landing: embark, sail to a sea province next to a coast, land with the engine mover"
flow "seltf" 6; flow "cam 1562" 5; flow "sel 3" 5; flow "embark" 5; flow "rows" 2
flow "force 0" 1; flow "landprep 1" 1; flow "war" 2
toggle; sleep 45
flow "seaprobe" 3; flow "tfsea" 3
for i in $(seq 1 8); do sleep 10; flow "tfpos" 1 >/dev/null; done
grep "tfpos" "$LOG" | tail -4 | sed 's/^\[[0-9:]*\] //' | tee -a "$REP"
flow "selbound" 3; flow "disembark" 4
flow "pickdump" 1; sleep 3; flow "pickdump" 1; winshot p1_picker; sleep 2; flow "pickdump" 1
flow "pickclick" 3; flow "pickdump" 1; sleep 2; flow "pickdump" 1; winshot p2_after_click
for i in $(seq 1 60); do sleep 10; flow "tfpos" 1 >/dev/null; grep -q "land: unit .* \(landed\|timed out\)" "$LOG" && break; done
sleep 15
grep -a "\[amph\] land\|picker\|pickdump\|pickclick\|army\|seaprobe\|command dropped\|INJ FLOW" "$LOG" | sed 's/^\[[0-9:]*\] //' | cut -c1-260 | tail -120 | tee -a "$REP"
echo "== game errors" | tee -a "$REP"; grep -a -i "mk_amph\|dynamic_modifier\|on_actions" "$D/logs/error.log" 2>/dev/null | tail -15 | cut -c1-240 | tee -a "$REP"
kill -9 $(pgrep -x hoi4) 2>/dev/null; sleep 2; restore_save; say "done"
