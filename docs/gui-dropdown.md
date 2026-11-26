# Dropdown (`dropDownBoxType`) in the game and how a plugin can use it

Research 2026-11-26 for the macOS x86_64 build (UUID `c9efc934...`), from the Division Designer template dropdown (`divisions` in `divisiondesignerview.gui`). Ghidra output: `re-lab/out/dd_*.txt`. Evidence levels: **Confirmed** = read in the decompiled/disassembled code, **Inferred** = deduced, not run.

General interface guide and findings log: `gui-interface-guide.md` (section 7 summarises what is confirmed in a run).

## 1. Structure in the .gui (Confirmed, from the vanilla/MD files)
```
dropDownBoxType = {
    name = "divisions"            position, size (closed header size)
    expandedOnTop = yes|no         switch_frame_on_expand = yes|no     # also seen in vanilla files
    containerWindowType = { name = "division_name_bg" ... }            # header background
    editBoxType | instantTextboxType = { name = "name" ... }           # header text (selected item)
    expandButton = { name = "expand_button" quadTextureSprite = "GFX_expand_button" Orientation = "UPPER_RIGHT" ... }
    expandedWindow = { name = "expanded_window" position (hidden) show_position (shown) show_animation_type hide_animation_type
                       animation_time size verticalScrollbar scroll_wheel_factor smooth_scrolling margin background
        gridBoxType = { name = "divisions_grid" slotsize max_slots_horizontal format }  }   # the list of items
}
```
The engine keyword table (`FUN_1026172c0`, token ids 0x26c..0x286) also has `show_animation_time`, `hide_animation_time`, `contractOnLeave`, `hideHeaderOnExpand`, `clickonly` (Confirmed: keywords exist; where each one is written is **Inferred**; no vanilla file uses `contractOnLeave` / `hideHeaderOnExpand`).
`expandButton` and `expandedWindow` are mandatory: the engine logs `Could not find "expandedWindow" element in dropdownbox "<name>"` (`FUN_10291c420`) and the same for `"expandButton"` (`FUN_10291c2d0`).

## 2. Engine object `CDropDownBox` (vtable `0x1036bcd18`, 82 slots) (Confirmed unless marked)
| Offset | Meaning |
|---|---|
| `+0x920` | owner/parent object |
| `+0x928` | the .gui definition (its name string at def+0x50 is used in the error messages) |
| `+0x940` | scroll/frame helper object (has a vfn `0xb0` called with the new state when `+0x95c` is set) |
| `+0x948` | the **expanded window** (container). Getter `FUN_10291c420(dd)` |
| `+0x950` | the **header** container. The designer reads the header text box as `(dd+0x950)->vfn 0xa0("name")` |
| `+0x958` | expanded flag (byte) |
| `+0x95a` | hideHeaderOnExpand (**Inferred**: header `vfn 0x48/0x50` are show/hide) |
| `+0x95b` | locked (Toggle does nothing when set) (**Inferred** from the early return) |
| `+0x95c` | switch-frame-on-expand (**Inferred**) |
| global `DAT_1037ee870` | the dropdown that is open now; only one is open at a time (opening one closes the other) |

- **`FUN_10291b9a0(dd)` = Toggle** (open or close): shows/hides the expanded window (`vfn 0x48` show, `0x50` hide), hides/shows the header when `+0x95a`, closes the dropdown that was open, updates the global, flips `+0x958`. The Division Designer closes its list after a selection with `if (dd->expanded(+0x958)) Toggle(dd)` (code at `0x101cbe38b`).
- Click on `expand_button` runs a bound member `CDropDownBox::*()` (std::function thunks `0x10291db30...`). Nothing needs to be bound from a plugin: the engine does it.

## 3. How the Division Designer fills it (Confirmed, `FUN_101cb55b0`)
1. The view finds the dropdown by name once: `root->vfn 0xc0("divisions", 9, 1)` stored at `view+0x2780`. (Window finders seen: `0x88` button, `0x98` text box, `0xa8` icon, `0xc0` **dropdown**, `0x1f0` gridbox, `0x1f8` container window; arguments `(this, name, len, 1)`.)
2. `exp = FUN_10291c420(dd)`; `grid = exp->vfn 0x1f0("divisions_grid", 14)`.
3. **Clear the grid**: for `i < *(int*)(grid+0x19c)`: `FUN_1029e4a60(grid, *(grid+0x190)[i])` (remove/destroy one item); then `*(int*)(grid+0x184) = 0; *(int*)(grid+0x19c) = 0; *(long*)(grid+0x150) = 0`.
4. **Add an item**: `FUN_102403660(grid, item, 0)` (`GridBox::AddItem`; it computes the next slot from `+0x178` positions, `+0x170` direction, `+0x160/+0x164` max slots).
5. **Item** = `CDesignerDivisionItem` (`operator_new(0x460)`, ctor `FUN_101c8ebf0(item, parentWindow, view, template)` -> `FUN_101c8e9d0`): builds a window from the **named .gui type `designer_division_entry`** (`FUN_1029e39f0(item, parent, "designer_division_entry")`), sets the vtable, creates a click signal (`FUN_101c9a430`, same mechanism as `nf::shared::bind_button`) and adds it to the child `Button` (`child->vfn 0x88("Button")`, listener list at `button+0x70`). Item fields: `+0x450` view, `+0x458` payload (the template pointer). Items are pooled in an array at `view+0x2468` (count `+0x2474`, capacity `+0x2470`) and reused (`FUN_101c8ecd0(item, isSelected)` sets the highlight/label colour).
6. After adding: `FUN_1029e4810(grid)` (re-layout) and `FUN_1028f1a00(expandedWindow, 1)` (refresh the window/scrollbar).
7. **Item click** -> handler `FUN_101c8ebd0(item)` -> `FUN_101cbe340(view, item)` -> `FUN_101cbe370(view, item->payload)`: selects the template, rewrites the header text (`FUN_101cbd870`: `(dd+0x950)->vfn 0xa0("name")` then set text), refreshes, and closes the list.

