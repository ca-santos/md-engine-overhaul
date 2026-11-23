#!/bin/bash
# Flow lab: the player's flow through the plugin entry points that the console commands use (mk_embark, mk_disembark, mk_land, mk_amph), one session.
# Trip 1: select divisions, capacity refusal, embark, sail, refusal to disembark at sea, beach landing at sea.  Trip 2: embark again, sail back, port disembark.  Report: build/lab_report5.txt
NF="$(cd "$(dirname "$0")/../../../.." && pwd)"; cd "$NF" || exit 1
LOG=build/game/modkit/modkit.log; REP=build/lab_report5.txt; : > "$REP"; D="$HOME/Documents/Paradox Interactive/Hearts of Iron IV"; RESTORE_SRC="$HOME/Documents/hoi4-save-backups/amph-20261121-1552/continue_game.json"
restore_save() { [ -f "$RESTORE_SRC" ] && cp -c "$RESTORE_SRC" "$D/continue_game.json"; }
say() { echo "$*" | tee -a "$REP"; }
rm -f /private/tmp/nf_lab_state "$D/amph_bound.txt" 2>/dev/null
pgrep -x hoi4 >/dev/null && { say "game already running"; exit 1; }
restore_save; nohup ./hoi4nf run --yes -- -continuelastsave > build/run.out 2>&1 &
for i in $(seq 1 80); do grep -q "P25 idle hook tick 1" "$LOG" 2>/dev/null && [ "$(find "$LOG" -mmin -4 | wc -l)" = 1 ] && break; sleep 3; done
grep -q "P25 idle hook tick 1" "$LOG" || { say "game did not load"; restore_save; exit 2; }; sleep 20
flow() { pgrep -x hoi4 >/dev/null || { say "GAME DIED before: $1"; restore_save; exit 3; }; echo "$1" > /private/tmp/nf_flow_cmd; local n; n=$(wc -l < "$LOG"); ./hoi4nf inject plugins/amphibious-ops/dev/inject/amph_flow.cc >/dev/null 2>&1; sleep "${2:-5}"; tail -n +$((n+1)) "$LOG" | grep "INJ FLOW" | grep -v "no command" | sed 's/^\[[0-9:]*\] INJ FLOW //' | tee -a "$REP"; }
tfprov() { tail -n 30 "$LOG" | grep "INJ FLOW | where" | tail -1 | awk '{print $6}'; }
toggle() { ./hoi4nf inject tools/inject/unpause.mm >/dev/null 2>&1; sleep 2; }
speed() { for k in 1 2 3 4; do ./hoi4nf inject /private/tmp/nf_speed.mm >/dev/null 2>&1; sleep 1; done; }
say "== 0 capacity of the task forces in the save"; flow "report" 20
say "== 1 select 25 divisions and embark (capacity must refuse the surplus)"; flow "sel 25" 40; flow "embark" 25; flow "report" 20
say "== 2 sail to 865 and check the units follow; disembark at sea must be refused"; toggle; speed; flow "tf 865" 6
mid=0; for i in $(seq 1 14); do sleep 8; flow "table" 6; flow "where" 6; p=$(tfprov); say "   (task force province $p)"; if [ "$p" != "1562" ] && [ "$p" != "865" ] && [ -n "$p" ] && [ $mid = 0 ]; then mid=1; say "== 3 at sea: disembark (refused) then beach landing at 865"; flow "selbound" 6; flow "disembark" 6; flow "land 865" 6; flow "table" 6; fi; [ "$p" = "865" ] && break; done
say "== 4 arrival: report"; flow "report" 20
say "== 5 embark again at 865 (divisions that landed are selected too), sail back, port disembark"; flow "sel 6" 40; flow "embark" 8; flow "tf 1562" 6
for i in $(seq 1 16); do sleep 8; flow "table" 6; flow "where" 6; p=$(tfprov); say "   (task force province $p)"; [ "$p" = "1562" ] && break; done
flow "selbound" 6; flow "disembark" 6; flow "table" 6; flow "report" 20
toggle; sleep 1; kill -9 $(pgrep -x hoi4) 2>/dev/null; sleep 1; restore_save; pgrep -x hoi4 >/dev/null || say "game closed; save pointer restored"
