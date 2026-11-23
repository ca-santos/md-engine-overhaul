#!/bin/bash
# Chip lab: embark in port with the flow injector (no UI clicks) and photograph the game window itself. Shots in build/shots34
NF="$(cd "$(dirname "$0")/../../../.." && pwd)"; cd "$NF" || exit 1
LOG=build/game/modkit/modkit.log; REP=build/lab_report34.txt; : > "$REP"; D="$HOME/Documents/Paradox Interactive/Hearts of Iron IV"; RESTORE_SRC="$HOME/Documents/hoi4-save-backups/amph-20261121-1552/continue_game.json"
restore_save() { [ -f "$RESTORE_SRC" ] && cp -c "$RESTORE_SRC" "$D/continue_game.json"; for f in "$HOME/Documents/hoi4-save-backups/sidecars"/amph_bound*.txt; do [ -f "$f" ] && cp "$f" "$D/"; done; }
say() { echo "$*" | tee -a "$REP"; }
export MK_UI_CMDS="$NF/build/cmds34.txt" MK_UI_OUT="$NF/build/out34.txt" MK_UI_SHOTS="$NF/build/shots34"; mkdir -p build/shots34; rm -f build/shots34/*; : > build/cmds34.txt; : > build/out34.txt; SCB="$HOME/Documents/hoi4-save-backups/sidecars"; mkdir -p "$SCB"; cp -n "$D"/amph_bound*.txt "$SCB"/ 2>/dev/null; rm -f "$D/amph_bound.txt" "$D"/amph_bound_*.txt 2>/dev/null   # the owner's sidecars are kept in $SCB and put back by restore_save
pgrep -x hoi4 >/dev/null && { say "game already running"; exit 1; }
restore_save; nohup ./hoi4nf run --yes -- -continuelastsave > build/run.out 2>&1 &
for i in $(seq 1 80); do grep -q "P25 idle hook tick 1" "$LOG" 2>/dev/null && [ "$(find "$LOG" -mmin -4 | wc -l)" = 1 ] && break; sleep 3; done
grep -q "P25 idle hook tick 1" "$LOG" || { say "game did not load"; restore_save; exit 2; }; sleep 20
flow() { pgrep -x hoi4 >/dev/null || { say "GAME DIED before: $1"; restore_save; exit 3; }; echo "$1" > /private/tmp/nf_flow_cmd; local n; n=$(wc -l < "$LOG"); ./hoi4nf inject plugins/amphibious-ops/dev/inject/amph_flow.cc >/dev/null 2>&1; sleep "${2:-5}"; tail -n +$((n+1)) "$LOG" | grep "INJ FLOW" | grep -v "no command" | sed 's/^\[[0-9:]*\] INJ FLOW //' | tee -a "$REP"; }
toggle() { ./hoi4nf inject tools/inject/unpause.mm >/dev/null 2>&1; sleep 2; }
speed() { for k in 1 2 3 4; do ./hoi4nf inject /private/tmp/nf_speed.mm >/dev/null 2>&1; sleep 1; done; }
cmd() { echo "$1" >> build/cmds34.txt; sleep "${2:-3}"; }
winshot() { for t in 1 2 3 4; do local id; id=$(/tmp/ss/wid 2>/dev/null); screencapture -x -l "$id" "build/shots34/$1.png" 2>/dev/null && return; sleep 2; done; }
sleep 30
say "== embark, orphan (table forgotten, transfers stay), adopt"
flow "seltf" 6; flow "cam 1562" 5
flow "sel 3" 5; flow "embark" 5; flow "rows" 2
flow "orphan" 4; flow "rows" 2
flow "adopt" 4; flow "rows" 2
flow "embark" 4; flow "orphanadopt" 4; flow "rows" 2
grep "test orphan\|Adopted\|row [0-9]*:\|Embarked" "$LOG" | sed 's/^\[[0-9:]*\] //' | cut -c1-190 | tail -24 | tee -a "$REP"
kill -9 $(pgrep -x hoi4) 2>/dev/null; sleep 2; restore_save; say "done"
