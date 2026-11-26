---
name: hoi4nf-gui-binding
description: Add or change interface elements driven by native code in Hearts of Iron IV (buttons, icons, text, visibility, tooltips, shortcuts, per-row state). Use when a plugin needs a new button, a text field, a filter bar or a Back-style control in an existing screen.
---

# GUI binding
> The interface hub is `hoi4nf-interface` (guide `docs/gui-interface-guide.md`): new interface findings go there.


Facts and offsets: `docs/engine-facts.md` section "GUI patterns". Worked examples: `plugins/missile-system/src/phase16_ui.cc` (fleet buttons, base header text, Back button) and `phase17_picker.cc` (toolbar with filters and quantity).

## Recipe
1. **Declare the element in the submod's gui file** (not in native code). Give it a name starting with a prefix (`mk_...`) and a sprite that exists (`quadTextureSprite`/`spriteType`). Use `pdx_tooltip = "KEY"` for tooltips (localisation key in the English yml); no native tooltip code is needed.
2. **Hook the function that builds or sets up the container** (find it with `hoi4nf-find-function`; the builder looks up other children by name with the container vfn `+0x88`/`+0xa8`/`+0x98`). If the container or tick is already hooked by another plugin (e.g. `ui_tf_ctor`, `ui_tf_refresh`, `ui_row_*`, `idle_tick`), register on `plugins/shared/` via `nf_shared.h` (skill `hoi4nf-shared-hooks`) instead of modifying that plugin.
3. **Bind the click**: use `nf::shared::bind_button(...)` from `nf_shared.h` (or look up the button by name vfn `+0x88`, create a signal with `FUN_101e1b900` into `button+0x70`). Do not register the owner as tooltip handler (`vfn +0x240`) unless the owner class is one.
4. **Show/hide** buttons with the pair vfn `+0x80`/`+0x78` AND the flag `0x10` in the byte at `+0x65` (hide: call then set; show: clear then call). Use buttons, not icons, for state indicators (icons did not hide reliably): a green button placed behind the real one works as an "active" highlight.
5. **Text**: `FUN_1029624a0(textbox, std::string*)`.
6. **State that lives in a reused popup**: it is built once; reset the state in the hook of the list builder, and reapply visuals from a periodic refresh (the picker used a watcher thread every 150 ms, validated by popup pointer and vtable).
7. **Alignment**: copy sizes and positions from the game's own elements. The Back button uses `GFX_NV_btn_select` (67x31 per frame) at the same y as the close button (`y=8` in the base header). Measure with a screenshot (`hoi4nf-probe-session`), then adjust a few pixels at a time.
8. **Shortcuts**: `shortcut = "BACKSPACE"` on a button; hidden buttons do not react.

## Pitfalls
- Overlapping elements: later elements draw on top; check the screen with the plugin forced and with another screen layout (hangar header vs missile header).
- A gui file replaces the whole window by name; copy the base window and keep the submod in sync with the base mod.
- Per-row buttons: record which row belongs to which object (row refresh hook) before using the click handler.

## More facts (Division Designer work, 2026-11-26; details in `docs/division-designer-panel.md`)
- **Dynamic tooltip on a widget of a view**: find the view's tooltip interface (the pointer its setup passes to `root->vfn 0x248`, here `view+0x38`), then `vfn 0x240(widget, interface)` on each widget; the owner passed must be that interface, not the view (chips use `item+0x18`). No `pdx_tooltip` on those widgets.
- **Click on an icon**: `nf::shared::bind_widget(cont, owner, 0xa8, name, handler)` (CIcon derives from CButton). **Enable/disable** a button: `vfn 0x2a0` / `0x2a8`; a dropdown has a lock byte `dd+0x95b`.
- **Buttons**: `size = { x y }` in the `.gui`; a `{ width height }` block is ignored with "Malformed token" in `error.log`. Single-frame plain sprites ignore `size` in `quadTextureSprite`; cornered tile sprites respect it.
- **Greyed look**: tint the child icons (`set_widget_color`) and use `§g` for text; do not use alpha near 0 on a clickable widget.
