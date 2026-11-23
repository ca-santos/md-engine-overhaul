#!/bin/bash
# Short check of the disembark rule: organisation banked while embarked is restored on a port disembark and multiplied by the factor on a beach landing. Report: build/lab_report4.txt
NF="$(cd "$(dirname "$0")/../../../.." && pwd)"; cd "$NF" || exit 1
LOG=build/game/modkit/modkit.log; REP=build/lab_report4.txt; : > "$REP"; D="$HOME/Documents/Paradox Interactive/Hearts of Iron IV"; RESTORE_SRC="$HOME/Documents/hoi4-save-backups/amph-20261121-1552/continue_game.json"
restore_save() { [ -f "$RESTORE_SRC" ] && cp -c "$RESTORE_SRC" "$D/continue_game.json"; }
say() { echo "$*" | tee -a "$REP"; }
export MK_UI_CMDS="$NF/build/cmds.txt" MK_UI_OUT="$NF/build/out.txt" MK_UI_SHOTS="$NF/build/shots"; : > build/cmds.txt; : > build/out.txt; rm -f /private/tmp/nf_lab_state /private/tmp/nf_lab_base_*.bin "$D/amph_bound.txt" 2>/dev/null
pgrep -x hoi4 >/dev/null && { say "game already running"; exit 1; }
restore_save; nohup ./hoi4nf run --yes -- -continuelastsave > build/run.out 2>&1 &
for i in $(seq 1 80); do grep -q "P25 idle hook tick 1" "$LOG" 2>/dev/null && [ "$(find "$LOG" -mmin -4 | wc -l)" = 1 ] && break; sleep 3; done
grep -q "P25 idle hook tick 1" "$LOG" || { say "game did not load"; restore_save; exit 2; }; sleep 20
lab() { pgrep -x hoi4 >/dev/null || { say "GAME DIED before: $1"; restore_save; exit 3; }; echo "$1" > /private/tmp/nf_lab_cmd; local n; n=$(wc -l < "$LOG"); ./hoi4nf inject plugins/amphibious-ops/dev/inject/amph_lab.cc >/dev/null 2>&1; sleep "${2:-4}"; tail -n +$((n+1)) "$LOG" | grep "INJ LAB" | grep -v "command '" | sed 's/^\[[0-9:]*\] INJ LAB //' | tee -a "$REP"; }
say "== embark + bind"; lab "embark" 40; lab "table" 3
./hoi4nf inject tools/inject/unpause.mm >/dev/null 2>&1; sleep 2; for k in 1 2 3 4; do ./hoi4nf inject /private/tmp/nf_speed.mm >/dev/null 2>&1; sleep 1; done
sleep 60; say "== after time (engine lowers org, plugin holds)"; lab "table" 3
say "== disembark: port then beach"; lab "dis_port 1" 3; lab "dis_beach 2" 3; lab "table" 3
sleep 25; say "== a little later (disembarked units must be free: transfer 0, still in port)"; lab "watch" 4
./hoi4nf inject tools/inject/unpause.mm >/dev/null 2>&1; sleep 1; kill -9 $(pgrep -x hoi4) 2>/dev/null; sleep 1; restore_save; pgrep -x hoi4 >/dev/null || say "game closed; save pointer restored"
