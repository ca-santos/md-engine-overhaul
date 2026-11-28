# GUI layout editor (browser)

Status: implemented (v0.1, 2026-11-22), tested with automated tests and in a browser. **Not yet tested in the running game**: the exported `.gui`/`.gfx`/DDS files have been checked structurally (round trip, parse, DDS header) but the owner's in-game check is pending.

Static checks of an exported screen: `python3 tools/gui_check.py` (see `gui-interface-guide.md` section 1).

Start it: `./hoi4nf gui` then open http://localhost:5174 (first run installs the npm packages and builds the web app). Tests: `./hoi4nf gui test`. Code: `tools/gui-editor/` (Node 24, TypeScript run directly by Node without a build step, React + Vite for the web app).

```
game .gui/.gfx  --import-->  JSON screen  <--edit-->  browser editor
                                  |
                              generate
                                  v
                  .gui + .gfx + DDS sprites  -->  out/<name>/  or  the mod
```

Why: the raid salvo panel layout was rejected for misalignment (see `missile-raids.md`, note 2026-11-18). Hand-written pixel coordinates do not scale; the editor places everything on a grid.

## Decisions

| # | Decision |
|---|---|
| D1 | Local Node server serving the editor and reading/writing the game and mod (`md-expansion/`) folders; binds to 127.0.0.1 and rejects foreign `Host` headers |
| D2 | TypeScript + React, DOM stage (no canvas), no heavy backend |
| D3 | Lives in `tools/gui-editor/`; this file is its doc |
| D4 | Editing is **grid based**, no free drag |
| D5 | Cell size 8 px, configurable per project (Screen panel, with a confirmation that lists how many elements change) |
| D6 | Importing off-grid game files **preserves** the original pixels in `raw` |
| D7 | New components are added through **component packs**; v1 ships only components that exist in the game |
| D8 | Custom icons: Font Awesome Free, plus user sprite sheets sliced in the editor |
| D9 | v1 scope: new screens from components, and editing existing game `.gui` files (the round trip supports it) |

## Grid rules

1. Position is stored as integer cells (`col`, `row`); the generator emits `x = col * cell`.
2. Size is stored as integer cells (`cols`, `rows`). No half cells, in position or size.
3. Dragging snaps to cells; resizing grows in whole cells; arrow keys move one cell (Shift: five).
4. **Overlaps are allowed** (toolbar option **block overlaps** is off by default). With it on, a drag, a typed value or a drop that would overlap a sibling is refused (red outline and a message), and a palette drop or a sprite change that makes an element grow moves it to the nearest free cells. Elements marked **overlay** may always overlap.
5. Nested containers use a grid relative to the parent, like `.gui` coordinates. `Orientation`/`origo`/`centerPosition` are honoured in the preview; `col`/`row` are offsets from the anchor.
6. A sprite-sized element occupies `ceil(size / cell)` cells and is placed at the cell corner.
   **Icons are resizable**: the game's `iconType` has no `size`, so the handles on the stage (or the width/height-in-cells fields in the properties) change its `scale` property. The aspect ratio is kept; a 64x64 icon dragged to 3 cells gets `scale = 0.375`. Scale 1 is left out of the file. Works for off-grid icons too (their position is untouched). A pack opts in with `"resizeBy": "scale"`.
7. Exact pixels from game files are kept in `raw` (verbatim blocks, `%` sizes and `size = { x y }` included). A node whose *position* is off the grid has `offGrid: true` and `raw.position`; a node whose position is on the grid but whose size is not in whole cells keeps only `raw.size`. **Moving, snapping or aligning an element changes its position only: its exact size stays**. One element dragged lands on the grid; several moved together are shifted rigidly (in pixels for elements still at their game pixels), so a group keeps its exact arrangement (the earlier behaviour dropped the size and made moved elements shrink). **Round size to whole cells** (properties panel) or the *Round exact sizes* option of **Fix screen** convert sizes on request.
8. Everything created in the editor is on the grid.
9. Measured on the vanilla interface (454 `.gui`, 23 432 elements) with an 8 px grid: 53.5 % of the game's elements have an off-grid position. They keep working unchanged; the grid rules apply to what you create or touch.

## Where things go, layer order, containers

