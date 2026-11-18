# Plugin dev-research (developer tools, manual activation)

- `phase15_uiprobe.cc`: logs the first calls of four UI functions (`P26 ...`).
- `phase18_navprobe.cc`: logs selection, view history and map mode functions with a backtrace (`P30 ...`).
- `ui_driver.mm`: in-process driver: screenshots (`shot <name>`) and key presses from a command file (`MK_UI_CMDS`, `MK_UI_OUT`, `MK_UI_SHOTS`). Mouse clicks do not register.
Activate with `local/local.json` or `NF_ACTIVATE=dev-research`. Never for players. See the skill `hoi4nf-probe-session`.
