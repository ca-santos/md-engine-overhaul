---
name: hoi4nf-division-designer
description: Work on the Division Designer screen (divisiondesignerview) in Hearts of Iron IV: the MEU panel, role storage by template id, dynamic tooltips, role dropdowns, equipment button. Use when changing anything in the designer window, its .gui or the amphibious-ops designer code.
---

# Division Designer (MEU panel)
> General interface rules and the update protocol: skill `hoi4nf-interface`, `docs/gui-interface-guide.md`.


Everything is written down in `docs/division-designer-panel.md` (read it first) and `docs/gui-dropdown.md`. Code: `plugins/amphibious-ops/src/meu_designer.h`, `meu_designer_ui.inc`, probes in `plugins/amphibious-ops/dev/`. Screen: `md-expansion/interface/divisiondesignerview.gui`, generated from the editor project `tools/gui-editor/projects/divisiondesignerview.json` (skill `hoi4nf-gui-editor`). The mod is loaded from `/Users/caue/Workspace/md-expansion` (`Documents/.../mod/md_expansion.mod`).

## Rules that cost runs
1. **Read `Documents/Paradox Interactive/Hearts of Iron IV/logs/error.log` first** (and after every start). Button `size` must be `{ x y }`, never `{ width height }`; no real line break in a `.yml` string. Both were the cause of "invisible widget" and "capital letters, no colours".
2. **Roles belong to the template id** (handle at `object+0x8` of a registered template), never to the name. The designer edits a working copy with no handle: resolve the registered template (`des_registered_id`). A template without id cannot have roles.
3. **Dynamic tooltip** = register the widget with `vfn 0x240(widget, view+0x38)`; no `pdx_tooltip` on it; match the hovered widget by name or pointer in `amph_des_tooltip`. Never pass the view pointer.
4. **Dropdown lists**: use a real `dropDownBoxType` (static cards in `expandedWindow`); lock with `dd+0x95b`, close with Toggle `0x10291b9a0`. Draw order is the file order; a list is only above its later siblings, so move other widgets to the window root before the lower dropdown.
5. **Clickable picture** = an icon with `nf::shared::bind_widget` (finder `0xa8`); a plain idea sprite is not drawn by a `buttonType`.
6. **Diagnostics**: injector snippets read memory with `mag::rd` only. A snippet that used `memcpy` on engine tables crashed the owner's game. Prefer plugin dev exports and log lines (`desdump`, `destips`).
7. After a `.gui` change: edit the project JSON, export with the editor server (start a second one with `GUI_EDITOR_PORT=5199` so the owner's open editor keeps its state), copy `out/divisiondesignerview/interface/*` and `gfx/*` into md-expansion, then run `python3 tools/gui_check.py <gui> --game <game> --mod <md-expansion> --yml <both loc files> --plugin-src plugins/amphibious-ops/src/meu_designer_ui.inc`, `./hoi4nf install`, `./hoi4nf test`, `./hoi4nf gui test`, and only then ask for ONE restart.

## Restarting the game
The owner has to say "pode" for each restart (the permission layer also asks). Kill with `pkill -x hoi4`, delete `build/game/modkit/modkit.log`, `./hoi4nf run --yes -- -continuelastsave`, wait for the marker `[amph] meu_config loaded`, then check crashes, `error.log` and the flow commands (`desdump`, `destips`). Never use the UI driver while the owner plays; `screencapture -l <window id>` (game window only, never the full screen) works only while the window is on screen.