- **New elements are added next to the selected element** (same parent), not inside it. A panel is a container, so adding a second panel while the first is selected used to nest it and "group" them; now it does not. Tick **add inside the selected container** at the top of the Components tab to nest, or **Alt-click** a card (Alt-drop on the stage) to nest once. Without Alt a drop goes into the window, not into the container under the pointer.
- **Layer order** (draw order: later = on top): ⤒ to front, ↑ forward, ↓ backward, ⤓ to back, for one or many selected elements (layers panel header, properties, ⌘] / ⌘[ and ⇧⌘] / ⇧⌘[). The relative order of the selected ones is kept; the buttons name the effect, since the layers list shows the first-drawn element first.
- **Containers**: **⇤ out** takes the selection out of its container, **⇥ into** puts it into the container drawn just before it, **Ungroup** removes a container and keeps what is inside, all without moving anything on screen (positions are recomputed from where the element is; its Orientation/origo anchors are cleared, since the new position is absolute). Dragging rows in the layers panel does the same without the recomputation.
- **Copy / paste / duplicate** act on the selection as one block: every copy is shifted by the same amount (one cell when it lands in the same parent, none in another), so the arrangement is kept, also for elements at their exact game pixels. Paste goes next to the selected element, or where the copy came from; with **block overlaps** on the block moves to the nearest free place as a whole. The copies end up selected.
- **Text alignment**: text boxes, buttons, checkboxes and edit boxes have *Text alignment* (`format`: left/center/right; buttons default to center); text boxes and buttons also have *Vertical alignment*. The preview follows both.

## Selecting, locking, fixing

- **Several elements**: Shift/⌘-click toggles (stage and layers), Shift-click in the layers panel selects a range, ⌘A selects everything in the window, dragging on empty space draws a selection rectangle (leaf elements that touch it, containers that fit inside it; an element that surrounds the whole rectangle is not selected, so lock a background panel and select inside it). Dragging any selected element moves them all by whole cells as one undo step; arrows nudge them; Delete removes them all (locked ones cannot be selected; plugin-owned ones, or ones that contain them, and the last window are kept, and the status bar says how many); ⌘D duplicates, ⌘C/⌘V copy and paste, Esc clears the selection. With several selected the properties panel offers three-state checkboxes (*required by plugin*, *overlay*, *locked*, *hidden in preview*: checked for all, none, or some), one **comment** for all, Delete / Duplicate / Copy, **align** left/center/right/top/middle/bottom on the grid, and **shared properties**: every property the selected components have in common, shown as `(mixed)` when they differ; changing one sets it on all of them as one undo step.
- **Locking**: the padlock in the layers panel (or *locked* in the properties, or ⌘L for the selection) makes an element impossible to select, move or delete until it is unlocked; a locked element ignores the pointer, so clicks go to what is behind it. **Only that element is locked: its children stay free** (a locked panel can be used as a backdrop while you select and move what is inside it). Deleting something that holds a locked element is refused. Locked elements are skipped by *Fix screen*. *Unlock all* is at the top of the layers panel. This is editor-only and never exported; the separate *required by plugin* flag (gear) only protects names and deletion.
- **Fix screen** (toolbar): one undo step on this window or all windows, with a live count of what would change. Options: *snap to the grid* (positions only, exact sizes stay; this also lines up near-misaligned elements), *round exact sizes to whole cells* (off), *fix sizes* (containers without a size get one from their content, sizes below one cell become one), *bring elements back inside their window* (only those sticking out by up to 4 cells; further out is treated as deliberate and reported), *rename duplicate names* among siblings (plugin-owned names are kept), *move overlapping elements apart* (off, since overlaps are allowed).

- **Reference image** (toolbar: *reference* checkbox, opacity slider, *Load reference...*; a *Reference* panel appears over the stage with x, y, scale %, opacity, **Move** (drag the image with the mouse; the screen elements ignore the pointer while it is on) and **Reset**; the placement is saved with the project in `view.ref`): a PNG/JPG capture of the game window drawn over the root window at its natural pixel size with its top-left at the window origin (x/y/scale move it; it is never stretched, so a capture of only the visible art, smaller than the window box, still lines up). Stored as `projects/<name>.ref.png` (git-ignored; API `GET/PUT/DELETE /api/projects/<name>/ref`). Use it where the preview cannot be faithful: lists, slot grids and stat panels that the game fills in code. How to capture the designer: window origin on screen = centre of the screen minus half the window size (`countrydivisiondesignerview` is 1200x820, `orientation = CENTER`); crop `1200x820` from a capture of the game window only (`screencapture -l <window id>`), then check a static button (Reset at 20,670) against the editor.
- **Screens with several states** (for example the Division Designer: `hq_view` vs `non_hq_view`, popups): the preview draws everything at once. Mark the elements the game hides by default with *hidden in preview*, or write `# @preview <window>/<path> hidden=true` lines at the top of the `.gui` (the importer reads them). Give fields that a plugin fills a *Preview text* (`sample="..."`, `\n` for a line break).