## 4. Recipe for a plugin dropdown (Inferred: assembled from the above, not run yet)
1. In the submod `.gui`: a `dropDownBoxType` (preset **Dropdown (selection list)** or **designer style** in the GUI editor), plus one item type: a `containerWindowType` with a `buttonType` child named `Button` (copy `designer_division_entry`).
2. In C++, from a hook on the owning view (not from the first frame; see `docs/gui-binding` notes in the skill `hoi4nf-gui-binding`): `dd = root->vfn(0xc0)(root, "name", len, 1)`; `exp = FUN_10291c420(dd)`; `grid = exp->vfn(0x1f0)(...)`.
3. Clear and add as in section 3 (steps 3 and 4). Creating an item needs the engine item constructor of the target item type; the generic part is `FUN_1029e39f0(item, parent, "<gui type name>")` (**Inferred**: it is the base constructor of a GUI-built item; confirm the object size and the vtable slots before reusing it for a class of our own; `0x460` is the size of `CDesignerDivisionItem` only).
4. Do not bind the click through the tooltip-owner path (see `docs/troubleshooting.md`, Designer tooltip crash). Use `nf::shared::bind_button` on the item `Button` with a handler that reads the payload (store it in a side map keyed by the item pointer: `+0x458` is a field of the designer item class, not of every item).
5. Close after selecting with `if (*(char*)(dd+0x958)) Toggle(dd)`; set the header text by finding `name` under `dd+0x950` (text box `vfn 0x98`, set with the usual `set_text` `0x1029624a0`; for an `editBoxType` the designer uses `FUN_1029f05c0`).
6. Test hooks: first confirm the layout with an injector snippet (read `dd+0x948`, `+0x950`, `+0x958` and the grid counts), then add.

## 5. Other dropdowns in the game (for examples)
`CAirWingOptionDropdown` / `CAirWingDropdownItem` (`NAirSelectionUI`, air wing options; items are C++ classes, ctor `FUN_101bf0390`), `UpdateTankRolesDropdownBox` (tank designer roles), `CTweakableDropDown` (debug), `NRaids::NUi` raid lists, faction commander window (`type_dropdown`). `dropDownBoxType` appears in 18 vanilla `.gui` files.

## 6. GUI editor
Pack `components/builtin/dropdown`: two presets (selection list, designer style) and the behaviour properties `expandedOnTop`, `switch_frame_on_expand`, `contractOnLeave`, `hideHeaderOnExpand` (the last two inferred). The preview draws the closed header (generic background, text, arrow); the opened list is not drawn.

## 7. Role lists of the Division Designer panel: real dropdowns with static cards (2026-11-26)
`mk_amph_role_dd` and `mk_amph_sec_role_dd` (`divisiondesignerview.gui`) are `dropDownBoxType` with only `expandButton` and `expandedWindow` (the two mandatory elements; no header, no grid). The expand button is the role button (64x40), the expanded window holds one static card per role (`buttonType` + role icon + name + requirement text). The engine then does everything else: opens/closes on the button, closes the other dropdown when one opens, and closes on a click elsewhere (readers of the global `DAT_1037ee870` at `0x1024bf2e0`, `0x1024f0a80`, `0x102957d60`, Inferred to be the global input path; to be confirmed in the game). The plugin reads `dd+0x940` (expand button, `FUN_10291c2d0`) and `dd+0x948` (expanded window), binds the card buttons, and after a pick closes the list with `if (*(char*)(dd+0x958)) Toggle(dd)` (`0x10291b9a0`). The expand button keeps the engine name `expand_button`, so the tooltip hook tells the two buttons apart by pointer. Draw order matters: a dropdown list is drawn above its later siblings only; the composition strip therefore sits at the window root before `division_names`, so `divisions` (inside `non_hq_view`, later) > `division_names` > strip.
