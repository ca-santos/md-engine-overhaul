# Phase 4: MeuGroup entity (plan and findings, started 2026-11-26)

Owner decisions (2026-11-26): scope = core plus a **minimal panel** (a simple button to form the group from the selected divisions, so it can be tested in the game); the group **reuses the native army** (`COrdersGroup`) for orders, movement and combat. The data model already exists and is tested offline: `src/meu_group.h` (`MeuGroup`, `GroupMember`, recipes, `create_group`, `assign_member`, `detach_member`, `disband_group`, `serialize_groups`).

## Findings (Confirmed 2026-11-26 unless marked)
- **Division -> template**: a division unit keeps its template handle at `*(unit+0x3b0)+0x8` (also `*(unit+0x338)+0x50`, `+0xf0`, `+0x190`); the 8 bytes resolve (`0x10280ef30`) to the registered template object (data vptr `0x1034fb688` at `+0x18`). All 146 player divisions of the test save resolve, and both paths agree. `amph::designer::unit_template_id(unit)` reads it. With the template id the roles of a division come from the store of `division-designer-panel.md`. Probe: `dev/inject/amph_unittpl.cc` (read-only, `mag::rd`), flow command `unitroles` (selected divisions: template, id, roles).
- **Army primitives** (from `amphibious-army-link-research.md` section 1.3, Confirmed by reading): create `FUN_100af7110(theatre, 0, &name, 0, 0)`, add a unit `FUN_100958e30(group, unit, 1, 1)`, delete-if-empty `FUN_100af2e70(group)`, rename by writing `group+0x160`, unit's theatre `unit+0x298`, group of a unit `unit+0xc0`. Guard: `FUN_101928060(unit, 0, 1)` must be non-zero (not the group leader, not in an executing naval order). The engine itself calls these from the volunteer transfer (`FUN_100ffbd40`).