## JSON screen schema (schema 1)

```json
{
  "schema": 1, "name": "mk_salvo_panel", "grid": { "cell": 8 },
  "source": "interface/military_raids/country_raids_view.gui",
  "export": { "guiPath": "interface/gui_editor/mk_salvo_panel.gui" },
  "spritePrefix": "GFX_nfe_",
  "requiredNames": ["mk_rt0_name"],
  "guiExtra": [], "fileExtra": [],
  "roots": [ { "id": "k3j9x1ab", "type": "container", "name": "mk_salvo_panel",
    "col": 0, "row": 0, "cols": 40, "rows": 30, "props": {}, "extra": [],
    "children": [ { "id": "q8w2e4rt", "type": "icon", "name": "mk_rt0_ic_cruiser",
      "col": 2, "row": 3, "props": { "spriteType": "fa:solid/ship" },
      "required": true, "extra": [], "children": [] } ] } ]
}
```

- `type`: component id, or `generic` for game element types without a pack (kept verbatim with their `guiKey`).
- `props`: validated against the pack; values are strings as in the `.gui` file.
- `extra`: gui entries the pack does not map (parsed Clausewitz AST), emitted verbatim. This is what makes the round trip lossless.
- `guiExtra`: entries inside `guiTypes` that are not elements (for example `@variables`), emitted first. `fileExtra`: other top level entries.
- `required`: a native plugin looks this name up. The editor refuses to delete it, and the validator reports an error when a name in `requiredNames` is missing or duplicated. On import every element whose name starts with a prefix in `requiredPrefixes` (default `mk_`, `config.json`) is locked this way.
- `overlay`: may overlap siblings (only matters with *block overlaps* on).
- `locked`: editor only (see Selecting, locking, fixing), never exported.
- `comment`: a free note per element (properties panel, or for several elements at once). It is saved in the project and written as `# ...` lines above the element in the generated `.gui` (the game ignores comments); comments in imported game files are not read back.
- Comments of the original files are dropped (the parser ignores them). Several top level `guiTypes` blocks in one file are merged into one. A missing `}` at end of file (5 vanilla files have one) is closed with a warning.

Round trip guarantee, tested on every `.gui` of the game and of `md-expansion/`: import -> JSON -> generate gives a tree equal to the original after normalisation (keys case-insensitive, quotes ignored, property order ignored, element order kept).

## Component packs (extensibility)

A component is a folder with a `component.json`, not code in the editor:

```
tools/gui-editor/components/
  builtin/<id>/component.json     shipped (container, icon, button, text, gridbox, checkbox,
                                  editbox, listbox, scrollbar + import-only: window, position, smoothlistbox)
  user/<id>/component.json        yours; loaded at start, listed in the palette
```

