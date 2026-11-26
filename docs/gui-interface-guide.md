# Interface guide: .gui files, native control of widgets, tooltips, dropdowns, buttons

The single place for what we know about the game's interface (macOS x86_64 build, `slide` 0). Each fact has an evidence level: **Confirmed** (decompiled and/or seen in a run), **Inferred** (deduced, not run). Specific screens: `division-designer-panel.md` (Division Designer), `gui-dropdown.md` (dropdown engine research), `gui-editor.md` (the layout editor), `engine-facts.md` section "GUI patterns" (older raid-panel facts), `troubleshooting.md` (errors by date).

**Rule: every important interface finding is added here (with its evidence level and the date), and the skill `hoi4nf-interface` is updated in the same change** (see section 10).

## 1. Workflow for a screen change (do it in this order)
1. Edit the layout in the editor project (`tools/gui-editor/projects/<screen>.json`) or the `.gui` directly. Never design coordinates by hand when the editor can do it (`gui-editor.md`).
2. Export: `POST /api/export` of the project (a second editor server on another port keeps the owner's open editor intact: `GUI_EDITOR_PORT=5199 node server/server.ts`). Copy `out/<screen>/interface/*` and `gfx/*` into the mod (`/Users/caue/Workspace/md-expansion`). Exports never go into `../hoi4.app`.
3. Static checks: `python3 tools/gui_check.py <file.gui> --game <game root> --mod <mod root> --yml <loc files> --plugin-src <plugin .inc>` (braces, button size form, undefined sprites, duplicate names, line breaks in `.yml`, names the plugin looks up vs widget types). Then `./hoi4nf install`, `./hoi4nf test`, `./hoi4nf gui test`.
4. ONE game run for the whole batch (the owner approves each restart). After the start read `Documents/Paradox Interactive/Hearts of Iron IV/logs/error.log` first (section 8), then the plugin log lines (`desdump`, `destips`).
5. A `.gui` file in a mod replaces the whole window of the same file name: copy the full base file and keep it in sync with the base mod.

## 2. The .gui format: rules and widget reference (Confirmed)
- Sizes: `containerWindowType`, `dropDownBoxType`, `gridBoxType`, `expandedWindow`: `size = { width = W height = H }`. **`buttonType`, `editBoxType`, `expandButton`: `size = { x = W y = H }`**. The wrong form logs `Malformed token: height, near line N` and the size is ignored (widget invisible or the wrong size).
- Percent sizes are written `100%%` in the files we generate and read.
- `position = { x y }` is relative to the parent; negative values and `Orientation = UPPER_RIGHT | LOWER_LEFT | CENTER ...` anchor to the other edges (the dropdown expand button is `UPPER_RIGHT` with `x = -9`: if the dropdown has no size the arrow jumps to the left edge).
- Draw order and hit test follow the order in the file, per container: **later = on top**. A dropdown list is drawn above its later siblings only. To put list A above dropdown B above a widget W: W goes to a container earlier than B (the window root before B), A stays in a later container.
- Names: a finder returns the first widget with that name; keep names unique inside one parent (`tools/gui_check.py` checks).
- Containers can have `background = { name quadTextureSprite|spriteType position }`, `clipping`, `verticalScrollbar`, `moveable`, `Orientation`. A container without `size` takes a default; give containers a size.
- Text boxes (`instantTextBoxType`): `font`, `text` (a localisation key or literal), `format = left|right|center|centre`, `fixedsize = yes`, `maxWidth`, `maxHeight`, `multiline = no`, `vertical_alignment = center`, `borderSize = { x = 0 y = 0 }`, `alwaystransparent = yes`. **With `fixedsize = yes` and a width, a longer text is cut with "..." by the engine** (seen on the stat rows); `multiline = no` keeps one line. The engine has no per-row automatic width: reserve width by a fixed `maxWidth`.
- `alwaystransparent = yes` on an icon or text makes it ignore the mouse for the purpose of tooltips and (as far as seen) clicks; it is not visible in the first 0xa8 bytes of the widget.
- Mouse: `pdx_tooltip = "KEY"` gives a static tooltip; `clicksound`, `shortcut = "ESCAPE"` on buttons.
- The editor generator emits all of this; `tools/gui-editor/tests/sizes.test.ts` guards the button size form.

## 3. Sprites and textures (Confirmed)
- `spriteType` (plain texture, drawn at its natural size, `scale` on icons/buttons), `quadTextureSprite` (a sprite drawn into the widget size). **A plain one-frame texture used as `quadTextureSprite` ignores `size`** (drawn at its own size); a **cornered tile sprite** (`corneredTileSpriteType`, `borderSize`) obeys it. `GFX_mini_tooltip` (border 12) is the dark card/box; `GFX_tiled_window_1b_thin_border` (and `..._1b_border`) have 64 px corners and a scrollbar gutter on the right: do not use them as the background of a list without a scrollbar.
- Frames: `noOfFrames = N` splits the texture into N frames side by side (buttons: normal, hover, pressed, disabled). A button sprite with a shader (`effectFile = "gfx/FX/buttonstate.shader"`, e.g. `GFX_closebutton`, `noOfFrames = 1`) gets hover/press states from the shader.
- **An idea sprite (single frame, `GFX_idea_*`) is not drawn by a `buttonType`** (tried with `spriteType` and `quadTextureSprite`); as an `iconType` it is. For a clickable picture use an icon with a click listener (section 6).
- Backgrounds like `GFX_division_designer_popup_bg` are plain textures drawn at natural size (the window is 1200x820, the texture 1200x720).
- The editor makes sprites from sheets (`tools/gui-editor/icons/sheets/<name>/sheet.json`, tiles) and writes DDS + `.gfx` (`GFX_nfe_<sheet>_<tile>`); see `gui-editor.md`.
- Sprite names used in a `.gui` must be defined in a `.gfx` of the game or of a mod (`tools/gui_check.py` checks).

## 4. Text and localisation (Confirmed)
- Localisation files `localisation/<language>/<name>_l_<language>.yml`, UTF-8 with BOM, first line `l_english:`, one key per line ` KEY:0 "text"`. **A string with a real line break stops the parser ("Expected colon(:) at line N" in `error.log`) and every key after it is lost** (symptom: texts fall back to the plugin's default, role names in capitals, no colours). Use `\n`.
- Colour markup must come from localisation keys read through the engine function (`chip_loc` -> `FUN_10281c840`): keys `MK_AMPH_G` (`§G` green), `MK_AMPH_Y` (yellow), `MK_AMPH_R` (red), `MK_AMPH_E` (`§!` end), `MK_AMPH_GRAY` (`§g` grey). A literal section sign in C++ text is shown as text. Define the colour keys in **every** language file.
- Set a text box text: `FUN_1029624a0(textbox, std::string*)`, for **text boxes only** (on a button it calls a null slot and crashes). A button label is a separate text box placed on top of it (`alwaystransparent`).
- Tooltip text is a `std::string` pair in the tooltip object (title at `+0`, body at `+0x18`); `\n` works; colour keys work.

## 5. Finding widgets from native code (Confirmed)
Container vfns, call `(container, name, len, flag)`: `+0x88` button, `+0x98` text box, `+0xa8` icon, `+0xc0` dropdown, `+0x1f0` grid box, `+0x1f8` container window. The 4th argument `1` logs `Could not find "<name>" in window <parent>` in `error.log` when the name is missing (and returns a shared dummy widget), `0` is silent. A returned pointer must be 8-aligned (`nf::shared::find_in` filters others). A missing name returns one shared dummy widget: compare with the result of a lookup of a name that does not exist to tell real from missing (`find_real`). **The finder type must match the widget type** (`tools/gui_check.py --plugin-src` checks); an icon is not found by `+0x88`.
For a widget on a CGuiObject: name = `vfn 0xa8(widget)` returns a libc++ string (byte 0 bit 0 = long form: size at `+8`, data at `+0x10`; short form: size = byte0>>1, data at `+1`). The container finders and this name getter share the slot `0xa8` but belong to different classes (call the name getter only on a widget).

## 6. Controlling widgets from a plugin (Confirmed unless marked)
- **Show / hide a widget** (button, icon, text): hide = `vfn 0x80` and set bit `0x10` of the byte at `+0x65`; show = clear the bit, then `vfn 0x78` (`nf::shared::show_widget`). **A container**: the CGuiObject is at `container+0x30` and the flag byte at `container+0x95` (`show_container`).
- **Colour / tint**: `vfn 0xf8(widget, colorObject)` with a colour object (vtable `0x1036b4910`, floats r g b a at `+0x10`). Works on buttons and icons (multiplies the sprite colour: a dark sprite barely changes). **Alpha near 0 (0.02) on a button made it unclickable**: do not use transparency tricks on a clickable widget.
- **Enable / disable a button**: `vfn 0x2a0` / `0x2a8` (state field `+0x9c`, 3 = disabled). A one-frame sprite has no disabled picture: also tint the child icons and write the text with `§g`.
- **Click on a button**: `nf::shared::bind_button(cont, owner, name, handler, false)` (signal constructor `0x101e1b900`, added to the list at `button+0x70`; the handler receives `owner`). **Click on an icon**: `nf::shared::bind_widget(cont, owner, 0xa8, name, handler)` (CIcon derives from CButton, same signal list; the icon must not be `alwaystransparent`). Bind each widget once (a second listener makes a click run twice): keep a set of bound pointers and clear it when the window is rebuilt.
- **Running a game click handler yourself**: the handler is a closure object `{vptr, captured this}`; call its invoke function with a fake `{0, view}` (example: the equipment toggle `0x101cc9080`). Validate the objects first.
- **Dynamic tooltip** for a widget of a view: the owner is the view's tooltip *interface* (pointer its setup passes to `root->vfn 0x248`; Division Designer `view+0x38`; map chips `item+0x18`). Register each widget with `vfn 0x240(widget, interface)` (works on buttons, icons, text boxes); hook the view's tooltip function (it receives `hovered` and the tooltip object); the widget must have no `pdx_tooltip`. Passing the view pointer instead of the interface crashed the template select. Details `division-designer-panel.md`.
- **State is lost when a window is rebuilt or reloaded**: re-learn widgets from every hook (`des_ensure`), clear per-widget sets when the root changes, never rely on the setup alone (the load poll once wiped it).

## 7. Dropdowns, lists and grids (Confirmed in a run, details `gui-dropdown.md`)
- A `dropDownBoxType` needs only `expandButton` and `expandedWindow` (the engine logs an error if one is missing). Engine object: `dd+0x940` expand button, `+0x948` expanded window, `+0x950` header container, `+0x958` open flag, `+0x95b` **locked** (Toggle does nothing), global `DAT_1037ee870` = the open dropdown. Toggle = `0x10291b9a0`.
- The engine opens and closes it (button click), closes the other open dropdown and **closes it on a click elsewhere**. Static cards (buttons, icons, texts) can live directly in `expandedWindow` (no grid): this is how the role lists work. After a pick, close with `if (*(char*)(dd+0x958)) Toggle(dd)`.
- To forbid opening: set the lock byte (`dd+0x95b = 1`) and disable the expand button; disabling the button alone still opened the list.
- The expand button keeps the engine name `expand_button`; tell two dropdowns apart by pointer.
- Position: `position` (hidden place, offscreen) and `show_position` (shown place) are relative to the dropdown; `show_animation_type`, `hide_animation_type`, `animation_time`. A list of dynamic items needs the engine item constructor (see `gui-dropdown.md`, Inferred); static cards need none.
- Grid boxes (`gridBoxType`): `slotsize`, `max_slots_horizontal/vertical`, `format = UPPER_LEFT`; clear/add items with the engine functions listed in `gui-dropdown.md`.

## 8. Diagnostics (Confirmed)
`Documents/Paradox Interactive/Hearts of Iron IV/logs/error.log` lists every parse problem of the mod at start. Read the lines added by the last start (note the line count before the run).

| Message | Meaning |
|---|---|
| `Malformed token: height, near line N` in a `.gui` | a button/edit box has `size = { width height }`; use `{ x y }` |
| `Expected colon(:) at line N and column 3 in localisation/...yml` | a string with a real line break; every later key is lost |
| `Could not find "X" in window Y` | a finder was called with flag 1 for a name that is not there |
| `Could not find "expandedWindow"/"expandButton" element in dropdownbox` | the dropdown definition lacks the mandatory part |
| sprite not drawn, no message | the sprite is of a type the widget cannot draw (idea sprite in a button), or a plain texture ignores `size` |

Other tools: plugin log lines (`modkit.log`), flow commands (`desdump`, `destips`, `desrefresh`), read-only probes in `plugins/amphibious-ops/dev/inject/` (widget flags, geometry, equipment click), window capture `screencapture -l <window id>` of the game window only (never the full screen; it can fail while the window is not on screen). **Probes read memory only with `mag::rd`** (a `memcpy` walk of engine tables crashed the owner's game). Do not use the UI driver while the owner plays.

## 9. Findings log (what went wrong and what fixed it, newest first)
| Date | Finding | Fix |
|---|---|---|
| 2026-11-26 | **Tooltip hooks for the fleet screen** (found by decompilation, **Inferred**, not run yet): `CTaskForceViewEntry::vfn0` `0x101e15430` `(entry, hovered, tooltip)` is the tooltip function of the task force header in `naviesview.gui`; its constructor registers its own widgets with `vfn 0x240(widget, entry)` (the owner is the entry itself). A widget of ours (`iconType mk_amph_meu_info`) gets the same registration and is recognised by pointer in the hook. `CNavyTheaterTaskForceItem::vfn33` `0x101f50cb0` `(item, _, tip)` is the tooltip of a task force row in the fleet list (task force key at `item+0x540`, title at `tip+0`, body at `tip+0x18`, returns 1 when it filled the tooltip). Map naval counters: the counter hook `0x1019dc910` already receives every hovered widget; the text there is `*(std::string*)tooltip_obj` | hooks `amph_tf_tooltip`, `amph_theater_tf_tooltip`; texts built in `meu_ships_rt.inc` (all from localisation keys `MK_MEU_TT_*`, `MK_AMPH_ERR_*`, no transport weight) |
| 2026-11-26 | Army header final: MEU button = the horse button's sprite (`GFX_motorization_level_toggle_btn`, plain `spriteType`, no `size`) at x=264 with the LHA icon (`sheet:role_lha_hoi4_24x24/lha`) on top, select all moved to x=219; drawn, hovered, clicked and formed/disbanded a group in the owner's game | Confirmed |
| 2026-11-26 | **Button experiment in the army list** (six test buttons A-F added at the end of `army_badge_view`, each with a click listener and tooltip owner, owner looked at the screen): **A** `spriteType` select-all sprite + `font` (copy of the game button), **C** `spriteType` of the unassign sprite, **E** `spriteType` idea sprite (scale 0.4), **F** `spriteType` 2-frame strip: all four were drawn, hovered and clicked. **B** `spriteType` + explicit `size` and **D** `quadTextureSprite` of the plain select-all sprite + `size` were NOT drawn and got no events. The text labels (small, in a corner) were drawn for all six | **Confirmed**: a plain `spriteType` button works without `size` (even with an idea sprite) and breaks with `size`; a cornered quad needs `size`; a plain texture as quad + size is invisible. The earlier failures (MEU plain button with a full-size `alwaystransparent` TEXT BOX over it, designer equipment button with an icon over it) were not explained by the experiment. **Correction (same day, final MEU button)**: an `alwaystransparent` ICON on top of a plain `spriteType` button works (the square MEU button with the LHA picture on top, copied from the horse button, was drawn, hovered and clicked), so an overlaid icon is not the cause; a full-size overlaid text box is still suspected (Inferred) |
| 2026-11-26 | MEU button in the army header (`buttonType` + plain `spriteType` copied from `select_all_button`): the widget object was fine (visible, enabled, position right, listener list filled, flags identical to the game button) but it drew nothing, had no tooltip and no click arrived. Same symptom as the equipment button of the Division Designer | **Inferred**: a button added to a screen needs a cornered `quadTextureSprite` with an explicit `size` (the role dropdown buttons and cards work that way); plain-sprite buttons added by us never worked. The MEU button now uses `GFX_mini_tooltip` + `size { x 52 y 23 }` (to be confirmed in the game) |
| 2026-11-26 | Equipment picture: three constructions with a `buttonType` were visible but the mouse click did not arrive, though the game's handler is bound to the right button and works when run | clickable icon with its own listener (`bind_widget`) on top of the button |
| 2026-11-26 | Roles keyed by name appeared on unrelated templates | key by template handle (`object+0x8`); see `division-designer-panel.md` |
| 2026-11-26 | Dropdown opened while "disabled" | lock byte `dd+0x95b` |
| 2026-11-26 | Dropdown arrows jumped to the left | the dropdown lost its `size` when moved (editor `raw.size`) |
| 2026-11-26 | Strip drawn over an open dropdown list | order: strip at the window root before the lower dropdown |
| 2026-11-26 | Buttons invisible / wrong size, cards without size | button size `{ x y }`; generator fixed |
| 2026-11-26 | Role names in capitals, no colours, tooltips plain | line break in a `.yml` string stopped the parser |
| 2026-11-26 | Tooltip crash on template select | tooltip owner must be the interface `view+0x38`, not the view |
| 2026-11-26 | List background had an empty strip on the right | 64 px corner sprite with a scrollbar gutter; use `GFX_mini_tooltip` |
| 2026-11-26 | Click outside a list did not close it (hand-made popup) | real `dropDownBoxType` |
| 2026-11-26 | Stat name over its value | label `maxWidth` 112 so the engine cuts it with "..." |
| 2026-11-25 | Readout frozen | state wiped at load; re-learn from hooks |

## 10. Update protocol (mandatory)
When you learn something important about the interface (a rule of the `.gui` format, a native call, a layout/draw-order effect, an error message, a how-to that worked or failed):
1. Add it to the right section above, with the evidence level, and a line in section 9 (date, finding, fix).
2. Update the skill `.claude/skills/hoi4nf-interface/SKILL.md` if a rule, checklist or command changes (it points here; keep it short).
3. If it is feedback about how to work, add a memory (`gui_engine_rules.md` or `feedback_*`); mention the doc change in the commit message.
4. If it can be checked by a script, add the check to `tools/gui_check.py` and a test where it makes sense.
