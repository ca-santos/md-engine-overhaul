# Salvo panel and sheet cutter: review of 2026-11-27 (errors, hits, findings, performance)

> Later the same day the mod folder was moved into this project (`md-expansion/`, see `docs/submod.md`); the path `/Users/caue/Workspace/md-expansion` below is the old location and is now a symlink to it.

Scope: the rebuilt missile raid panel (`raid_setup_view` in `country_raids_view.gui`, code `plugins/missile-system/src/mk_raidui.h`) and the sprite sheet cutter of the GUI editor (`tools/gui-editor/server/cutter.ts`). The panel was tested by the owner in the game; the cutter was tested with unit tests and one end-to-end run through the API (not in the browser UI by the assistant).

Evidence levels: **Confirmed** = seen in the game or in a test run, **Inferred** = deduced, **Not measured** = said as such.

## 1. Errors made and how they were found

| # | Error | Cause | Fix | Evidence |
|---|---|---|---|---|
| 1 | Server did not start (`Identifier 'pm' has already been declared`) | variable name reused in `server.ts` | renamed to `pkm` | Confirmed (6 tests failed, then passed) |
| 2 | Free grid cut several icons into one tile | one global cols x rows grid for the whole sheet | `detectFreeGrid`: rows by horizontal gaps, columns per row | Confirmed (unit test); the owner's real sheet was not run |
| 3 | `error.log`: `Unexpected token: 24` at both `dropDownBoxType` | `size = { x y }` on a dropdown; it takes `{ width height }` | fixed in the .gui | Confirmed |
| 4 | Game showed the OLD panel after "the fix" | the game loads `/Users/caue/Workspace/md-expansion`, I had edited only `submod-missile-vls/` | copy the files to the mod, restart | Confirmed |
| 5 | Black rectangles on the tab and on "Wing: auto" | `GFX_tiled_window_thin_border` used as a button sprite | `GFX_mini_tooltip_active` | Confirmed |
| 6 | Sort/filter icons looked half size | the DDS is already 24x24, I kept `scale = 0.375` from the editor mock | removed `scale` | Confirmed |
| 7 | Old arrow icon appeared after a click on a sort button | the "alt" button still used the old font-awesome glyph | new sprite `GFX_nfe_sort_icon_rev_24x24` (the sort icon flipped by `magick -flip`) | Confirmed |
| 8 | Ship sprite never appeared | hull id read through `ship+0x40` map (wrong path) | design = `*(*(ship+0x60))` as in `amphibious-ops/src/meu_ships_rt.inc` | Confirmed (owner screenshot: carrier icon right) |
| 9 | Plane rows showed a submarine-like picture | sprite name built from the airframe key (`GFX_cv_medium_plane_..._medium` does not exist) | picture by model, see 3.3 | Confirmed |
| 10 | I guessed "per archetype" for the aircraft picture twice | the owner asked "per model" and the guess was not what he wanted | read the real field with a probe | lesson below |
| 11 | `./hoi4nf install` while the game ran deleted `build/game/modkit/modkit.log`; two injector runs wrote to a log nobody could read | install rebuilds the modkit folder | restart the game before reading the log | Confirmed |
| 12 | Counter showed `[6000]` after the owner removed the brackets in his design | the brackets were written by the code, not by the .gui | removed from `mk_raidui.h` | Confirmed |
| 13 | `gui_check.py` gave 52 failures on the old file | `size = { width height }` on `buttonType` blocks (button size is `{ x y }`) | fixed all button blocks | Confirmed (checker OK after) |
| 14 | Planes tab rows on land bases still showed the airfield in manual mode | the land branch ran before the wing check | manual wing rows always use the model picture | Confirmed (owner: "perfeito") |

Process lesson (error 10): when the owner states what the picture must be ("the sprite of the aircraft"), read what the game itself stores before choosing a rule. One probe (`dev/inject/planeicon.cc`) answered it in one run; the two guesses cost four restarts.

## 2. What worked

- **Diff first, then approve:** comparing the owner's pasted .gui with the loaded file by name, position and sprite found 7 breaking problems (elements outside the window, buttons turned into icons, stale positions) before any game run.
- **Static dropdown cards** (recipe `docs/gui-dropdown.md` section 7) worked on the first run for both filters.
- **A read-only injector probe** (`planeicon.cc`) found the icon field in one run, after the raid window was opened by the owner.
- **Generated sprites without copying textures:** `tools/gen_plane_icon_sprites.py` defines 1885 sprites that point to the existing `.dds`; `error.log` stayed clean.
- **`gui_check.py` before each run** caught the `{ x y }` / `{ width height }` rules.

## 3. Findings

### 3.1 Where the game loads the mod from
The loaded mod is `/Users/caue/Workspace/md-expansion` (`~/Documents/Paradox Interactive/Hearts of Iron IV/mod/md_expansion.mod`). `submod-missile-vls/` in this repo is a working copy: files must be copied to the mod, and `.gui`, `.gfx` and `.dds` are read only at game start. A texture the owner changed (`tiled_mini_dialog_active.dds`) was older in the mod than in `~/Downloads`; always compare timestamps and ask which file is the latest.

