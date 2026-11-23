#!/bin/bash
# Embarkation lab 2: one automated session. (A) organisation effect of the engine's transport command (before/after, with and without path reset); (B) embark 3 + control and bind;
# (C) command funnel: a command touching a bound unit is dropped (block mode), the same command for the control unit passes; (D) ~25 game days in port with stats (organisation, strength, supply)
# bound vs control; (E) the task force sails, screenshots (paused, Escape pressed first); (F) unbind at the destination. Report: build/lab_report2.txt
NF="$(cd "$(dirname "$0")/../../../.." && pwd)"; cd "$NF" || exit 1
LOG=build/game/modkit/modkit.log; REP=build/lab_report2.txt; : > "$REP"
say() { echo "$*" | tee -a "$REP"; }
export MK_UI_CMDS="$NF/build/cmds.txt" MK_UI_OUT="$NF/build/out.txt" MK_UI_SHOTS="$NF/build/shots"; mkdir -p build/shots; : > build/cmds.txt; : > build/out.txt; rm -f build/shots/*.png; rm -f /private/tmp/nf_lab_state /private/tmp/nf_lab_base_*.bin 2>/dev/null
RESTORE_SRC="$HOME/Documents/hoi4-save-backups/amph-20261121-1552/continue_game.json"; RESTORE_DST="$HOME/Documents/Paradox Interactive/Hearts of Iron IV/continue_game.json"
restore_save() { [ -f "$RESTORE_SRC" ] && cp -c "$RESTORE_SRC" "$RESTORE_DST"; }   # the game rewrites continue_game.json (autosave) during a run: always start from the owner's AMPH.hoi4
restore_save
pgrep -x hoi4 >/dev/null && { say "game already running"; exit 1; }
nohup ./hoi4nf run --yes -- -continuelastsave > build/run.out 2>&1 &
for i in $(seq 1 80); do grep -q "P25 idle hook tick 1" "$LOG" 2>/dev/null && [ "$(find "$LOG" -mmin -4 | wc -l)" = 1 ] && break; sleep 3; done
grep -q "P25 idle hook tick 1" "$LOG" || { say "game did not load"; exit 2; }; sleep 20
lab() { pgrep -x hoi4 >/dev/null || { say "GAME DIED before: $1"; exit 3; }; echo "$1" > /private/tmp/nf_lab_cmd; local n; n=$(wc -l < "$LOG"); ./hoi4nf inject plugins/amphibious-ops/dev/inject/amph_lab.cc >/dev/null 2>&1; sleep "${2:-4}"; tail -n +$((n+1)) "$LOG" | grep "INJ LAB" | grep -v "command '" | sed 's/^\[[0-9:]*\] INJ LAB //' | tee -a "$REP"; }
shot() { printf 'front\nkey 53\nwait 1\nkey 53\nwait 1\nshot %s\n' "$1" >> build/cmds.txt; sleep 6; }
fleetprov() { tail -n 60 "$LOG" | grep "INJ LAB fleet province" | tail -1 | awk '{print $NF}'; }
pause_toggle() { ./hoi4nf inject tools/inject/unpause.mm >/dev/null 2>&1; sleep 2; }
say "== A organisation effect of the transport command"; lab "orgtest" 40
say "== B embark 3 + control, bind"; lab "embark" 40; lab "watch" 4
say "== C command funnel"; lab "block 1" 3; lab "submit_test 1" 5; lab "submit_test 0" 5; lab "cmdlog" 3; lab "watch" 4
say "== D time in port (unpause, speed 5), stats bound vs control"
pause_toggle; for k in 1 2 3 4; do ./hoi4nf inject /private/tmp/nf_speed.mm >/dev/null 2>&1; sleep 1; done
for i in 1 2 3; do sleep 45; say "-- port sample $i"; lab "watch" 4; done
say "== E sail"; lab "movetf 865" 4
for i in 1 2 3 4 5 6 7 8 9 10; do sleep 12; say "-- sample $i"; lab "watch" 4; if [ $((i % 3)) = 0 ]; then pause_toggle; fp=$(fleetprov); [ -n "$fp" ] && lab "goto $fp" 3; shot "t3_sailing_$i"; pause_toggle; fi; done
say "== F unbind at destination"; lab "watch" 4; lab "unbind" 3; sleep 10; lab "watch" 4; lab "cmdlog" 3; lab "stats" 3
pause_toggle; sleep 1; kill -9 $(pgrep -x hoi4) 2>/dev/null; sleep 1; restore_save; pgrep -x hoi4 >/dev/null || say "game closed"
