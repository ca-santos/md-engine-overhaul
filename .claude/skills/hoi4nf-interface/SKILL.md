---
name: hoi4nf-interface
description: Specialist for the game's interface in hoi4-new-features - .gui files, sprites, localisation, widgets driven by native code, tooltips, buttons, dropdowns, draw order, layout editor workflow, interface diagnostics. Use for ANY work on a screen, widget, tooltip, dropdown or button, and whenever an important interface finding appears (the finding must be recorded and this skill updated).
---

# Interface specialist

The knowledge lives in `docs/gui-interface-guide.md` (read the sections you need; it is the single source). Screen-specific: `docs/division-designer-panel.md`, `docs/gui-dropdown.md`, `docs/gui-editor.md`. Related skills: `hoi4nf-gui-binding` (native binding recipe), `hoi4nf-gui-editor` (the editor), `hoi4nf-division-designer`, `hoi4nf-inject` and `hoi4nf-research-before-test` (runs).

## Do this, in order
1. **Design in the editor project**, export with a second editor server (`GUI_EDITOR_PORT=5199`), copy `interface/` and `gfx/` into the mod (`/Users/caue/Workspace/md-expansion`). Never write into the game folder.
2. **Run the static checks** before any game run: `python3 tools/gui_check.py <gui> --game <game root> --mod <mod root> --yml <loc files> --plugin-src <plugin .inc>`; then `./hoi4nf install`, `./hoi4nf test`, `./hoi4nf gui test`.
3. **One batched run**, only after the owner says so. After the start read `error.log` (new lines) before looking at the screen, then the plugin log (`desdump`, `destips`).
4. **Report what is unverified** instead of claiming a fix.

## Rules that already cost runs (details and evidence in the guide)
- Button, edit box and expand button size is `size = { x y }`; containers, dropdowns, grids use `{ width height }`.
- A real line break inside a `.yml` string kills every later key; colour keys must exist in each language.
- A plain one-frame texture as `quadTextureSprite` ignores `size`; cornered tile sprites obey it; `tiled_window_1b*` sprites have 64 px corners and a scrollbar gutter; an idea sprite is not drawn by a button.
- Draw order and hit test = file order, later on top; a dropdown list is above its later siblings only.
- Native control: finders by type (`0x88` button, `0x98` text, `0xa8` icon, `0xc0` dropdown, `0x1f8` container); text only on text boxes; show/hide by flag + vfn; tint with `vfn 0xf8` (never alpha near 0 on a clickable widget); enable/disable `0x2a0/0x2a8`; click on a button `bind_button`, on an icon `bind_widget`.
- A button added to a screen (Confirmed by experiment 2026-11-26): plain `spriteType` WITHOUT `size` works (idea sprite too); cornered `GFX_mini_tooltip` quad needs `size { x y }`; `size` on a spriteType button or a plain texture as quad = invisible. Label via `buttonText`, tint via `set_widget_color`; an `alwaystransparent` ICON over a button is fine (Confirmed); a full-size text box over a button is suspected to break it (Inferred). Copy the game's button pitch for spacing.
- Dynamic tooltip = `vfn 0x240(widget, <the view's tooltip interface>)`, never the view pointer, no `pdx_tooltip`.
- Dropdown = real `dropDownBoxType` (static cards in `expandedWindow` are fine); lock byte `dd+0x95b`; close with Toggle `0x10291b9a0`; the engine closes it on an outside click.
- Probes read memory with `mag::rd` only; never walk engine tables from an injector snippet.

## Keep this skill and the guide current (mandatory)
Every important interface finding (a format rule, a native call, a draw-order effect, an error message, a how-to that worked or failed):
1. add it to `docs/gui-interface-guide.md` (section, evidence level, a row in the findings log, section 9);
2. update this skill if a rule or step changes;
3. add the check to `tools/gui_check.py` when a script can catch it;
4. say so in the commit message.
Do not leave a discovery only in the chat.
- Right click on a button: same signal constructor `0x101e1b900`, handler in argument 17 (OnRightClick slot; argument 15 is OnLeftClick). Example `bind_rc` in `plugins/missile-system/src/mk_raidui.h`; camera move `vfn +0x1d8` of global `0x10372be80` (confirmed in game, details in `docs/gui-interface-guide.md` section 9).
- Raid map icon window ("Plan Raid", `raid_map_details_window.gui`): the game sets its height to the sum of ALL target rows (list box is fixed at 275); the grid `max_slots` limits icons per row. Many rows in one icon = blank space. Keep targets per icon low (state targets instead of one building target per province). Details in `docs/gui-interface-guide.md` section 7.