Fields: `id`, `label`, `category`, `guiType` (key in the `.gui`, case-insensitive, unique across packs), `container` (may hold children), `palette` (false = import only), `resizeBy` (`scale`: a sprite-sized component resized through its `scale` property), `sizeMode` (`none` sprite-sized, `optional`, `required`, `maxwh` size lives in `maxWidth`/`maxHeight`), `props[]` (`key`, `kind` = sprite/string/text/number/bool/enum/font/color, `options`, `group`, `quote`), `defaults` (`name`, `cols`, `rows`, `props`), `previewSize` (cols/rows used for the preview when no sprite gives a size), `presets` (extra palette cards that create the same component ready-made: `label`, `hint`, `category` (palette section), `name`, `props` (replace the component's defaults), `cols`/`rows`, and `extra`, gui text kept inside the element such as a `background = { ... }` block), `preview.renderer`, and optionally `emit.template`.

`emit.template` replaces the default emitter. It is `.gui` text with placeholders `{{name}} {{x}} {{y}} {{width}} {{height}} {{props.KEY}} {{sprite.KEY}} {{children}}`; the result must be exactly one entry (it is parsed strictly) and may contain several nested elements, so a pack can be a composite such as "leader portrait". `{{sprite.KEY}}` resolves `fa:`/`sheet:` references and registers the sprite for export.

Rules: a pack that fails validation, or reuses a `guiType`, is skipped with an error shown in `/api/info` and the status bar; the editor still starts. A pack cannot override a builtin. Reload packs with `POST /api/reload`.

Only a new preview look needs editor code (`web/src/render.tsx`, `NodeBody`). Every component draws something even without a known sprite (stand-ins for button, checkbox, icon, edit box, scrollbar, list box, grid box).

Progress bars: in the game `progressbartype` is a sprite definition in a `.gfx` file (e.g. `achievement_progress`); no `.gui` uses it as an element. So the palette entry "Progress bar" is a **preset of the icon component** (an icon whose sprite is a progress bar sprite), not a separate element type. Tested in `tests/packs.test.ts`.

## Palette: panels, buttons, text, inputs

Besides the basic components the palette has ready-made presets built from sprites the game really uses (a test checks that every sprite a preset names exists):

- **Panels** (containers with a `background` block): Framed window (`GFX_tiled_bg`), Plain panel, Dark panel, Thin border panel, Paper panel, Small box, Header bar, Highlight frame.
- **Buttons**: the standard 148/123/94/221/261 px buttons, Small button and Wide small button (stretched `GFX_mini_tooltip`), Close button, Arrow up/down.
- **Text**: Title, Big title, Heading, Label, Small text, Centered text, Value (right aligned), Paragraph, Big number, each with the game font that fits (`hoi_24header`, `hoi_18mbs`, `hoi_16mbs`, ...).
- **Inputs**: Checkbox variants (small, green, red, button), Edit box with the dialog background.
- **Basic**: Progress bar (an icon with a progress sprite), Bar frame, Small close icon.

A container's background sprite is edited in the properties panel (**Background sprite**; it writes the `background` block). More presets or whole new components are added as packs (see above).

## Interface of other mods (Millennium Dawn)

Besides the game, the editor reads the interface of mods, read only, so their sprites, windows, fonts and texts can be used as building blocks. **Millennium Dawn** is detected automatically from the Steam Workshop (`steamapps/workshop/content/394360/2777392649`, v2.0.3 here): 56 447 sprites and 285 screens on top of the game's (78 479 sprites in all, 596 screens). Add other mods with `extraRoots` in `config.json` (`autoDetectMods: false` turns the detection off).

Sources are layered like the game loads them: **game < mods < the mod (`md-expansion/`)**, and a later one replaces an earlier one with the same sprite name or the same file path. So a screen listed as "Millennium Dawn" is the file the game would use with that mod on. The **Sprites** tab has an *all sources* filter (counts per source) and the **Blocks** tab an origin filter; cards of mod screens carry the mod's name. Fonts (`gfx/fonts`), localisation and textures of the mod are used for the previews. Nothing is ever written to a mod folder.

The parser reads all 288 `.gui` files of Millennium Dawn without loss (a test checks the round trip when the mod is installed; 8 of them are empty files, which stay empty). Mod fonts and texts mean the preview of a mod screen looks like it does in the game with the mod enabled.

## Icons

Sprite references in `props` (kind `sprite`):

| Reference | Meaning |
|---|---|
| `GFX_xxx` | a sprite defined by the game or a mod (25 307 indexed from every `.gfx`) |
| `fa:<style>/<icon>[#rrggbb]` | Font Awesome Free (`solid`, `regular`, `brands`; 2 606 icons), rasterised at export |
| `sheet:<sheet>/<tile>` | a named tile of an imported sprite sheet |

**Export**: each used FA icon or sheet tile becomes a 64x64 (or tile size) PNG, converted by ImageMagick to an **uncompressed 32 bit DDS without mipmaps** (the format of 88 % of the vanilla interface textures). Files go to `gfx/interface/gui_editor/<name>.dds`, the sprite definitions to `interface/gui_editor/<screen>.gfx` (vanilla has `.gfx` files in subfolders), names `GFX_nfe_fa_solid_ship`, `GFX_nfe_<sheet>_<tile>` (prefix configurable). FA colour is baked into the sprite (the glyph is white unless `#rrggbb` is given).

**Font Awesome licence**: Free icons are CC BY 4.0, fonts OFL 1.1, code MIT. Each export that uses FA writes `gfx/interface/gui_editor/FONT_AWESOME_LICENSE.txt` with the attribution and the package licence text. The package (`@fortawesome/fontawesome-free`, version pinned in `package-lock.json`) is installed locally by npm, so the editor works offline. Check the licence again before sharing the generated mod.

**Sheet slicer** (Sheets tab): upload a PNG, JPG or DDS (stored as PNG; a JPG has no transparency, so tiles of one flat colour count as empty and the exported sprites are opaque), set tile size (default 64x64), margin, spacing, offset; the sheet is shown with its tile grid, fully transparent tiles are detected and hidden; select tiles (click, Shift-click range, "Select all non-empty"), name them (default `tile_<col>_<row>`, or prefix + running number with "Rename in order", plus tags). Names must be unique and `[A-Za-z0-9_-]`. The whole sheet stays in the project (`icons/sheets/<sheet>/sheet.png` + `sheet.json`); only used tiles are exported, one DDS each. A tile size that does not divide the sheet leaves a partial last row/column that is reported and ignored. Saved sheets can be edited again or deleted; their tiles are in Icons -> My sheets.

## Using it

1. **New** (or Blocks tab -> a game `.gui` -> *Open as screen*, or insert one window of it as a block).
2. Palette: Components (each card shows how it looks; click or drag), Sprites (game sprites; click applies to the selected element, drag onto an element replaces its sprite), Icons (Font Awesome, My sheets), Blocks (a grid of live miniatures: one card per game `.gui` file, then one per window of the picked file; click a window to insert it), Sheets.
3. Stage: drag to move (several at once, see Selecting, locking, fixing), handles to resize, arrows to nudge, Delete, Cmd+D duplicate, Cmd+C/V, Cmd+Z / Shift+Cmd+Z, Cmd+S save (projects live in `projects/<name>.json`, one `.bak` generation kept).
4. Right side: layers (drag to reorder or move into a container; the window selector shows the 14 windows of a file one at a time), properties (placement in cells, pack properties, "other game entries kept verbatim"), screen settings when nothing is selected (grid cell, sprite prefix, output `.gui` path, names a plugin looks up).
5. **Preview .gui** shows the generated text. **Export** writes to `tools/gui-editor/out/<name>/`. **Install to mod** writes into `md-expansion/` after a confirmation.

Export safety: validation errors (unknown component, missing required name, missing sheet tile, unknown FA icon...) block it. In the mod, a `.gui`/`.gfx` that was not generated by the editor (no marker line) is **not** overwritten unless you confirm; every replaced file is first copied to `out/backup/<timestamp>/`. The server never writes outside the target folder.

## Server API (all local)

`GET /api/info|components|sprites|guifiles|fa/index|fa/license|sheets|projects|font/<name>`, `POST /api/loc {keys}`, `GET /api/texture?path=` (DDS/TGA -> PNG, cached in `.cache/`), `POST /api/import {file,cell}`, `POST /api/validate|generate`, `POST /api/export {screen,target:"out"|"submod",force}`, `PUT/GET /api/projects/<name>`, `POST /api/sheets/analyze`, `PUT/GET /api/sheets/<name>/image|meta`, `GET /api/sheets/<name>/tile/<tile>.png`, `DELETE /api/sheets/<name>`, `POST /api/reload`. Config (optional `config.json`): `gameRoot`, `submodRoot`, `extraRoots` (more mods, read only), `autoDetectMods`, `outDir`, `port`, `requiredPrefixes`; env `HOI4_ROOT`, `GUI_EDITOR_PORT`.

## Known limits (honest list)

- Not verified in the running game yet. Open questions: whether the game accepts the uncompressed DDS exactly as ImageMagick writes it (vanilla uses the same layout), and how buttons with a one-frame FA/sheet sprite behave (vanilla button sprites have several frames for the hover/pressed states).
- The preview aims at 1:1 and is checked against a screenshot of the game (`img/gui-editor-raid-panel-vs-game.png`, game on the left; that capture is of an older layout of the panel, so positions differ, the look matches). What it does: draws text with the game's bitmap fonts (`gfx/fonts/*.fnt`, glyph by glyph, with kerning, alignment and word wrap inside `maxWidth`), resolves localisation keys from the English `.yml` files, stretches `quadTextureSprite` and sized buttons to their `size`, draws cornered-tile sprites with their corners (rescaled when the texture differs from the sprite size, never larger than half the element), anchors elements by `Orientation`, and reads `size = { x y }` like `{ width height }`. A texture named by a `.gfx` but missing on disk is looked up with another extension (the game does that) and, if still missing, drawn as an orange hatched marker with the sprite name.
- What the preview cannot know: text and visibility decided by a plugin at run time. Use **hidden in preview** (eye in the layers panel) for elements the game hides in a given state, and **Preview text** for text a plugin fills in. Both are saved in the project and never exported. The raid project has the missile salvo state set up this way (unit list, creation steps and prompt hidden).
- Still approximate: colour codes in texts (`§Y`) are dropped, not coloured; `clipping`, scrolling lists and animations are not applied; multi-frame `background` sprites are stretched; the toolbar toggle **outlines** (off by default) draws the structure lines, off gives the screen as the game shows it.
- Comments in imported files are lost on regenerate.
- The sprite index reads image sizes from DDS, TGA and PNG headers. 512 sprites point to texture files that are not in this install (DLC content); they show their name instead of a picture.
- Resizing is disabled for off-grid containers and other elements that have a real size; icons (and any pack with `resizeBy: scale`) resize through `scale` and keep their aspect ratio, so a non-square sprite cannot be stretched.
- Only one window of an imported file is shown at a time; the rest stay in the project and are exported with it.

## Prior art reviewed (2026-11-22), not reused

- Dino's HOI4 Mod Builder (itch.io, closed source, no licence): data-driven window builder (resources, leader portrait, allies lists) with numeric X/Y, a grid toggle, window templates and partial export. Ideas copied: templates, grid toggle, numeric position fields, partial export, window id/title. No code or assets.
- A browser GUI workbench by another author (YouTube demo, closed, site unreachable when checked): confirms that browser -> exported mod ZIP is viable. Nothing reused.


## Changes of 2026-11-23 (the editor must show what the game shows)

- **Sprite index follows the files.** The server rebuilds its sprite index by itself when a `.gfx` file of the mod or of a user mod changes (checked at most once a second on `/api/info`, `/api/sprites`, `/api/texture`; `spriteRev` in `/api/info`). The browser fetches the list again when its tab gets the focus. Before this, a sprite whose texture path was edited kept the old (missing) texture in the preview until the server was restarted (the green ship rows showed as a striped placeholder).
- **Preview sprite for icons.** An `iconType` element has a field *Preview sprite* (`sample`, never exported): the sprite name drawn in the editor for icons whose sprite a plugin sets at run time (the missile rows of the salvo panel use different generations).
- **Project `country_raids_view`** (named after the file it generates, `interface/military_raids/country_raids_view.gui`) was an old copy of the panel (it rendered overlapped); it is now a copy of `raid_missile_panel` (backup `projects/country_raids_view.json.pre-sync`). The import of the installed file gives the same tree as the project for the `raid_setup_view` window (checked: 0 differences).
- **Preview flags travel inside the .gui.** The generator writes the preview-only flags (hidden, sample text/sprite) as comment lines at the top of the generated file (`# @preview raid_setup_view/raid_creation_steps hidden=true`, `# @preview raid_setup_view/mk_rp_hdr sample="Salvo: 0 / 20"`), the game ignores them, and the importer reads them back. So the Blocks tab, "Open as screen" and any import of `interface/military_raids/country_raids_view.gui` look like the game (the vanilla Unit/Origin buttons, hidden by the plugin, are no longer drawn). Names with spaces or `/` are skipped. Test: `tests/roundtrip.test.ts`.

## Dropdown component (2026-11-23)
Pack `components/builtin/dropdown` (guiType `dropDownBoxType`; engine side and recipe in `docs/gui-dropdown.md`; presets *selection list* and *designer style*, properties `expandedOnTop`, `switch_frame_on_expand`, `contractOnLeave`, `hideHeaderOnExpand`). The palette preset "Dropdown (game style)" creates the vanilla structure (`containerWindowType` bg, `instantTextboxType` name, `expandButton`, `expandedWindow` with `gridBoxType names_grid`). Position and size are on the grid; the inner blocks are kept verbatim as `extra` (not editable in the property panel, edit them with the "extra" field or the Blocks tab), so import/export of game files round-trips. The preview is a stand-in: the game's `GFX_generic_background`, the text (set `sample` to change it) and `GFX_expand_button`; the opened list is not drawn. Not tested in the game (Inferred from the vanilla `auto_launch_options` block).

## Missing sprites: DX10 DDS textures (2026-11-27)
Case: `GFX_USA_strategic_bomber2_medium` (aircraft icons of the salvo panel rows) showed the orange "missing" marker.
- **Confirmed** The sprite is indexed correctly: `workshop/.../2777392649/interface/mdult_air.gfx:2136`, texture `gfx/interface/technologies/USA/AIR/XB-70.dds`, 144x68, present in the mod folder. The index and the root order were fine.
- **Confirmed** The failure is in `GET /api/texture` (`toPng` in `server/assets.ts`): the file is a DDS with a DX10 extension header (FourCC `DX10`, DXGI format 91 = B8G8R8A8_UNORM_SRGB, uncompressed). ImageMagick 7.1.2 answers "no decode delegate" for it, so the browser got an error and drew the marker.
- **Confirmed** Count of DX10 DDS under the `gfx` folders of game + Millennium Dawn + md-expansion: format 91 4 757 files, 29 four, 87 one, 78 one. Vanilla has none; they are all mod textures (3 476 indexed sprites use one, about 3 262 of them `*_medium` equipment icons). Missile icons (`GFX_guided_missile_equipment_N_medium`, `GFX_hypersonic_..._N_medium`, `GFX_IRBMN_medium`, used by `mk_raidui.h`) are not DX10 and were never affected.
- **Fix** `server/assets.ts` `toPng`: DX10 files with a 32 bit format (28, 29, 87, 91) are read from the raw bytes (BGRA swapped to RGBA, first mip only, sRGB not converted) and written with sharp; BC1/BC2/BC3 (70-78) are rewritten as legacy DXT1/3/5 and passed to ImageMagick; any other DXGI format (BC4, BC5, BC7) throws and the editor shows the marker. Test: `tests/assets.test.ts` (DX10 BGRA). The server must be restarted to load the change; failed conversions were never cached.
- **Confirmed** Still missing after the fix: 463 sprites (380 game, 83 Millennium Dawn; 343 distinct files) whose `.gfx` names a texture that is not in the install (209 `gfx/interface/technologies`, 127 `gfx/interface/ideas`, about 90 `gfx/leaders/...`, a few operations). The game has the same hole (DLC art not installed, or a mod pointing at a file it does not ship). The editor draws the hatched marker with the sprite name. 68 of them have a file with the same base name in another folder; this is not used as a fallback because the game would not load it either. 32 sprites have no `texturefile` (frame/anim types such as `GFX_mapicon_unit_flag_stripe_visible`).
- **Confirmed** The `.gui` files of the old submod referenced 318 sprite names: 316 resolve to a texture, 2 have no texture (`GFX_mapicon_unit_flag_stripe_visible`, game sprite). The salvo panel project names no sprite that is undefined or missing on disk.

## Framed sprites are placed as buttons (2026-11-27, Confirmed in the code)
The component `icon` resizes only through `scale` (`resizeBy: 'scale'`), so an icon can only be resized proportionally. A sprite with fixed corners (`corneredTileSpriteType`, for example `GFX_mini_tooltip` and `GFX_mini_tooltip_active`) is stretched by the size of its widget, so it must be the `quadTextureSprite` of a button (free size, and the rule of `docs/gui-interface-guide.md`: a cornered quad needs `size = { x y }`). Before this change a click or a drop of any sprite created an icon, so a framed sprite could not be resized freely. Now (`web/src/store.ts`: `isFramedSprite`, `nodeForSprite`, `setSpriteOnNode`, `addSpriteNode`; used by `Palette.tsx` and `Stage.tsx`): a framed sprite becomes a `button` with `quadTextureSprite` (size starts at the sprite's own size, no `spriteType`), a drop on a node that has a quad sprite key sets that key, every other sprite still becomes an icon. An existing icon that holds a framed sprite stays an icon: change its component to a button.

## Background removal in the sheet cutter (2026-11-27, Confirmed: unit tests and a request to the running server)
The remover of the owner's script `cortar_icones.py` (chroma key with soft edges and unmixing of the key colour) is now part of the Sheets tab (`web/src/SheetImporter.tsx`, `server/assets.ts` `removeChroma`, route `POST /api/sheets/chroma?key=<hex>&low=<n>&high=<n>`).
- **Panel:** checkbox "Remove the background (chroma key)"; key colour (picker, 6 hex digits, presets Magenta / Green / Blue, "Pick top-left" takes the colour of the top left pixel of the image); `low` (up to this chroma strength a pixel stays opaque, default 40) and `high` (from here fully transparent, default 200; the defaults of the script); a Defaults button. The cleaned image replaces the original for the grid, the preview (the checkerboard shows the transparency), the empty-tile test and the saved sheet; Save waits until the removal has finished. A saved sheet is stored already cleaned (editing it later starts with the option off).
- **Algorithm (same as the script):** strength = min(R,B) - G for magenta, G - max(R,B) for green, B - max(R,G) for blue, otherwise 255 - distance x 255/200; alpha = clamp((high - strength) / (high - low)); foreground = (rgb - (1 - alpha) x key) / alpha; for a magenta key the remaining excess min(R,B) - G is cut. Difference: a transparency the image already has is kept (multiplied into the result); the script ignores it.
- **The rest of the script** is integrated too, see the next section.
- **Tests:** `tests/assets.test.ts` (65 tests pass). The script itself was not run (numpy and Pillow are not installed on this machine); the port follows its code line by line.

## Automatic grid, crop and centre, sizes, preview and icon pack in the sheet cutter (2026-11-27, Confirmed: unit tests and requests to the running server)
The other functions of `cortar_icones.py` live in `server/cutter.ts` (tests: `tests/cutter.test.ts`; 72 tests pass in total). The script itself was not run (no numpy or Pillow here); the port follows its logic.
- **Automatic grid** (`detectGrid`, route `POST /api/sheets/grid?cols=&rows=&minpx=`, optionally `xs=`/`ys=` to analyse known cut lines): the visible pixels (alpha above 40) are counted per column and per row. Columns and rows at 0: the cuts go in the middle of every empty gap of at least 4 px, a run narrower than 8 px is dropped (works with uneven cells). Both set: a uniform grid is laid out and every cut moves to the emptiest place within 30 % of a cell around its ideal line (the nearest on a tie), so no icon is cut in two. A cell with fewer than `minpx` (default 150) visible pixels is empty. The result is stored in the sheet as `cuts: { xs, ys }`; `tileRect` uses it instead of the uniform grid.
- **Crop and centre** (`trim` in the sheet meta: `enabled`, `margin` fraction 0 to 0.45, default 6 %, `keepScale`, `minPixels`, `size`, `sharpen`): each tile is cut to the bounding box of its content, centred in a transparent square whose side is the icon side / (1 - 2 x margin). `keepScale` makes all icons use the side of the biggest one, so a small icon stays small; without it every icon fills its square. An empty tile is exported as it is. Tile route and export (`trimmedTile`) use this, so the sprites in the exported `.gui` are the trimmed ones.
- **Sizes:** `size` (0 = natural) resizes with Lanczos in premultiplied alpha (no dark halo). `sharpen` applies up to 32 px; it is an approximation of the script's UnsharpMask (radius 0.8, 60 %), not identical.
- **Preview** (`GET /api/sheets/<name>/preview.png?size=24`, shown under the Save button): every icon at the chosen size and 3x enlarged, on a dark and a light background, numbered in reading order.
- **Icon pack** (`POST /api/sheets/<name>/pack` with `sizes` (1 to 6, 8 to 512 px), `prefix` (GFX_...), `dir` (gfx/...), `gfxFile`): a DDS per icon and size (`<dir>/<size>px/<tile>.dds`), a `.gfx` with one spriteType per icon (the biggest size, or `gfxSize`) and `preview.png`, written to `<outDir>/packs/<sheet>/` (the editor out folder, never to the game or the mod). Copy the files to the mod by hand.
- **Panel:** radio Fixed grid / Automatic grid (columns, rows, "empty below" px, Detect grid), checkbox "Crop to the icon and centre in a square" (margin %, keep the relative sizes, size, sharpen), and after a save the preview and the pack form. Editing a saved sheet loads its cuts and trim options.
- **Check on a synthetic sheet** (magenta background, 5 icons, one cell empty): detection found 3x2 cells with the empty one flagged, the tile came out 32x32, the preview showed the smaller icon smaller (keep scale), the pack wrote 6 DDS plus the .gfx.
- **Free grid (2026-11-27, owner correction):** a global grid put two icons in one cell when rows differ (tanks and launchers on a sheet). `detectFreeGrid` (`POST /api/sheets/grid?free=1`) finds the rows by the horizontal gaps and then the columns inside each row only; the result is `cuts.rowXs[row]` (a row may have 1 or 5 tiles, any widths). It is the default of the panel (checkbox "Free grid"); columns/rows numbers apply only when it is off. Test in `tests/cutter.test.ts`. Limit: an icon that touches another one (no empty gap) stays in one tile; no manual dragging of cut lines yet.

## Migration to `md-expansion/` (2026-11-28)
The editor's "submod" is now the mod folder `md-expansion/` of this project: config key `modRoot` (was `submodRoot`), env `GUI_EDITOR_MOD` (was `GUI_EDITOR_SUBMOD`), export target `mod` (was `submod`), button "Install to mod", source label "Mod". The old default `submod-missile-vls/` no longer exists; the `extraRoots` entry for md-expansion was removed from `config.json` (the mod is the install target, listed once). The tests (73) pass against `md-expansion/`.
