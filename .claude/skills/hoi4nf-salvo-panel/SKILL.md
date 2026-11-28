---
name: hoi4nf-salvo-panel
description: Map of the missile salvo panel (raid_setup_view in country_raids_view.gui and mk_raidui.h) - element names, handler indices, sprites, dropdown filters, disabled arrows, unit pictures (hull, aircraft model, land), perf counters and the checks before a test. Use when changing this panel, its layout from the GUI editor, or its icons.
---
# Salvo panel (raid_setup_view)

Facts and evidence levels: `docs/missile-raids.md` (section "Salvo panel: unit pictures and paging arrows"), `docs/salvo-panel-review-2026-11-27.md` (errors, findings, performance). Interface rules: skill `hoi4nf-interface`. Deploy and restart: skill `hoi4nf-deploy-mod`.

## Files
- Layout: `md-expansion/interface/military_raids/country_raids_view.gui` (the owner edits it in the GUI editor; project `tools/gui-editor/projects/misseis_tela.json`). The game reads this folder directly.
- Sprites: `interface/military_raids/mk_raid_panel.gfx` (`GFX_mini_tooltip_active`), `interface/gui_editor/raid_panel_icons.gfx` (nfe icons, airbase, reverse sort), `interface/mk_plane_icons.gfx` (generated, 1885 aircraft pictures).
- Code: `plugins/missile-system/src/mk_raidui.h` (`render_impl`, `act`, `bind_all`, `after_refresh`).

## Element names the code looks up (inside `raid_setup_view`)
- Missile rows `mk_rt<i>_{card,ic,name,q,stock,hov,m,p,m10,p10,max,clr}` (i 0..3); launcher rows `mk_rs<j>` (+`_on`, `_hov`, `_txt`, `_cnt`, `_loc`, `_dist`, `_locic`, `_roadic`, `_misic`, `_ic` hull sprite, `_icl` land launcher tile, `_ica` airfield, `_icp` aircraft model picture) (j 0..2).
- Arrows `mk_rp_up/dn` (launchers), `mk_rp_mup/mdn` (missiles): always visible, disabled when no other page (`enable_btn` = `vfn 0x2a0/0x2a8` + `tint_widget`).
- Sort buttons `mk_rp_ssort`, `mk_rp_msort` and their reverse versions `mk_rp_ssort_alt`, `mk_rp_msort_alt` (must be `buttonType`; shown instead of the base one).
- Filters: `dropDownBoxType` `mk_rp_sflt_dd` (cards `mk_rp_sf_<i>`, texts `mk_rp_sf_t_<i>`, i 0..9) and `mk_rp_mflt_dd` (`mk_rp_mf_<i>`, 0..3). Option 0 = All, then the kinds present; picks are handlers `NT*NOPS+NS+14+i` and `+24+i`. Last children of the window.
- Tabs `mk_rp_tab_l/_on`, `mk_rp_tab_p/_on` (below the title/"Salvo" text), wing choice `mk_rp_wing_auto/_man`.
- `NEXTRA` (handler count after the rows) = 28; change it when you add a handler.

## Unit picture rule (per launcher row)
- Launchers tab: ship = `GFX_<hull id>_medium`, land launcher = `GFX_nfe_art_3_tile_001`.
- Planes tab, auto wing: ship base = carrier hull, land base = airfield tile.
- Planes tab, manual wing: several wings can be chosen (`g_wing_set` of `(wing id, model)` keys, capacities add up, the engine raid unit is the biggest chosen wing); wings of one base with the same model are one card (`g_wgroup`); every row = the picture of the aircraft model (`variant+0x440` path -> `GFX_mkpl_*`), fallback `GFX_archetype_<role>_equipment_medium`.

## Rules learned
1. A button sprite must not be `GFX_tiled_window_thin_border` (black). Use `GFX_mini_tooltip` / `_active`.
2. `size` is `{ x y }` for buttons and `{ width height }` for dropdowns/containers; run `python3 tools/gui_check.py <gui>` first.
3. After the owner re-exports the screen: diff names, positions, element types and parents against the loaded file (elements dropped outside `raid_setup_view` and buttons turned into icons broke the code once). Do not ship until the list is clean.
4. Sprites built from game data (hull ids, picture paths) need the sprite to exist: check the name against the game `.gfx` files (script in the review doc), log what was chosen (`P52 row ...`).
5. Performance: counters `P52 perf` in `modkit.log` every 10 s while the panel is up (refresh / build_model / render calls and average ms). Look at them before adding more per-render work.

## Checks before asking the owner to test
`./hoi4nf build` (hooks) or `install`; `gui_check.py` OK; ask before restart; after the start read `error.log` for `country_raids_view`, `mkpl`, `nfe_`.

## Defences and intelligence (2026-11-28)
- The duel has a radar boost (`Def.boost`, `strike::apply_radar`) and the success chance of the launcher raids no longer has the game's anti_air / radar / interception factors (`md-expansion/tools/raid_balance.json` `drop_success_factors`).
- What the tooltips show about the defences is gated by the intelligence on the target (`intel_known`, `shown`, `def_line`, `contribution`): display only, never feed these values into a calculation. Parameters: `balance.json strike.intel_display`. Any new text that mentions SAMs, interceptors, radar, expected interceptions or the payload must go through `shown()` / `intel_known()`.

