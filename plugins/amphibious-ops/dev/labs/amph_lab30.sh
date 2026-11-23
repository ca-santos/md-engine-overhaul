#!/bin/bash
# Chip lab: embark in port with the flow injector (no UI clicks) and photograph the game window itself. Shots in build/shots30
NF="$(cd "$(dirname "$0")/../../../.." && pwd)"; cd "$NF" || exit 1
LOG=build/game/modkit/modkit.log; REP=build/lab_report30.txt; : > "$REP"; D="$HOME/Documents/Paradox Interactive/Hearts of Iron IV"; RESTORE_SRC="$HOME/Documents/hoi4-save-backups/amph-20261121-1552/continue_game.json"
restore_save() { [ -f "$RESTORE_SRC" ] && cp -c "$RESTORE_SRC" "$D/continue_game.json"; }
say() { echo "$*" | tee -a "$REP"; }
export MK_UI_CMDS="$NF/build/cmds30.txt" MK_UI_OUT="$NF/build/out30.txt" MK_UI_SHOTS="$NF/build/shots30"; mkdir -p build/shots30; rm -f build/shots30/*; : > build/cmds30.txt; : > build/out30.txt; rm -f "$D/amph_bound.txt" "$D"/amph_bound_*.txt 2>/dev/null
pgrep -x hoi4 >/dev/null && { say "game already running"; exit 1; }
restore_save; nohup ./hoi4nf run --yes -- -continuelastsave > build/run.out 2>&1 &
for i in $(seq 1 80); do grep -q "P25 idle hook tick 1" "$LOG" 2>/dev/null && [ "$(find "$LOG" -mmin -4 | wc -l)" = 1 ] && break; sleep 3; done
grep -q "P25 idle hook tick 1" "$LOG" || { say "game did not load"; restore_save; exit 2; }; sleep 20
flow() { pgrep -x hoi4 >/dev/null || { say "GAME DIED before: $1"; restore_save; exit 3; }; echo "$1" > /private/tmp/nf_flow_cmd; local n; n=$(wc -l < "$LOG"); ./hoi4nf inject plugins/amphibious-ops/dev/inject/amph_flow.cc >/dev/null 2>&1; sleep "${2:-5}"; tail -n +$((n+1)) "$LOG" | grep "INJ FLOW" | grep -v "no command" | sed 's/^\[[0-9:]*\] INJ FLOW //' | tee -a "$REP"; }
toggle() { ./hoi4nf inject tools/inject/unpause.mm >/dev/null 2>&1; sleep 2; }
speed() { for k in 1 2 3 4; do ./hoi4nf inject /private/tmp/nf_speed.mm >/dev/null 2>&1; sleep 1; done; }
cmd() { echo "$1" >> build/cmds30.txt; sleep "${2:-3}"; }
winshot() { for t in 1 2 3 4; do local id; id=$(/tmp/ss/wid 2>/dev/null); screencapture -x -l "$id" "build/shots30/$1.png" 2>/dev/null && return; sleep 2; done; }
sleep 30
say "== run 1: embark, notification, lift loss, task force gone, re-embark, wait for an autosave"
flow "seltf" 6; flow "cam 1562" 6; flow "rows" 2
flow "sel 3" 5; flow "embark" 5; flow "rows" 2; flow "snapshot" 2
flow "notify" 3
flow "liftloss 50" 3; sleep 3; flow "rows" 2
flow "liftloss 95" 3; sleep 3; flow "rows" 2
flow "gonetest" 3; sleep 3; flow "rows" 2
flow "sel 3" 5; flow "embark" 5; flow "rows" 2
n0=$(wc -l < "$LOG"); toggle; speed
for i in $(seq 1 40); do sleep 3; tail -n +$((n0+1)) "$LOG" | grep -q "autosave.*COMPLETED" && break; done
flow "rows" 2
grep "sidecar\|snapshot written\|game id\|notification\|lift loss\|is gone\|row .* dropped\|a game was loaded\|autosave.*COMPLETED\|Embarked\|row [0-9]*:" "$LOG" | cut -c1-230 | tail -60 | tee -a "$REP"
kill -9 $(pgrep -x hoi4) 2>/dev/null; sleep 4
say "== run 2: load the autosave and see what is rebound"
cat > "$D/continue_game.json" <<EOJ
{
	"title":	"autosave test",
	"desc":	"",
	"date":	"Sun Nov 22 12:00:00 2026\n",
	"filename":	"autosave.hoi4",
	"is_remote":	false
}
EOJ
nohup ./hoi4nf run --yes -- -continuelastsave > build/run2.out 2>&1 &
for i in $(seq 1 80); do grep -q "P25 idle hook tick 1" "$LOG" 2>/dev/null && [ "$(find "$LOG" -mmin -4 | wc -l)" = 1 ] && break; sleep 3; done
sleep 25; flow "rows" 3
toggle; speed; sleep 12; flow "rows" 3
grep "sidecar\|game id\|a game was loaded\|row [0-9]*:" "$LOG" | cut -c1-230 | tail -12 | tee -a "$REP"
kill -9 $(pgrep -x hoi4) 2>/dev/null; sleep 2; restore_save; say "done"
