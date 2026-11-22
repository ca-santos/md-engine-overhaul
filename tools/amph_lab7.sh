#!/bin/bash
# Counter lab: embark 3, zoom the camera on the port and at sea, try counter bucket slots. Shots in build/shots7
NF="$(cd "$(dirname "$0")/.." && pwd)"; cd "$NF" || exit 1
LOG=build/game/modkit/modkit.log; REP=build/lab_report7.txt; : > "$REP"; D="$HOME/Documents/Paradox Interactive/Hearts of Iron IV"; RESTORE_SRC="$HOME/Documents/hoi4-save-backups/amph-20261121-1552/continue_game.json"
restore_save() { [ -f "$RESTORE_SRC" ] && cp -c "$RESTORE_SRC" "$D/continue_game.json"; }
say() { echo "$*" | tee -a "$REP"; }
export MK_UI_CMDS="$NF/build/cmds7.txt" MK_UI_OUT="$NF/build/out7.txt" MK_UI_SHOTS="$NF/build/shots7"; mkdir -p build/shots7; rm -f build/shots7/*; : > build/cmds7.txt; : > build/out7.txt; rm -f "$D/amph_bound.txt" 2>/dev/null
pgrep -x hoi4 >/dev/null && { say "game already running"; exit 1; }
restore_save; nohup ./hoi4nf run --yes -- -continuelastsave > build/run.out 2>&1 &
for i in $(seq 1 80); do grep -q "P25 idle hook tick 1" "$LOG" 2>/dev/null && [ "$(find "$LOG" -mmin -4 | wc -l)" = 1 ] && break; sleep 3; done
grep -q "P25 idle hook tick 1" "$LOG" || { say "game did not load"; restore_save; exit 2; }; sleep 20
flow() { pgrep -x hoi4 >/dev/null || { say "GAME DIED before: $1"; restore_save; exit 3; }; echo "$1" > /private/tmp/nf_flow_cmd; local n; n=$(wc -l < "$LOG"); ./hoi4nf inject tools/inject/amph_flow.cc >/dev/null 2>&1; sleep "${2:-5}"; tail -n +$((n+1)) "$LOG" | grep "INJ FLOW" | grep -v "no command" | sed 's/^\[[0-9:]*\] INJ FLOW //' | tee -a "$REP"; }
cmd() { echo "$1" >> build/cmds7.txt; sleep "${2:-3}"; }
toggle() { ./hoi4nf inject tools/inject/unpause.mm >/dev/null 2>&1; sleep 2; }
speed() { for k in 1 2 3 4; do ./hoi4nf inject /private/tmp/nf_speed.mm >/dev/null 2>&1; sleep 1; done; }
cmd front 2
say "== before embark: zoom on port 1562"; flow "cam 1562" 4; cmd "scroll 960 540 -8" 6; cmd "shot a_before" 3
flow "sel 3" 40; flow "embark" 25; flow "cam 1562" 4; cmd "shot b_embarked_default" 3
say "== sail"; cmd front 2; toggle; speed; cmd "shot speedcheck" 2; flow "tf 865" 6
for i in 1 2 3 4 5 6; do sleep 12; flow "where" 5; p=$(tail -n 30 "$LOG" | grep "INJ FLOW | where" | tail -1 | awk '{print $6}'); if [ "$p" != "1562" ]; then flow "cam $p" 5; cmd "shot sea$i" 3; fi; [ "$p" = "865" ] && break; done
toggle; sleep 1; kill -9 $(pgrep -x hoi4) 2>/dev/null; sleep 1; restore_save; say "done"
