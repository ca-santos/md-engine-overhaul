#!/bin/bash
# Embarkation lab: ONE automated game session that exercises (see docs/amphibious-embarkation-plan.md, P0):
#  1 embark 3 divisions + 1 control, bind them to the fleet (inert in port)      2 survival while time runs (transfer alive, no re-routing, no teleport)
#  3 raw-word diff of a bound unit vs the control unit (organisation/strength/supply effects)      4 task force sails (CNavalMoveCommand) and the bound units follow
#  5 camera + screenshots at each phase (counters at sea)      6 unbind at the destination port: does the engine disembark them?
# Usage: plugins/amphibious-ops/dev/labs/amph_lab.sh   (needs ./hoi4nf install done; leaves the game closed; report in build/lab_report.txt)
NF="$(cd "$(dirname "$0")/../../../.." && pwd)"; cd "$NF" || exit 1
LOG=build/game/modkit/modkit.log; REP=build/lab_report.txt; : > "$REP"
say() { echo "$*" | tee -a "$REP"; }
export MK_UI_CMDS="$NF/build/cmds.txt" MK_UI_OUT="$NF/build/out.txt" MK_UI_SHOTS="$NF/build/shots"; mkdir -p build/shots; : > build/cmds.txt; : > build/out.txt; rm -f build/shots/*.png
RESTORE_SRC="$HOME/Documents/hoi4-save-backups/amph-20261121-1552/continue_game.json"; RESTORE_DST="$HOME/Documents/Paradox Interactive/Hearts of Iron IV/continue_game.json"
restore_save() { [ -f "$RESTORE_SRC" ] && cp -c "$RESTORE_SRC" "$RESTORE_DST"; }   # the game rewrites continue_game.json (autosave) during a run: always start from the owner's AMPH.hoi4
restore_save
pgrep -x hoi4 >/dev/null && { say "game already running"; exit 1; }
nohup ./hoi4nf run --yes -- -continuelastsave > build/run.out 2>&1 &
for i in $(seq 1 80); do grep -q "P25 idle hook tick 1" "$LOG" 2>/dev/null && [ "$(find "$LOG" -mmin -4 | wc -l)" = 1 ] && break; sleep 3; done
grep -q "P25 idle hook tick 1" "$LOG" || { say "game did not load"; exit 2; }; sleep 20
lab() { pgrep -x hoi4 >/dev/null || { say "GAME DIED before: $1"; exit 3; }; echo "$1" > /private/tmp/nf_lab_cmd; local n; n=$(wc -l < "$LOG"); ./hoi4nf inject plugins/amphibious-ops/dev/inject/amph_lab.cc >/dev/null 2>&1; sleep "${2:-4}"; tail -n +$((n+1)) "$LOG" | grep "INJ LAB" | grep -v "command '" | sed 's/^\[[0-9:]*\] INJ LAB //' | tee -a "$REP"; }
shot() { printf 'front\nwait 1\nshot %s\n' "$1" >> build/cmds.txt; sleep 4; }
fleetprov() { tail -n 40 "$LOG" | grep "INJ LAB fleet province" | tail -1 | awk '{print $NF}'; }
say "== 0 start $(date +%H:%M:%S)"; lab "goto 1562" 3; shot t0_port
say "== 1 embark"; lab "embark" 40; lab "goto 1562" 3; shot t1_embarked_in_port; lab "watch" 4
say "== 2 time passes with the bound units in port (unpause, speed 5)"
./hoi4nf inject tools/inject/unpause.mm >/dev/null 2>&1; sleep 2; for k in 1 2 3 4; do ./hoi4nf inject /private/tmp/nf_speed.mm >/dev/null 2>&1; sleep 1; done
sleep 25; lab "watch" 4; shot t2_after_time
say "== 3 task force sails to 865"; lab "movetf 865" 4
for i in 1 2 3 4 5 6 7 8 9 10; do sleep 12; say "-- sample $i"; lab "watch" 4; fp=$(fleetprov); if [ -n "$fp" ] && [ $((i % 3)) = 0 ]; then lab "goto $fp" 3; shot "t3_sailing_$i"; fi; done
say "== 4 arrival check: unbind and let the engine finish"; lab "watch" 4; lab "unbind" 3; sleep 10; lab "watch" 4; lab "goto 865" 3; shot t4_after_unbind
say "== 5 end"; lab "stats" 3
printf 'key 49 \n' >> build/cmds.txt; sleep 2; kill -9 $(pgrep -x hoi4) 2>/dev/null; sleep 1; restore_save; pgrep -x hoi4 >/dev/null || say "game closed"