## Rules decided by the owner (2026-11-26): roles, unlocking, recipes
- **Roles are mandatory**: a division without a primary or secondary role cannot join a MEU group (reason shown: set one in the Division Designer).
- **Roles are unlocked by tech**: `role_unlock` in `data/meu_config.json` gives the minimum landing craft (amphibious) tech level per role (starting point, to balance: COMMAND 1, INFANTRY 1, FIRES 2, LOGISTICS 2, ARMOR 3, AVIATION 4, RAID 4). A country that already has its own doctrine (a recipe under its tag: USA, ENG, BRA, SOV, CHI) has the roles of that recipe unlocked from the start (`role_unlocked`). In the Division Designer a locked role card is disabled and greyed with "Locked: landing craft tech level N"; a locked role is also ignored when a division joins a group.
- **A recipe is a preset, not a filter**: it shows the fit (required roles filled or missing) and will carry the doctrine bonus (Phase 6); a role outside the recipe still joins as an extra slot. The group recipe id `CUSTOM` has no recipe (nothing required). Default when forming: the country's own recipe if it has one (tag from `designer::country_tag_string`, `FUN_101278270(&id)`, 133 = "USA"), otherwise `CUSTOM`; `mk_meu_form <recipe|CUSTOM>` overrides.
- No limit on the number of divisions at formation: ships limit what can embark (Phase 5/7).
- Not yet run in the game: locked roles in the designer (the owner's country, USA, has all roles unlocked), forming with the doctrine default.

## Design
1. **Entity**: a `MeuGroup` owns one native `COrdersGroup` (`army_group_key`, a handle `{type 0x35, id}`; name "MEU <n>" or the recipe name). Members are division unit keys; role of a member = its template's roles (primary, then secondary).
2. **Formation** (`mk_meu_form <recipe>` console command and the panel button): take the selected divisions of the player, drop those that fail `FUN_101928060`, fit them to the recipe (`evaluate_group_recipe`: required roles filled by eligible members), create the group, add the members, register it, save. A division already in a MEU group is refused (one group per division).
3. **Detach / disband** (`mk_meu_detach`, `mk_meu_disband`): remove members with `detach_member` (cohesion drop is Phase 6) and ungroup with the engine call; deleting the native group is left to the engine's empty-group rule.
4. **Persistence**: sidecar `Documents/.../amph_meu_groups_<game id>.txt` (`serialize_groups` / `deserialize_groups`), like the roles and the bound-unit sidecars; groups whose native group or units no longer exist are dropped at load.
5. **Map icon**: a single icon only at sea (`should_hide_individual_map_icon`), through the existing task-force army link; land behaviour stays native.
6. **Minimal panel**: a button that forms the group from the selection. Location to be chosen after reading the army header UI (`CArmyBadgeView`, `interface/leadergroups.gui`); use the interface skill and `docs/gui-interface-guide.md`; the editor project and a `.gui` change come with it.

## Run results (2026-11-26, lab `dev/labs/amph_lab_meu_group.sh`, own game session with the test save; Confirmed)
- Steps 1 to 3 work in the game. Six divisions of the test save (Special Operations Battalion, Marine Regiment, Reinforced Marine Regiment, Marine Expeditionary Unit) with roles given in memory: `mk_meu_form` created the group, created the native army "Amphibious Task Group #1" (key `100000035`) and moved all six divisions into it; `mk_meu_list` shows each as "in the MEU army" and the recipe fit (required INFANTRY and LOGISTICS filled, READY).
- A second form with the same divisions refuses all six ("already belongs to another MEU group").
- `mk_meu_detach` on one division: it went to its own army ("Detached ...", key `200000035`) and the group dropped from 6 to 5 divisions and from cohesion 100 to 86.
- `mk_meu_disband`: the registry entry is gone and the five divisions stay in the army.
- Persistence: the sidecar file holds the group and the members (`GRP` / `MEM` lines); reloading it (what a game load does) restores 1 group, 6 divisions, all still in the army.
- Not tested: pruning of a group whose division was destroyed, a save game made while a group exists (the native army key comes back at load only if the engine kept the army), the recipes other than DEFAULT.
- The lab picks divisions through the flow command `meupick` (a file) because clicks in the lab's game window changed the game selection in the first run.

## Next steps (in order)
1. ~~Runtime core, registry, persistence~~ done.
2. ~~Console commands and flow/lab commands~~ done.
3. ~~Army creation and assignment~~ done.
4. ~~Panel button~~ done (army header, 2026-11-26).
5. Map icon at sea.
6. Test with a real save made after forming a group (key of the native army after load), and the recipes of other countries.

## Army UI research for the panel button (2026-11-26, static, Confirmed from files and decompilation)
- The army list is `interface/unitview.gui` (MD overrides it: `workshop/.../2777392649/interface/unitview.gui`). One army header = `army_badge_view` (437x97): shield `army_item_bg` (15,0), name/count, `unassign_army_button` (278,3), `close_button` (401,3), leader block at the left, and a bottom button row at y=77: `select_all_button` (260), `army_motorization_priority_button` (305), `army_railway_gun_attachment_button` (346), `toggle_armies_divisions_button` (387). Free space in that row: x about 190 to 255 (the org/strength bar `army_org_str_indicator` sits at (62,70)). The unassigned-divisions note is `bottom_window` of the same file (`UNASSIGNED_UNIT_DESCRIPTION`).
- The badge class is `CArmyBadgeView` (primary vtable `0x10363e3f8`, vfn0 = its tooltip function `0x101fb0e70` with `(view, hoveredWidget, tooltip)`, destructor `0x101fb0c10`). Its setup/constructor is `0x101fad4e0` (`param_1` = the view): it finds every widget by name in the badge container `view+0x20` (button finder `vfn 0x88`, icon `0xa8`, text `0x98`, container `0x1f8`), caches some in the view (`+0x88` = a button, `+0x98/+0xa8` icons), and registers the **view itself** as tooltip owner (`btn->vfn 0x240(btn, view)`; here the owner is the primary object, unlike the Division Designer). It does not get the army: the army (`COrdersGroup`) is set later, which function writes it is not found yet.
- Consequence for the button: add the button to a copy of `unitview.gui` in md-expansion (edit through the editor project, skill `hoi4nf-interface`), hook the setup `0x101fad4e0` to bind it, and find the army pointer of the badge at run time (read-only scan of the badge view for a pointer whose vtable is the army group one `0x1035174a0`, with `mag::rd`, on a live badge).

## Army header button: built, waiting for a test with the army list open (2026-11-26)
- Decision (owner): a per-army button in the army header, forming the MEU from all divisions of that army; the same button dissolves it. `unitview.gui` copy in md-expansion (editor project `tools/gui-editor/projects/unitview.json`, imported from the MD file) with `mk_meu_btn` (52x23, same sprite and shader as `select_all_button`, at 206,77) and its label `mk_meu_btn_t`.
- Plugin: `src/meu_armyui.inc`, hooks `amph_badge_setup 0x101fad4e0` and `amph_badge_tooltip 0x101fb0e70`. The setup binds the click (`bind_button`, no tooltip owner) and registers the badge view as tooltip owner (`vfn 0x240(btn, view)`, as the game does for its own buttons). The army of a badge is found by scanning the view for a plain `COrdersGroup` pointer (offset logged: `army badge ... army pointer found at view+0x..`). Click = form from `group+0x50` members reusing that army (renamed to the MEU name), or disband when the army is already a MEU. Label "MEU", green when the army is a MEU; the button is shown only for plain armies of the player.
- The lab (`dev/labs/amph_lab_meu_badge.sh`) loaded fine, installed the hooks and showed **0 badges: the badge setup runs only when the army list window is built**, so it needs the army list opened by hand. Lab commands `badgelist` and `badgeclick` work once a badge exists.

- First in-game look (owner screenshot): the label "MEU" appeared in the header but no button plate and no tooltip. Findings: the army is kept by the badge as a handle `{0x35, id}` at `view+0x1f8` (the first version scanned for a pointer and hid the button); the button object was identical to the game's `select_all_button` in flags/state/position but drew nothing: changed to a cornered quad with an explicit size (see `gui-interface-guide.md`); the tooltip is matched by widget name as well as pointer.

- **Confirmed in the owner\'s game (2026-11-26, save "Teste AMPH 2")**: with the cornered quad button, hovering the button reached the badge tooltip hook (`'mk_meu_btn' (our button)`), one click formed group 1 from the two divisions of "Army 1" (roles INFANTRY/FIRES each; DEFAULT recipe: INFANTRY filled, LOGISTICS missing, so not READY), **reusing Army 1** (army key `100000035`), and a second click disbanded it ("2 division(s) stay in their army"). The badge army handle at `view+0x1f8` worked.

- **Final look (owner confirmed "deu boa", 2026-11-26)**: in the army header the MEU button is the square motorization-style button (x=264) with the LHA picture on top, select all moved to x=219 (game pitch). Rule learned about adding buttons: `docs/gui-interface-guide.md` (section 6 and findings log).

## Not decided / open
- Which army header or panel carries the button (research of the army UI pending).
- Whether the native group of a MEU is protected from the player's own regrouping (the command guard `amph_submit` already drops commands for bound units; MEU members are not bound yet).
- A MEU member that gets embarked is pulled into the task force army by `amph_army_sync` (Phase 7 decides which army wins).
