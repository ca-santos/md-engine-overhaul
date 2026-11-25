#!/bin/bash
# Chip visibility verification lab: verifies amphibious-ops activates on MD Expansion, hides chips on all ships with 0 embarked divisions
# (before embark, after embark on other ships, and after embark-mode cancel), and shows the chip only on task forces with embarked divisions.
NF="$(cd "$(dirname "$0")/../../../.." && pwd)"; cd "$NF" || exit 1
LOG=build/game/modkit/modkit.log; REP=build/lab_report38.txt; : > "$REP"
D="$HOME/Documents/Paradox Interactive/Hearts of Iron IV"
TEST_CONT="$HOME/Documents/hoi4-save-backups/amph-20261121-1552/continue_game.json"
OWNER_CONT="/private/tmp/nf_owner_continue_game.json"
SCB="/private/tmp/nf_owner_sidecars"

[ -f "$D/continue_game.json" ] && cp -c "$D/continue_game.json" "$OWNER_CONT"
mkdir -p "$SCB"; rm -f "$SCB"/*; cp "$D"/amph_bound*.txt "$SCB"/ 2>/dev/null; rm -f "$D/amph_bound.txt" "$D"/amph_bound_*.txt 2>/dev/null
restore_save() {
  [ -f "$OWNER_CONT" ] && cp -c "$OWNER_CONT" "$D/continue_game.json"
  rm -f "$D/amph_bound.txt" "$D"/amph_bound_*.txt 2>/dev/null
  cp "$SCB"/amph_bound*.txt "$D"/ 2>/dev/null
}
cleanup() { kill -9 $(pgrep -x hoi4) 2>/dev/null; sleep 1; restore_save; }
trap cleanup EXIT
say() { echo "$*" | tee -a "$REP"; }

pgrep -x hoi4 >/dev/null && { say "game already running"; exit 1; }
[ -f "$TEST_CONT" ] && cp -c "$TEST_CONT" "$D/continue_game.json"
nohup ./hoi4nf run --yes -- -continuelastsave > build/run.out 2>&1 &
for i in $(seq 1 80); do grep -q "P25 idle hook tick 1" "$LOG" 2>/dev/null && [ "$(find "$LOG" -mmin -4 | wc -l)" = 1 ] && break; sleep 3; done
grep -q "P25 idle hook tick 1" "$LOG" || { say "game did not load"; exit 2; }
sleep 15

say "== 1. Plugin activation and hooks =="
grep -E "plugin amphibious-ops|hook amph_" "$LOG" | tee -a "$REP"

flow() { pgrep -x hoi4 >/dev/null || { say "GAME DIED before: $1"; exit 3; }; echo "$1" > /private/tmp/nf_flow_cmd; local n; n=$(wc -l < "$LOG"); ./hoi4nf inject plugins/amphibious-ops/dev/inject/amph_flow.cc >/dev/null 2>&1; sleep "${2:-4}"; tail -n +$((n+1)) "$LOG" | grep -E "INJ FLOW|chip dump" | grep -v "no command" | sed 's/^\[[0-9:]*\] //' | tee -a "$REP"; }

flow "chiplog 1" 1
say "== 2. Naval view BEFORE embark (all chips must be hidden) =="
flow "seltf" 4
flow "cam 1562" 4
flow "chipdump" 12

say "== 3. Embark 3 divisions, switch to naval view (only embarked TF shows chip) =="
flow "sel 3" 4
flow "embark" 4
flow "seltf" 4
flow "cam 1562" 5
flow "chipdump" 12

say "== 4. Embark mode start + cancel (no empty ship chip exposed) =="
flow "modestart" 4
flow "modecancel" 3
flow "chipdump" 12

say "== done =="
