#!/bin/bash
# Grupo MEU phase 3 lab: load the test save, check plugin/hooks in modkit.log, run meueval (template eligibility, tech level) via the flow injector. No UI driver.
NF="$(cd "$(dirname "$0")/../../../.." && pwd)"; cd "$NF" || exit 1
LOG=build/game/modkit/modkit.log; REP=build/lab_report_meud.txt; : > "$REP"; D="$HOME/Documents/Paradox Interactive/Hearts of Iron IV"; RESTORE_SRC="$HOME/Documents/hoi4-save-backups/amph-20261121-1552/continue_game.json"
restore_save() { [ -f "$RESTORE_SRC" ] && cp -c "$RESTORE_SRC" "$D/continue_game.json"; }
say() { echo "$*" | tee -a "$REP"; }
pgrep -x hoi4 >/dev/null && { say "game already running"; exit 1; }
BK="$NF/build/roles_backup"; rm -rf "$BK"; mkdir -p "$BK"; cp -c "$D"/amph_meu_roles_*.txt "$BK"/ 2>/dev/null
restore_roles() { rm -f "$D"/amph_meu_roles_*.txt; cp -c "$BK"/amph_meu_roles_*.txt "$D"/ 2>/dev/null; }
CR=$(ls -t "$D/crashes" 2>/dev/null | head -1)
restore_save; rm -f "$LOG"; nohup ./hoi4nf run --yes -- -continuelastsave > build/run.out 2>&1 &
for i in $(seq 1 80); do grep -q "\[amph\] meu_config loaded" "$LOG" 2>/dev/null && break; sleep 3; done
grep -q "\[amph\] meu_config loaded" "$LOG" || { say "game did not load"; [ "$(ls -t "$D/crashes" | head -1)" != "$CR" ] && say "NEW CRASH folder"; kill -9 $(pgrep -x hoi4) 2>/dev/null; restore_save; exit 2; }
sleep 25
say "== modkit.log: dylibs / hooks"; grep -E "dylib\(s\)|amph_des_|hook count|hooks" "$LOG" | cut -c1-200 | head -20 | tee -a "$REP"
flow() { echo "$1" > /private/tmp/nf_flow_cmd; local n; n=$(wc -l < "$LOG"); ./hoi4nf inject plugins/amphibious-ops/dev/inject/amph_flow.cc >/dev/null 2>&1; sleep "${2:-4}"; tail -n +$((n+1)) "$LOG" | grep -E "\[amph\]|INJ FLOW" | cut -c1-330 | tee -a "$REP"; }
say "== meueval"; flow meueval 5 | head -4
say "== desdump (widgets found, active template)"; flow desdump
say "== desrefresh"; flow desrefresh
say "== desrole INFANTRY, dessec FIRES, then clear"; flow "desrole 2"; flow "dessec 4"; flow desdump; flow "desrole 0"; flow "dessec 0"
sleep 20
say "== errors"; grep -iE "amph.*(error|fail|crash)" "$LOG" | tail -5 | tee -a "$REP"
pgrep -x hoi4 >/dev/null && say "game alive" || say "GAME DIED"
kill -9 $(pgrep -x hoi4) 2>/dev/null; sleep 1; restore_save; restore_roles; say done
