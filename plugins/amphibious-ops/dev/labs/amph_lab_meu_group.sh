#!/bin/bash
# Grupo MEU phase 4 lab: load the test save in its own game session, select divisions, give their templates roles in memory, form / list / detach / disband a MEU group (flow injector, no UI driver). Restores the save and the roles file at the end.
NF="$(cd "$(dirname "$0")/../../../.." && pwd)"; cd "$NF" || exit 1
LOG=build/game/modkit/modkit.log; REP=build/lab_report_meugroup.txt; : > "$REP"; D="$HOME/Documents/Paradox Interactive/Hearts of Iron IV"; RESTORE_SRC="$HOME/Documents/hoi4-save-backups/amph-20261121-1552/continue_game.json"
restore_save() { [ -f "$RESTORE_SRC" ] && cp -c "$RESTORE_SRC" "$D/continue_game.json"; }
say() { echo "$*" | tee -a "$REP"; }
pgrep -x hoi4 >/dev/null && { say "game already running"; exit 1; }
BK="$NF/build/roles_backup"; rm -rf "$BK"; mkdir -p "$BK"; cp -c "$D"/amph_meu_roles_*.txt "$D"/amph_meu_groups_*.txt "$BK"/ 2>/dev/null
restore_roles() { rm -f "$D"/amph_meu_roles_*.txt "$D"/amph_meu_groups_*.txt; cp -c "$BK"/amph_meu_*.txt "$D"/ 2>/dev/null; }
CR=$(ls -t "$D/crashes" 2>/dev/null | head -1)
restore_save; rm -f "$LOG"; nohup ./hoi4nf run --yes -- -continuelastsave > build/run.out 2>&1 &
for i in $(seq 1 80); do grep -q "\[amph\] meu_config loaded" "$LOG" 2>/dev/null && break; sleep 3; done
grep -q "\[amph\] meu_config loaded" "$LOG" || { say "game did not load"; [ "$(ls -t "$D/crashes" | head -1)" != "$CR" ] && say "NEW CRASH folder"; kill -9 $(pgrep -x hoi4) 2>/dev/null; restore_save; exit 2; }
sleep 25
grep -E "template id field|meu groups loaded|meu_roles loaded" "$LOG" | cut -c1-200 | tee -a "$REP"
flow() { echo "$1" > /private/tmp/nf_flow_cmd; local n; n=$(wc -l < "$LOG"); ./hoi4nf inject plugins/amphibious-ops/dev/inject/amph_flow.cc >/dev/null 2>&1; sleep "${2:-4}"; tail -n +$((n+1)) "$LOG" | grep -E "\[amph\]|INJ" | cut -c1-330 | tee -a "$REP"; }
say "== pick 6 divisions near the Bonhomme Richard (file, not the game selection) and show their templates"; flow "meupick 6"; flow "unitroles"
say "== roles in memory (DEFAULT recipe), then form"; flow "meuroles 0"; flow "unitroles"; flow "meuform 0" 6; flow "meulist"
say "== sidecar file with a live group, then reload it from the file (what a game load does)"; cat "$D"/amph_meu_groups_*.txt | cut -c1-200 | head -12 | tee -a "$REP"; flow "meureload"
say "== a second form with the same divisions must refuse them"; flow "meuform 0" 6
say "== detach the first selected division only"; flow "meudetach" 6; flow "meulist"
say "== disband group 1, list"; flow "meudisband 1"; flow "meulist"
say "== sidecar file"; ls -la "$D"/amph_meu_groups_*.txt 2>&1 | tee -a "$REP"; cat "$D"/amph_meu_groups_*.txt 2>/dev/null | head -12 | tee -a "$REP"
sleep 10
say "== errors"; grep -iE "amph.*(error|fail|crash)" "$LOG" | tail -5 | tee -a "$REP"
pgrep -x hoi4 >/dev/null && say "game alive" || say "GAME DIED"
kill -9 $(pgrep -x hoi4) 2>/dev/null; sleep 1; restore_save; restore_roles; say done
