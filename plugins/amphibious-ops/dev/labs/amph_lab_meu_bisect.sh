#!/bin/bash
# Designer crash bisect: for each NF_MEU_DBG mode (0 full, 1 no button binding, 2 binding without tooltip owner, 3 bind only/no refresh) start the game, wait for load + 150 s, report alive/crash.
NF="$(cd "$(dirname "$0")/../../../.." && pwd)"; cd "$NF" || exit 1
LOG=build/game/modkit/modkit.log; REP=build/lab_report_bisect.txt; : > "$REP"; D="$HOME/Documents/Paradox Interactive/Hearts of Iron IV"; RESTORE_SRC="$HOME/Documents/hoi4-save-backups/amph-20261121-1552/continue_game.json"
restore_save() { [ -f "$RESTORE_SRC" ] && cp -c "$RESTORE_SRC" "$D/continue_game.json"; }
say() { echo "$*" | tee -a "$REP"; }
pgrep -x hoi4 >/dev/null && { say "game already running"; exit 1; }
for mode in ${MODES:-1 2 3}; do
  CR=$(ls -t "$D/crashes" 2>/dev/null | head -1); restore_save; rm -f "$LOG"
  NF_MEU_DBG=$mode nohup ./hoi4nf run --yes -- -continuelastsave > build/run.out 2>&1 &
  t0=$(date +%s); verdict=alive
  while [ $(( $(date +%s) - t0 )) -lt 200 ]; do
    pgrep -x hoi4 >/dev/null || { [ $(( $(date +%s) - t0 )) -gt 10 ] && { verdict=DIED; break; }; }
    [ "$(ls -t "$D/crashes" 2>/dev/null | head -1)" != "$CR" ] && { verdict=CRASH; break; }
    sleep 3
  done
  say "mode $mode: $verdict after $(( $(date +%s) - t0 )) s; amph lines: $(grep -c '\[amph\]' "$LOG" 2>/dev/null)"
  kill -9 $(pgrep -x hoi4) 2>/dev/null; sleep 4
done
restore_save; say done
