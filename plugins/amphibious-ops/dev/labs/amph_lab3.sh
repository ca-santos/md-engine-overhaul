#!/bin/bash
# Embarkation lab 3, TWO game sessions. Session 1: embark 3 divisions + control, bind (organisation is held, rule "c"), command blocking (bound unit protected, control passes), time in port,
# the task force sails (clean screenshots: paused, Return instead of Escape), disembark one unit at the port (no penalty) and one as a beach landing (organisation x factor), leave one bound,
# wait for the autosave. Session 2: reload that autosave and check that the engine kept the transfer, the sidecar re-binds the unit, and it follows the task force again.
# Report: build/lab_report3.txt
NF="$(cd "$(dirname "$0")/../../../.." && pwd)"; cd "$NF" || exit 1
LOG=build/game/modkit/modkit.log; REP=build/lab_report3.txt; : > "$REP"
D="$HOME/Documents/Paradox Interactive/Hearts of Iron IV"; RESTORE_SRC="$HOME/Documents/hoi4-save-backups/amph-20261121-1552/continue_game.json"
restore_save() { [ -f "$RESTORE_SRC" ] && cp -c "$RESTORE_SRC" "$D/continue_game.json"; }
say() { echo "$*" | tee -a "$REP"; }
export MK_UI_CMDS="$NF/build/cmds.txt" MK_UI_OUT="$NF/build/out.txt" MK_UI_SHOTS="$NF/build/shots"; mkdir -p build/shots; : > build/cmds.txt; : > build/out.txt; rm -f build/shots/*.png /private/tmp/nf_lab_state /private/tmp/nf_lab_base_*.bin "$D/amph_bound.txt" 2>/dev/null
pgrep -x hoi4 >/dev/null && { say "game already running"; exit 1; }
start_game() { nohup ./hoi4nf run --yes -- -continuelastsave > build/run.out 2>&1 &
  for i in $(seq 1 80); do grep -q "P25 idle hook tick 1" "$LOG" 2>/dev/null && [ "$(find "$LOG" -mmin -4 | wc -l)" = 1 ] && break; sleep 3; done
  grep -q "P25 idle hook tick 1" "$LOG" || { say "game did not load"; restore_save; exit 2; }; sleep 20; }
lab() { pgrep -x hoi4 >/dev/null || { say "GAME DIED before: $1"; restore_save; exit 3; }; echo "$1" > /private/tmp/nf_lab_cmd; local n; n=$(wc -l < "$LOG"); ./hoi4nf inject plugins/amphibious-ops/dev/inject/amph_lab.cc >/dev/null 2>&1; sleep "${2:-4}"; tail -n +$((n+1)) "$LOG" | grep "INJ LAB" | grep -v "command '" | sed 's/^\[[0-9:]*\] INJ LAB //' | tee -a "$REP"; }
shot() { printf 'front\nkey 36\nwait 1\nshot %s\n' "$1" >> build/cmds.txt; sleep 6; }
fleetprov() { tail -n 60 "$LOG" | grep "INJ LAB fleet province" | tail -1 | awk '{print $NF}'; }
toggle() { ./hoi4nf inject tools/inject/unpause.mm >/dev/null 2>&1; sleep 2; }
speed() { for k in 1 2 3 4; do ./hoi4nf inject /private/tmp/nf_speed.mm >/dev/null 2>&1; sleep 1; done; }
restore_save; say "##### SESSION 1"; start_game
say "== A embark 3 + control, bind"; lab "embark" 40; lab "watch" 4
say "== B command blocking"; lab "block 1" 3; lab "submit_test 1" 5; lab "cmdlog" 3; lab "table" 3
say "== C time in port: organisation is held"; toggle; speed
for i in 1 2; do sleep 40; say "-- port sample $i"; lab "watch" 4; done
say "== D sail to 865"; lab "movetf 865" 4
for i in 1 2 3 4 5 6 7 8; do sleep 14; say "-- sample $i"; lab "watch" 4; if [ $((i % 4)) = 0 ]; then toggle; fp=$(fleetprov); [ -n "$fp" ] && lab "goto $fp" 3; shot "s1_sailing_$i"; toggle; fi; done
say "== E disembark: port (no penalty) and beach (penalty)"; lab "dis_port 1" 3; lab "dis_beach 2" 3; lab "table" 3; lab "watch" 4
say "== F control passes the funnel"; lab "block 1" 3; lab "submit_test 0" 5
say "== G wait for the autosave (continue_game.json change)"; T0=$(stat -f %m "$D/continue_game.json")
for i in $(seq 1 60); do sleep 8; [ "$(stat -f %m "$D/continue_game.json")" != "$T0" ] && break; done; say "autosave pointer: $(grep title "$D/continue_game.json" | head -1)"; lab "table" 3
toggle; sleep 1; kill -9 $(pgrep -x hoi4) 2>/dev/null; sleep 30
say "##### SESSION 2 (reload of the autosave; sidecar: $(cat "$D/amph_bound.txt" 2>/dev/null | wc -l) line(s))"; : > build/cmds.txt; start_game
say "== H after reload"; lab "table" 4; grep "sidecar rebind" "$LOG" | tail -2 | tee -a "$REP"
say "== I the rebound unit follows its task force again"; toggle; speed; lab "tf_bound 1562" 4
for i in 1 2 3 4 5 6; do sleep 14; say "-- reload sample $i"; lab "table" 4; done
toggle; sleep 1; kill -9 $(pgrep -x hoi4) 2>/dev/null; sleep 1; rm -f "$D/amph_bound.txt"; restore_save; pgrep -x hoi4 >/dev/null || say "game closed; save pointer restored"
