# Division Designer: MEU panel (Phase 3)

How the Grupo MEU panel works in the Division Designer, which engine facts it uses and which mistakes cost runs. General interface rules and the update protocol: `gui-interface-guide.md`. Plugin `amphibious-ops` (`src/meu_designer.h`, `src/meu_designer_ui.inc`, probes in `dev/`), screen `md-expansion/interface/divisiondesignerview.gui` (GUI editor project `tools/gui-editor/projects/divisiondesignerview.json`). Evidence: **Confirmed** = decompiled or seen in a run, **Inferred** = deduced.

## What the panel shows (non-HQ view only)
- Amphibious capability icon (`meu_0` not capable / `meu_1` capable; two stacked icons, the plugin shows one) with a dynamic tooltip (blocking battalions).
- Width counter `mk_amph_cw_text` ("60 / 36", green within the landing craft cap) with a tooltip.
- Primary and secondary role: two real dropdowns (`mk_amph_role_dd`, `mk_amph_sec_role_dd`), the expand button is the role button, markers "I"/"II" and the role icon (7 stacked icons, one shown) sit on top. Empty role shows "...".
- Composition strip (7 icon + value pairs, root of the window): share % for infantry, armor, raid, then unit counts for command, fires, aviation, logistics.
- Equipment picture (`mk_amph_equip_icon`) on top of the original `division_equipment_btn`.
- Roles that the template does not meet are greyed; nothing to choose = dropdown locked.