### 3.2 GUI rules
- `dropDownBoxType`: `size = { width height }`; its `expandButton` is a button, `size = { x y }`. Put dropdowns last in the window (draw order).
- A one-frame button sprite has no disabled picture: `vfn 0x2a8` (disable) plus tint `(0.5, 0.5, 0.5, 0.45)` through `vfn 0xf8` gives a grey look. Confirmed by the owner. A disabled button must stay on screen (owner rule), so the arrows are never hidden.
- `GFX_tiled_window_thin_border` draws black as a button sprite; use `GFX_mini_tooltip` and `GFX_mini_tooltip_active`.
- `iconType` cannot replace a `buttonType` the code binds (`find_btn` returns 0): the reverse-sort "alt" elements must be buttons.

### 3.3 Aircraft picture by model
`variant+0x440` is a libc++ `std::string` with the dds path of the model (`gfx/interface/technologies/USA/AIR/F-14A.dds`); `variant+0x420` holds the 3D entity name (`USA_F14A_entity`). The sprite `GFX_mkpl_<path>` (characters outside [A-Za-z0-9] as `_xx` hex) is generated for every `gfx/interface/technologies/*/AIR/*.dds` of the game and Millennium Dawn. Not confirmed: a model created in the designer with another sprite (the field should follow the choice, no test yet). Files added later need `tools/gen_plane_icon_sprites.py` again.

### 3.4 Ship picture
Hull id = string at `*(design+0x3e0)+0x10` with design = `*(*(ship+0x60))`. The sprite is `GFX_<hull id>_medium` (`GFX_carrier_hull_6_medium`, `GFX_destroyer_hull_3_medium`...). Hulls without such a sprite in the game files (`stealth_*` and `patrol_boat_hull_N` use other names) show no icon. Not checked hull by hull.

### 3.5 Equipment pictures are per archetype in the equipment files
`picture = archetype_fighter_equipment` etc. gives only a role picture (`GFX_archetype_<role>_equipment_medium`). It is the fallback now.

### 3.6 Sheet cutter (editor)
Grid detection, crop to content with margin, several sizes, 24 px preview and `.gfx` output were ported from `cortar_icones.py`; the free grid replaced the global grid. Limits: icons that touch without a gap stay in one tile; sheets with an opaque background need the background removed first; no manual dragging of cut lines. See `docs/gui-editor.md`.

## 4. Performance

### 4.1 Static review of `mk_raidui.h` (Inferred from the code)
- The panel work runs from three places only: the hook `ui_raid_refresh` (`after_refresh`, when the game rebuilds the setup lists), a click (`act` -> `recompute`), and a tab change. There is no per-frame loop of ours.
- `render()` does name lookups through the window finder (`vfn` 0x88/0x98/0xa8/0xc0 with a string): about 40 per call for the fixed widgets plus about 25 per missile row (4 rows) and 30 per launcher row (3 rows), plus 2 x 10 and 2 x 4 for the dropdown cards. Roughly 300 lookups per render. Each lookup is a name search in the container.
- `build_model` is the expensive part: it walks the player's ships and wings (launchers tab) or the air bases and wings (planes tab) and reads many fields through `mag::rd` (`mach_vm_read`-style reads, one syscall each). It runs on every `after_refresh` while the panel is up and on every click.
- Tooltip texts are rebuilt at every render under a mutex (`flt_tip`, `missile_tip`, `air_row_tip`).
- The 1885 plane sprites are only definitions (`spriteType` lines); the textures are not copied. Whether the game loads the 1885 textures at start or lazily was **not measured**.

### 4.2 Measured values
See section 5.

### 4.3 Possible optimisations (do only if the numbers ask for it)
1. Cache the widget pointers per window (`g_win`) in one struct and clear it when the window changes (the same place that clears `g_row_sprite`).
2. Call `build_model` only when the raid type, the tab, or the unit lists change, not on every refresh hook call.
3. Build tooltip strings only for the rows that changed, or lazily when the tooltip key is requested (`tip_text`).
4. Replace per-field `mag::rd` calls by one block read of the object when several fields of the same struct are needed.

## 5. Measured values (2026-11-27)
One run, one line of the `P52 perf` counters (`modkit.log` 23:56:04, panel open for 96 s, save `-continuelastsave`, USA, 7 ships and 15 wings):

| Item | Calls in 96 s | Average |
|---|---|---|
| `after_refresh` (the hook `ui_raid_refresh`, includes the next two) | 1 | 6.25 ms |
| `build_model` | 1 | 2.38 ms |
| `render` | 1 | 1.76 ms |

Reading (Confirmed for the numbers, Inferred for the rest):
- The refresh hook is event driven: it ran once in 96 s, not every frame. The panel costs nothing between events.
- A refresh takes 6 ms, which is under half of one 60 fps frame (16.7 ms), and it happens when the setup lists are rebuilt or the owner opens the window.
- A click (`recompute` = `build_model` + `render`) should cost about 4 ms by adding the two measured parts (**Inferred**: the counters do not log clicks until the next refresh line).
- The remaining 2 ms of the refresh (6.25 - 2.38 - 1.76) are the game list clearing, the `bind_all` on the first call and the widget hiding.
- No optimisation is needed now. The list in 4.3 stays as a to-do only if a larger save (many more ships and wings) makes the numbers grow; the counters stay in the code to check that.

Not measured: the planes tab (it reads the air bases, likely more costly than the launchers tab), a save with hundreds of ships, the game start time with the 1885 extra sprite definitions, and memory use.
