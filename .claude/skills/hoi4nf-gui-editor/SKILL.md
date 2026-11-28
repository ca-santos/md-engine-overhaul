---
name: hoi4nf-gui-editor
description: Work on or use the browser GUI layout editor (tools/gui-editor) that imports game .gui files, edits screens on an 8 px grid, and generates .gui/.gfx/DDS for the mod folder (`md-expansion/`). Use when changing the editor, adding component packs, icons or sprite sheets, debugging an export, or laying out a screen of the mod (for example the raid salvo panel).
---

# GUI layout editor
> The interface hub is `hoi4nf-interface` (guide `docs/gui-interface-guide.md`): new interface findings go there.


Doc: `docs/gui-editor.md` (decisions, schema, packs, icons, limits). Code: `tools/gui-editor/`. Start: `./hoi4nf gui`; tests: `./hoi4nf gui test`.

Layers (keep them separate):
- `core/` pure TypeScript, no Node APIs: `clausewitz.ts` (parser/serializer), `importer.ts` (.gui -> JSON), `generator.ts` (JSON -> .gui), `registry.ts` (component packs), `validate.ts`, `gfx.ts`, `sprites.ts`.
- `server/` Node: `server.ts` (HTTP API), `assets.ts` (DDS<->PNG via ImageMagick, Font Awesome via sharp, sheets), `export.ts`.
- `web/src/` React: `store.ts` (state, history, placement rules), `Stage.tsx`, `Palette.tsx`, `SheetImporter.tsx`, `Props.tsx`, `Layers.tsx`, `layout.ts`.
- `components/builtin|user/<id>/component.json` component packs.

Rules:
- Node runs the `.ts` files directly (type stripping): no enums, no constructor parameter properties, imports end in `.ts`.
- The round trip test (`tests/roundtrip.test.ts`) over every game and `md-expansion/` `.gui` must stay green; run it after touching parser, importer, generator or a builtin pack. Anything a pack does not map must stay in `extra`.
- Placement rules live in `web/src/store.ts` (`moveNodes`, `tryPatch`, `resolveCollision`, `findFreeSlot`, `alignSelected`) and `layout.ts` (`collides`); overlaps are allowed unless `blockOverlap` is on. Anything that puts an element on the grid must go through `core/place.ts` `gridPatch`: an exact pixel size from a game file (`raw.size`) must survive moves.
- Pointer events bubble from an element to its containers and every stage `.node` has the drag handlers: `Stage.tsx` keeps the drag in `dragRef`, calls `stopPropagation` and clears the ref on release. Without that, a move (which *adds* a delta) is applied once per ancestor and the element lands at a multiple of the distance. Test a drag on a nested element in the browser after touching those handlers.
- New elements are placed by `defaultParent()` (next to the selection; inside only with `nestNew`). Copies go through `placeCopies` (one shift for the whole block, `shiftPatch` keeps exact game pixels); layer order is `reorderSelected`; leaving or entering a container is `reparent` (recomputes the position from absolute boxes, so nothing moves on screen).
- Selection is `selection[]` plus `selected` (primary); lock state is `node.locked` and applies to that element only (children stay free; `lockedIds()` is the set, and CSS re-enables pointer events on children of a locked node). Group operations (`deleteSelected`, `moveNodes`, `duplicateSelected`, `lockSelected`) must skip locked elements. "Fix screen" is `web/src/fix.ts` (pure, tested).
- Never write game files. Exports go to `tools/gui-editor/out/` or the mod `md-expansion/` (conflict check + backup, see `server.ts` `/api/export`).
- Add a component with a pack (see the doc) before adding editor code; only a new preview look needs `NodeBody` in `Stage.tsx`.
- Test the UI in a browser on localhost (`http://localhost:5174/?noguard=1` skips the unsaved-changes prompt, which otherwise blocks reloads). Restart the server by the PID of its port (`./hoi4nf gui stop`), never `pkill` by name.
- Report what was not verified in the game; the preview is an approximation.

## More facts (2026-11-26)
- The generator writes `size = { x y }` for `buttonType`/`editBoxType` (the engine rejects `{ width height }`); test `tests/sizes.test.ts`, and the round-trip test normalises old files.
- Exporting without touching the owner's open editor: start a second server (`GUI_EDITOR_PORT=5199 node server/server.ts`, wait for `/api/info`), POST `/api/validate` and `/api/export` with the project JSON as `screen` and `target: out`, then stop it. A running server keeps the old generator in memory.
- Editing a project from a script: nodes have `col/row/cols/rows` (8 px cells) or `offGrid` + `raw.position/size` (exact pixels); `extra` holds raw entries (dropdown parts, background blocks). Order in `children` is the draw order.
- Reference image, `@preview` hidden/sample lines and the dropdown pack are described in `docs/gui-editor.md` and `docs/gui-dropdown.md`.
- A sprite drawn as the orange marker although its file exists: check the DDS header first (`DX10` extension = ImageMagick cannot read it; `toPng` in `server/assets.ts` decodes formats 28/29/87/91 and BC1-3; others unsupported). Details in `docs/gui-editor.md` (2026-11-27).

- A framed sprite (`corneredTileSpriteType`) resizes freely only as the `quadTextureSprite` of a button; as an icon it can only scale proportionally. The sprite tab now creates a button for such sprites (`docs/gui-editor.md`, 2026-11-27).
- Sheets tab (`web/src/SheetImporter.tsx`, `server/cutter.ts`): chroma key background removal, automatic grid (cuts at the empty spaces or snapped near a cols x rows grid, stored as `cuts`), crop to content and centre in a square with margin (`trim`, keep relative sizes, output size), 24 px legibility preview and icon pack (DDS per size + `.gfx` in `out/packs/<sheet>/`). Details and routes: `docs/gui-editor.md` (sections of 2026-11-27); tests `tests/cutter.test.ts`.

## Sheet cutter: free grid and limits (2026-11-27)
- "Free grid" (default on) finds the rows by horizontal empty gaps and the columns inside each row (`detectFreeGrid`, `SheetCuts.rowXs`); a row may have 1 or 5 icons of different widths. A global cols x rows grid cuts several icons into one tile when rows differ.
- Limits: icons that touch without an empty gap stay in one tile; a sheet with an opaque background (checkerboard, grid lines) needs the chroma key / background removal FIRST, because detection is alpha based; no manual dragging of cut lines yet.
- Pack output goes to `tools/gui-editor/out/packs/<sheet>/`, never to the game or the mod. Copy to the mod by hand (skill `hoi4nf-deploy-mod`).
- The editor's exported `out/<screen>/` can be older than the owner's last edit: when the owner pastes a .gui, trust the paste, not `out/`, and do not claim the export is current without checking its timestamp.
- A DDS from the editor can be uncompressed BGRA (24x24 = 2432 bytes). `magick in.dds -flip -define dds:compression=none out.dds` writes the same format.
