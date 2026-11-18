# Plugin peace-safeguard

Console commands for a peace conference that locks the UI: `mk_pc_exit` (mark your country done, same as Confirm and Exit), `mk_pc_pass` (pass your turn), `mk_pc_status` (log the state). A log observer prints `P22` lines about the conference window every few seconds while it is open. Hooks: `pc_win_update` (`0x101ea0540`), `pc_done` (`0x10137e400`), `pc_pass` (`0x10137e500`).
Activation `always`: it changes nothing unless a command is typed. Origin: a lock caused by typing the console command `ai` (AI off) during a peace conference; type `ai` again to turn the AI back on.