## Template id and roles (Confirmed 2026-11-26)
- Roles are stored by **template id**, global (not only the player's), in `Documents/.../amph_meu_roles_<game id>.txt` (`id<TAB>handle hex<TAB>primary<TAB>secondary`). Older `nm` lines (owner:name) are ignored: names are shared ("New Division") and the old name key gave roles to templates nobody had set.
- The id is the engine handle `{uint type, uint id}` (8 bytes). **A registered template object keeps it at `object+0x8`** (found by `template_object_id`: the offset whose 8 bytes resolve back to the object through `0x10280ef30`; run log line `template id field found at object+0x8`). Example: Infantry Brigade `0x42f00000034`. It is saved in the game file and survives a rename.
- The designer edits a **working copy** (`*(view+0x2410)+8` = data, object = data-0x18) that has no handle (bytes zero). `des_registered_id` finds the registered template of the player (`country+0x180` array / `+0x18c` count, data at `tpl+0x18`) with the same owner (`data+0x1c4`) and name (`data+0x8`), then the previous id, then a content match. A new, unsaved template has id 0: the role dropdowns are locked ("Save the template first").
- Other code (AI, other plugins): exports `mk_amph_set_template_roles(id, primary, secondary)` / `mk_amph_get_template_roles(id, &p, &s)`; `collect_country_templates(cfg, countryObject, out)` lists the templates of any country with their ids. AI logic that picks roles is not written.
- The hooks on `CUpdateDivisionTemplateCommand::Execute` (`0x1005dfba0`) and the create command were removed (they copied the roles shown in the designer onto other templates). The handle of that command is at `cmd+0x258`; execute copies the working data into the registered template (`FUN_1005e5fd0(template+0x18, cmd+0x28, ...)`).

## Hooks and widgets
Hooks: `amph_des_setup 0x101cbe740`, `amph_des_refresh 0x101cb3cc0`, `amph_des_tooltip 0x101caf7d0`, `amph_des_select 0x101cbe370`. State lives in `g_des[view]` and is re-learned by `des_ensure(view)` from every hook (the load poll used to wipe it). `RefreshActiveViewCache` (inside refresh) finds `division_equipment_btn`, `equipment_warning`, `can_paradrop_icon`... by name in the active view container `view+0x27c8` and binds the equipment click with a `CButtonWrapper` stored at `view+0x1b30`; the click handler is the closure `$_14` at `0x101cc9080` (toggles the equipment view object `view+0x3a58`; its `this` is `{vptr, view}`).

### Dynamic tooltips (Confirmed)
The designer's tooltip interface is **`view+0x38`** (setup registers it with `root->vfn 0x248(view+0x38)`; the thunk `0x101cb3cb0` calls the tooltip function `0x101caf7d0` with `this-0x38`). Register each widget (button, icon or text box) with `vfn 0x240(widget, view+0x38)`; the first attempt used the view pointer and crashed the template select. The hook receives the hovered widget: match it by name (`vfn 0xa8` of the widget returns the name) or by pointer (the dropdown expand buttons are all named `expand_button`). The widget must have no `pdx_tooltip`. Text goes to `tooltip_obj` (title) and `tooltip_obj+0x18` (body).

### Role dropdowns (Confirmed in a run, see also `gui-dropdown.md` section 7)
`dropDownBoxType` with only `expandButton` and `expandedWindow` (static cards inside). The engine opens/closes it, closes it on a click elsewhere and closes the other one. `dd+0x940` = expand button, `dd+0x948` = expanded window, `dd+0x958` = open flag, **`dd+0x95b` = locked (Toggle does nothing)**. Disabling the expand button alone did not stop it from opening: the plugin sets the lock byte. After a pick the plugin closes the list with `Toggle (0x10291b9a0)` when the open flag is set. A card that cannot be taken is disabled (`vfn 0x2a8`) and greyed.

### Buttons and icons
- Enable `vfn 0x2a0` / disable `vfn 0x2a8` (state field `+0x9c`, 3 = disabled); the sprites used have one frame, so the grey look is also put on the child icons with `set_widget_color` (`vfn 0xf8`, works on buttons and icons; alpha 0.02 is NOT clickable-safe, do not use it) and on texts with `§g` (`MK_AMPH_GRAY`).
- An icon (`CIcon` derives from `CButton`) can take a click listener like a button: `nf::shared::bind_widget(cont, owner, 0xa8, name, handler)`. The equipment picture uses it. Hover has no highlight on an icon (not solved; a state shader sprite was not tried).
- The idea sprite (`GFX_idea_SWE_hodgepodge_of_equipment`, one frame, 60x68) is not drawn by a `buttonType` (`spriteType` or `quadTextureSprite`); as an `iconType` it is. Clicks on the old button never arrived by mouse (the handler itself works: running `0x101cc9080` opens the view); the cause was not found, the icon with its own listener works.

## .gui rules learned (Confirmed from `error.log` and runs)
- `buttonType`/`editBoxType`/`expandButton` size is `{ x y }`; `{ width height }` is "Malformed token: height" and the size is ignored. The editor generator now does this (`tools/gui-editor/tests/sizes.test.ts`).
- A `quadTextureSprite` with a plain one-frame texture ignores `size` (drawn at its own size); cornered tile sprites (`GFX_mini_tooltip`, border 12) respect it. `GFX_tiled_window_1b_thin_border` has 64 px corners and a built-in scrollbar gutter: do not use it for a list without a scrollbar.
- Draw order = order in the file (later on top), per container. A dropdown list is above its later siblings only: to put list A above B above a strip, the strip goes to the window root before B (`division_names`), A is in `non_hq_view`.
- `alwaystransparent` is not a bit of the first widget bytes (`+0x60..+0xa8` are the same for transparent and normal icons).
- Localisation: a real line break inside a string stops the parser ("Expected colon" in `error.log`) and every later key is missing (role names in capitals, no colours). Colour keys `MK_AMPH_G/Y/R/E/GRAY` must exist in every language file.
- Stat rows (`designer_stat_entry`): name label 112 px, one line, fixedsize: the engine cuts a longer name with "...".
- Read `Documents/.../logs/error.log` after every start; it lists every parse problem of the mod.

## Probes (kept in `plugins/amphibious-ops/dev/`)
`inject/amph_probe_des.cc` (widgets, flags), `amph_flags.cc` (flag bytes), `amph_zorder.cc` (children order, did not find the array), `amph_eqclick.cc` (runs the equipment click handler), `amph_probe_tplid.cc` (template id offset), flow commands `desdump`, `destips`, `desrefresh`, `desrole`. **`amph_probe_tplreg.cc` crashed the game** (walking the engine registry with `memcpy`): do not run it; use `mag::rd` (safe read) for every pointer you did not validate.
