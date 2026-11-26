# Raid setup window: UI engine notes (static RE, no runtime verification)

Scope: how the raid setup window (title = raid name, tabs "Unit"/"Origin", prompt, scrolling list) is built and driven in the macOS x86_64 build, and where a plugin can substitute its own panels for raids that start from missile ships. Addresses are Ghidra unslid. "Confirmed" = read directly in decompilation or data files. "Inferred" = deduced from structure, not proven. Nothing here was run in game.

Decompile dumps: `re-lab/out/rs1.txt`..`rs14.txt`.

## 1. GUI definitions (Confirmed)

Vanilla and MD both use `interface/military_raids/country_raids_view.gui`. MD overrides it at `/Volumes/Secundario/caue/Workspace/Millennium-Dawn/interface/military_raids/country_raids_view.gui`. The diff against vanilla is cosmetic: `setup_title` x 25->40 and maxWidth 190->160, `borderSize` added, and `text = "Select a unit:"` hard-coded on `selection_prompt_text`. The engine overwrites the prompt text anyway, so that literal is not what the player sees.

Localisation (`localisation/english/military_raids_l_english.yml`): `raid_creation_unit` "Unit", `raid_creation_source` "Origin", `raid_unit_selection_prompt` "Select a unit:", `raid_source_selection_prompt` "Select $SOURCE_TYPE|H$:", `raid_source_selection_prompt_generic` "Select starting point:", `raid_unit_success_chance_header`, `raid_success_chance_modifier_value` "$VAL|%0+=$" (the "+7%"), `raid_source_list_item_name`, `raid_source_distance_to_target` "$DIST|0H$ km", `raid_source_tooltip_header`.

Setup window `containerWindowType "raid_setup_view"` (240x450, `orientation = center_left`, `position {-300,-200}`, `show_position {5,-200}`, show/hide animation 300 ms):

| element | type | position / size |
|---|---|---|
| `Background` | `GFX_tiled_bg` | |
| `setup_title` | instantTextbox, `hoi_24header` | (25,26), maxWidth 190 (text = raid type name, set from code) |
| `close_button` | button | (-35,7) UPPER_RIGHT, shortcut ESCAPE |
| `raid_creation_steps` | container (holds the tabs) | (32,78) |
| `raid_creation_steps/unit` | button `GFX_sort_button_83x29` | (0,0) |
| `raid_creation_steps/source` | button `GFX_sort_button_83x29` | (93,0) |
| `selection_prompt_text` | instantTextbox `hoi_18mbs` | (20,113), maxWidth 200 |
| `raid_selection_window` | container with vertical scrollbar | (15,135), 210x300 |
| `raid_selection_window/raid_selection_list` | `smoothListBoxType` | (5,5), 200x290 (the one shared list for target, unit and source entries) |

Item templates (top-level `containerWindowType`s in the same file, 200x62):

- `raid_unit_entry`: `background_button` (`GFX_tiled_window_small`, 200x62, the click target); icons `raid_land_unit_icon` (-37,-18, centre-oriented), `raid_air_unit_icon` (-47,-10, scale 0.65, this is the missile/air icon), `xp_level`; textbox `name` (7,5, w186, centred); textbox `success_modifier_text` (145,24, w50), which shows "+7%".
- `raid_source_entry`: `background_button`; textbox `name` (20,10, w160, left); textbox `distance` (20,35, w140).
- Related but not part of setup: `raid_type_entry`, `raid_type_icon_entry`.

Raid instance window `raid_instance_view` (640x598, centred, moveable) is a separate window. This is where success chance, requirements and the final Create/Start buttons live (see section 4). Its elements: `close`, `intel_level`, `terrain_picture`, `unit_picture`, `target_picture`, `create` (position (-120,526), `GFX_play_button`), `start`, `cancel`, `success_display_bg`, `risk_taking_switch_low/medium/high` + texts, `auto_complete(+_text)`, `auto_launch_options` (bg, name, expand_button, expanded_window, names_grid), `raid_phase_title`, `raid_type`, `equipment_list_header/_type_header/_current_amount_header/_required_amount_header`, `equipment_list`, `success_chance`, `preparation`, `risk_taking`, `target_text`, `unit_text`, `success_chance_text`, `success_chance_percent_text`, `disaster_icon`, `disaster_risk_text`, `remaining_time_text`, `progressbar_content/_frame`, `progress_text`.

Nothing in the setup window itself shows success chance or requirement text. Only the per-unit `success_modifier_text` does.

## 2. How the setup window is built and driven

### Object layout (Confirmed unless marked)

`CRaidGuiManager` (mgr, a per-country singleton, obtained with `FUN_10225d650(gui)`); fields used by the decompiled code:

- `+0x48` int step (`ERaidCreationStep`): 0 WaitingForTarget, 1 SelectingUnit, 2 SelectingSource, 3 = source chosen, instance view open (the assert strings name 0/1/2; 3 is set in `FUN_1014e7aa0`).
- `+0x50` pointer to the raid type definition.
- `+0x58..0x7f` selected target (0x28-byte struct).
- `+0x80` selected unit (16-byte unit ref).
- `+0x90..0xc3` selected source (0x38 bytes).
- `+0xc8` vector of eligible unit refs (16 B each, count at `+0xd4`).
- `+0xe0` vector of eligible sources (0x38 B each, count at `+0xec`).
- `+0x110` the raid instance view object (CRaidInstanceView).
- `+0x130` the embedded `CRaidSetupView` object.
- `+0xf60`, `+0x1480`, `+0x1490` are target/hover state, not needed here.

`CRaidSetupView` (view = mgr+0x130, constructor `FUN_101507aa0`, called from `FUN_101507d80`/`FUN_1014e5590`):

- `+0x3d` visible flag; `+0x40` raid type ptr (model, set by `FUN_101509090`/`FUN_101509160`).
- `+0x48` unit-ref array (count `+0x54`); `+0x60` source array (count `+0x6c`, 0x40 B per entry).
- `+0x78` gui object (root = `*(gui+0x4c0)`); `+0x80` the `raid_setup_view` window; `+0x88` manager back-pointer.
- `+0x90` `setup_title` textbox; `+0x98` `selection_prompt_text` textbox; `+0xa0` `raid_selection_list` (smoothlistbox); `+0xa8` `raid_creation_steps` container.
- `+0xb0` button wrapper for tab `unit`; `+0x520` wrapper for tab `source`; `+0x990` wrapper for `close_button`.
- Signal member at `+0x28`. Setting a new model ends with `FUN_1024f72e0(view+0x28)`, which makes the view re-run its refresh (see below).

`FUN_1015081c0` is `CRaidSetupView::Setup`: looks up `raid_setup_view` (via `FUN_102956de0`/vfn 0x68), then `raid_selection_list` (`FUN_1028f3ca0`), `raid_creation_steps` (vfn 0x1f8), `setup_title`, `selection_prompt_text` (vfn 0x98), and the buttons `unit`, `source`, `close_button` (vfn 0x88). Click closures:

- `unit` tab -> `FUN_1014e7d00(mgr, 1)` (go back to step 1, clear unit/source).
- `source` tab -> `FUN_1014e7d00(mgr, 2)`.
- `close_button` -> `FUN_1014e6e90(mgr, 1)` (cancel/reset everything).

### What triggers (re)build (Confirmed)

`FUN_1014e6b60(mgr)` is the master refresh. It is called after any step change (`FUN_1014e7100` target chosen, `FUN_1014e7740` unit chosen, `FUN_1014e7d00` tab clicked, `FUN_1014e6e90`/`FUN_1014e6cf0` reset). It calls `FUN_1014e5ff0(mgr)` ("RefreshSetupLists"):

- Step 1 (SelectingUnit): if there is no valid target it only logs "No target selected when selecting unit". Else `FUN_1014e65c0(mgr)` rebuilds `mgr+0xc8` (eligible unit refs, via `FUN_101541540` -> `FUN_1015415a0`, see below). Then `FUN_101508810(view)` shows the window (sets `+0x3d=1`, window vfn 0x48 then 0x78). The unit refs are copied and sorted (`FUN_1014eac90`, comparator keyed off the country at `+0x898`), then `FUN_101509090(view, raidType, &units)` stores `+0x40/+0x48/+0x54`, zeroes `+0x6c` and fires the view signal.
- Step 2 (SelectingSource): `FUN_1014e68f0(mgr)` rebuilds `mgr+0xe0` via `FUN_101541fd0`. Each source is wrapped into a 0x40-byte record (`FUN_10153ec40` fetches an extra pointer used for the item) and sorted (`FUN_1014eb9b0`). `FUN_101509160(view, raidType, &srcs)` stores them (`+0x60/+0x6c`, zeroes `+0x54`) and fires the signal.
- Any other step: `FUN_101508850(view)` hides the window (`+0x3d=0`, window vfn 0x50, which plays the hide animation).

The view refresh `FUN_101508710` (called from view vfn2/vfn5/vfn10 wrappers `1015088d0`/`101508700`/`1015087a0`):

1. If `view+0x40 != 0`: `FUN_10151f600(raidType)` (raid type display name) -> `FUN_1029624a0(setup_title, str)`.
2. If unit count (`+0x54`) != 0: `FUN_1015089a0(view)`. Else if source count (`+0x6c`) != 0: `FUN_101508c20(view)`.

`FUN_1015089a0` (Unit tab). It clears the list (list vfn 0xb0). For each unit ref it does `operator_new(0x520)` and constructs a `CRaidUnitItem` with `FUN_1014f9850` -> `FUN_1014f9060(item, guiRoot, mgr, unitRef16, raidType, raidTargetStruct)`, then adds it with list vfn 0x28 (`AddItem(item, 0)`). Then it sets tab frames: unit tab (`view+0xb8`) frame 2 (selected), source tab (`view+0x528`) frame 1 plus vfn 0x2a8 (disable). It sets the prompt via `FUN_10281c840("raid_unit_selection_prompt")` + `FUN_1029624a0(prompt, str)`, then refreshes the list (vfn 0xe0).

`FUN_101508c20` (Origin tab). Same shape, items are `CRaidSourceItem` (`FUN_1014fa100` -> `FUN_1014f9a50`, `operator_new(0x520)`). Tab frames swapped (unit 1, source 2), vfn 0x2a0 enables the source tab. The prompt is `raid_source_selection_prompt` with `SOURCE_TYPE` = the string of a single starting-point type if the raid type has exactly one (`FUN_101530c20`), else `raid_source_selection_prompt_generic`.

Item construction from the GUI template (Confirmed):

- `FUN_1014f9060` calls `FUN_1029d8a70(item, guiRoot, "raid_unit_entry")` (clones the template `raid_unit_entry`), stores mgr at `item+0x68`, the unit ref at `item+0x70`, a copy of the target struct at `item+0x4f4`, the raid type at `item+0x518`. `FUN_1014f9240` then wires the `background_button` (click -> `FUN_1014e7740`, tooltip/hover -> `FUN_1014f9930`), sets `name` (`FUN_101551580(unitRef)`), picks `raid_air_unit_icon` vs `raid_land_unit_icon` (the other is hidden with vfn 0x80 + flag `0x10` at `+0x65`; decided by `FUN_101551d40(unitRef)`, nonzero = land), shows `xp_level`, and sets `success_modifier_text` from `FUN_101532930(country+0x898, ...)` formatted with `raid_success_chance_modifier_value`.
- `FUN_1014f9a50` clones `raid_source_entry`, stores mgr at `+0x68`, source struct at `+0x70`, caches distance at `+0xa8` (computed from province distance), wires `background_button` (click -> `FUN_1014e7aa0`), then `FUN_1014f9ed0` fills `name` (`raid_source_list_item_name` with `SOURCE_TYPE` = `FUN_10153e430(source)` = source type string) and `distance` (`raid_source_distance_to_target`).

How a click selects (Confirmed):

- Unit item click closure (`FUN_1014fcb10`) -> `FUN_1014e7740(mgr, unitRef)`: stores unit at `mgr+0x80`, step = 2, `FUN_1014e6b60` (refresh), then `FUN_1014e77f0`.
- `FUN_1014e77f0` (Inferred meaning, Confirmed code): if `FUN_1015231a0(raidType)` is true it computes the source list (`FUN_101541fd0`) and, when non-empty, immediately calls `FUN_1014e7aa0(mgr, firstSource)`. `FUN_1015231a0` returns true when the raid type's starting-point list (`raidType+0x950`, count `+0x95c`) contains the value 1. Value 1 is `rocket_site` per `FUN_101530c20`/`FUN_10153e430`. So for raid types whose starting points include `rocket_site` (this includes `cruise_missile_strike`, `types = { rocket_site submarine carrier air_base }`), picking a unit auto-picks the first source and skips the Origin step. Not verified at runtime; check it before assuming the Origin tab is ever shown for these raids.
- Source item click closure (`FUN_1014fccd0`) -> `FUN_1014e7aa0(mgr, source)`: stores source at `mgr+0x90..0xc3`, step = 3. If the instance view exists (`mgr+0x110`), it updates the pending raid instance (country raid state looked up with `FUN_101540e60(game+0x3b0, ...)`, `+0x10`): `instance+0x90` = raid type, target fields, `FUN_10153b530` (set source), `FUN_10153b590` (set unit), then `FUN_1014f6850`/`FUN_1014f3380` show the instance view. Finally `FUN_1014e6e90(mgr, 1)` is NOT the reset here; it is called with param 1 at the end and resets the step to 0 and the selection (this is how the setup window closes after the source is chosen). Treat the tail of `FUN_1014e7aa0` with care when hooking.
- The same entry points are also fed from the map: `CRaidUnitMapIconData::vfn5` (`10151a240`) -> `FUN_1014e7740`; `CRaidTargetMapIconData::vfn5` (`1015180d0`) -> `FUN_1014e71e0`/`FUN_1014e7100` (target) or `FUN_1014e7270` (quick-create, see below). Source map icons -> `FUN_1014e7aa0`/`FUN_1014fa350`. A plugin that only hooks list item clicks would miss map-icon selection.

### Eligible unit / source enumeration (Confirmed structure, Inferred semantics)

- `FUN_1015415a0(country, outVec16B, filter)` (2283 bytes): filter = {country tag, raid type ptr at +8, target struct, ...}. It runs two parallel enumerations (`FUN_101543770` land divisions, `FUN_101544280` air wings) and appends the 16-byte unit refs. The per-unit requirement test is `FUN_10152df90` (called in a loop by `FUN_101523090(raidType, unitRef)` over `raidType+0x8f8`, 0x58-byte `unit_requirements` entries, count `+0x904`).
- `FUN_101541fd0(vecOut, country, filter)`: enumerates sources from the raid type's starting-point list (`raidType+0x950`, ints). Values 0 and 3 feed the list at `country-source-table+0x10`, values 1 and 4 the list at `+0x28`, value 2 the ship list (`FUN_1015450c0`, `FUN_101545340`). Source records are 0x38 bytes: `+0` int source type (0 air_base, 1 rocket_site, 2 naval_base are Confirmed by `FUN_101530c20`/`FUN_10153e430`; 3 and 4 are ship-based sources, province resolved through the ship ref at `+0x10` -> `ship+0x6f8`), `+4` valid byte, `+8` province/country ptr (types 0..2), `+0x10` 8-byte ship ref (types 3,4), `+0x18..` location key, `+0x20` vtable-like marker `PTR_FUN_103530010`, `+0x28` 8 bytes, `+0x30` int. Inferred mapping of the starting-point keywords to enum: 0 air_base, 1 rocket_site, 2 naval_base, 3 carrier, 4 submarine (pairs 0/3 and 1/4 look like building/ship counterparts). Types 3 and 4 both go through the "ship" branch of `FUN_10153e7a0`/`FUN_10153e1a0`/`FUN_10153e430`, so whichever of carrier/submarine each is, both resolve a ship.
- Unit ref (16 bytes): two 8-byte object refs; `FUN_101551290` is valid if either resolves (dynamic_cast to two different classes, vtables `1034ad220`/`1034ac718`). `FUN_101551d40` non-null means land (division) so the other half is the air wing. Inferred which half is which.

### Final creation (Confirmed)

Two ways a `CCreateRaidCommand` is built and sent:

1. Via the instance window (normal path). Step 3 opens `raid_instance_view`. Its `create` button closure (`NRaids_NUi_CRaidInstanceView_Setup__1_closure__vfn6` = `1014f6fe0`) -> `FUN_1014f4ef0(view)` -> `FUN_1014e7de0(mgr)`: reads the pending instance (`FUN_101540e20(game+0x3b0, ...)+0x10`), constructs the command with `FUN_1014cdc40(...)`, and sends it with `FUN_10284d480(sink, cmd, 0)`; the sink is `(**(mgr+0x20 -> vfn 0x90))()` (the command queue). Then it plays the `raid_create` sound (`FUN_10225b9b0(gui, "raid_create", 1)`).
2. Quick create: `FUN_1014e7270(mgr, raidType, targetStruct)` (called from `CRaidTargetMapIconData::vfn5` and `FUN_1024b5860`): enumerates units (`FUN_1015415a0`), sorts them (`FUN_1014ec940`), takes the first unit, enumerates sources (`FUN_101541fd0`), and sends the command with `param_12 = 1`, `param_13 = 1`, using the first unit and the first source.
3. `FUN_1014d8b80` (caller `FUN_1014d6a10`) is a third creator from queued data (AI/console style; it also logs "created against").

Command constructor (Confirmed): `FUN_1014cdc40(cmd /*0xa8 bytes, vtable &PTR_FUN_10358f648*/, int* actorTag, raidType*, sourceStruct* /*0x38*/, unitRef.lo, unitRef.hi, target.w0, w1, w2, w3, w4 /*5 qwords = 0x28 B*/, int p12, bool p13)`. Field layout: `+0x24` tag, `+0x28` raid type, `+0x30..0x57` target, `+0x58..0x8f` source, `+0x90/+0x98` unit ref, `+0xa0` int (p12), `+0xa4` bool (p13).

`CCreateRaidCommand::Execute` (`1014ce630`) calls `FUN_10151d780(countryRaidMgr, raidType, target, source, unitRef, p12)`, which creates the raid object (rejects "Already has a raid against this target"), calls `FUN_10153b530` (source), `FUN_10153b590` (unit), stores `p12` at `raid+0x40` (Inferred: risk level, because `CSetRaidRiskLevelCommand` exists and default seems 1), and if `p13` is set calls `FUN_101539080(raid, 1)` (Inferred: launch/auto-start flag).

`CCreateRaidCommand::IsValid` (`1014ce010`) rejects with these messages (Confirmed): missing raid type; invalid actor tag; invalid raid target; "leader raid target is missing a province"; invalid raid source (`FUN_10153e1a0`); invalid raid unit (`FUN_101551290`); "raid source ship is not owned by the raid actor"; "raid source is not controlled by the raid actor or its faction"; "raid source has no province"; "raid unit is not owned by the raid actor"; "raid unit does not meet the raid type requirements" (`FUN_101523090`); "raid type cannot be created against this target"; "not allowed to create multiple raids against same target". So any unit/source we pass must be a real wing meeting the type's `unit_requirements` and a real ship of the actor.

## 3. Plugin recommendations

### (a) Detect "starting_point includes submarine and requirement is missiles"

- Hook point: `FUN_1014e5ff0(mgr)` (rva-independent address `1014e5ff0`, `void (CRaidGuiManager*)`). After the original returns, `step = *(int*)(mgr+0x48)`, `type = *(void**)(mgr+0x50)`.
- Starting points: `type+0x950` = int array, `type+0x95c` = count. Value 4 is the inferred submarine id (not confirmed; verify at runtime by dumping the array for `cruise_missile_strike` which lists submarine, carrier, air_base, rocket_site). Fallback that avoids relying on the enum: parse `common/raids/*.txt` ourselves at plugin load and keep a set of raid ids with `submarine` in `starting_point.types` and missile equipment in `unit_requirements`; match by raid id string from `FUN_10151f600(type)` (display-name string, so use the raid key rather than the localised name if a key accessor is found; not found yet).
- Requirement is missiles: `type+0x8f8` array of 0x58-byte entries, count `+0x904`. The equipment type list inside each entry was not decoded. Use the parsed-data fallback.

### (b) Hide the originals, show our panel

- Hide: after the original `FUN_1014e5ff0` ran with step 1 or 2 and a match, call `FUN_101508850(mgr+0x130)` (hides `raid_setup_view` with the hide animation, flag `+0x3d=0`). The vanilla code calls `FUN_101508810` (show) on every refresh, so our hide must run after every refresh (post-hook on `FUN_1014e5ff0`), or alternatively pre-hook `FUN_101508810(view)` (only caller is `FUN_1014e5ff0`) and skip the show when `*(void**)(view->mgr(+0x88)+0x50)` matches. Prefer the second: no flicker, no stale animation.
- Our panel: build it from the submod GUI (add our own `containerWindowType` and item templates in a patched `country_raids_view.gui`, same path as the MD copy; MD already replaces this file, so the plugin's patch must target MD's copy and vanilla's both). Our panel lists missile types with quantities (replacing the Unit list) and ships (replacing the Origin list); reuse `raid_unit_entry`/`raid_source_entry` look. Showing/hiding follows the existing knowledge (vfn 0x80/0x78, flag 0x10 at `+0x65`, buttons reliable, icons not). Reuse the `raid_selection_window` and the title/prompt layout positions above.
- Keep it synced: hide ours when step is 0 or 3, on `close_button` (`FUN_1014e6e90`), and on `FUN_1014e6cf0` (full reset, also calls `FUN_101508850`).
- Our tab buttons: reuse `GFX_sort_button_83x29` at (32,78) and (125,78). The vanilla tab closures call `FUN_1014e7d00(mgr, 1|2)`; call the same functions from our tab clicks so the step stays coherent.

### (c) Confirm -> same create-raid command

Preferred, least invasive: drive the vanilla state machine, then let the vanilla instance window do the creation (it shows success chance, requirements, risk, and uses the exact vanilla command):

1. Pick a nominal wing: the first entry of `mgr+0xc8` (16-byte refs, count `*(int*)(mgr+0xd4)`) after `FUN_1014e65c0(mgr)`. These already pass the `unit_requirements` check. If missiles are not carried by wings in our system, the list will be empty and the command's `FUN_101523090` check will reject; then also hook `FUN_101523090(raidType, unitRef)` (and the enumerators) to return true for matching types. Not verified; this is the main risk.
2. Call `FUN_1014e7740(mgr, &unitRef16)` (step 1 -> 2; `mgr` as first arg, pointer to the 16-byte ref). For rocket_site raid types this already auto-selects the first source and calls `FUN_1014e7aa0` (see section 2), which may pick a land rocket site instead of our ship.
3. Call `FUN_1014e7aa0(mgr, &source38)` with our chosen ship source record (a copy of an entry from `FUN_101541fd0`'s output, i.e. `mgr+0xe0` after `FUN_1014e68f0(mgr)`; entries whose `+0` is the ship type and `+0x10` ref equals our ship). Step becomes 3 and the instance window opens.
4. To finish, either let the player press the vanilla Create, or call `FUN_1014f4ef0(instanceView)` where `instanceView = *(void**)(mgr+0x110)`; its only argument-dependent state is `*(void**)(view+0x58)` = mgr.

Direct alternative (skips the instance window): build the command with `FUN_1014cdc40(operator_new(0xa8), &actorTag, raidType, &source38, unit.lo, unit.hi, target.q0..q4, 1, 0)` with `actorTag = *(int*)FUN_1014e5040(...)` (player tag, as `FUN_1014e7de0` does) and `target` = 5 qwords from `FUN_101538310`/`mgr+0x58..0x7f`, then `FUN_10284d480(sink, cmd, 0)` where `sink = (**(*(void***)(mgr+0x20) + 0x90))(*(void**)(mgr+0x20))`. Mirror `FUN_1014e7de0` exactly (decompiled in `out/rs2.txt`).

Note for both paths: the source ship must be owned by the actor, the unit must satisfy the type requirements, and the target must not already have a raid (IsValid strings above).

### (d) Keep vanilla for other raids

- Only act when the match in (a) is true; otherwise do nothing in the hooks (return the original behaviour untouched).
- Track a per-session flag `ourPanelActive` set only when we hid the vanilla window; clear it when step changes to 0/3 or on any reset, so a later non-matching raid never sees our panel.
- Do not edit `raid_unit_entry`/`raid_source_entry`; add our own templates so vanilla item construction (`FUN_1014f9060`/`FUN_1014f9a50`) never sees a changed layout.
- Map-icon selection feeds the same `FUN_1014e7740`/`FUN_1014e7aa0` entry points, so no extra handling is needed as long as we key off `mgr+0x48`/`mgr+0x50` in the refresh hook rather than off item clicks.

## 4. What else the window shows and what refreshes it

Setup window (Confirmed): title (raid type name, `FUN_101508710` via `FUN_10151f600`), prompt (`FUN_1015089a0`/`FUN_101508c20`), tab selected/disabled state (frames 1/2 + vfn 0x2a8/0x2a0), list. Per unit item: `name`, air/land icon, `xp_level`, `success_modifier_text` ("+7%", `FUN_101532930` = the same success-factor evaluator used for the chance, evaluated as the unit's contribution). Per source item: type name and distance in km. Hover tooltips: unit item -> `FUN_1014f9870` (vfn35); source item -> `FUN_1014fa110` (vfn35: `raid_source_tooltip_header`, `raid_source_tooltip_distance`, SOURCE token); map hover over sources `FUN_1014e8b50` (`tooltip_raid_source_map_hover`). On the map, step 2 also paints the candidate source provinces (`FUN_1014e4630`), cleared by `FUN_1014e46b0`.

Not in the setup window: success chance, requirements text, risk, preparation time. These live in the instance window and its refreshers (`FUN_1014f3380` show, `FUN_1014f33d0` hide, `FUN_1014f56b0`/`CRaidInstanceView::Setup` closures, `FUN_1014e83d0` feedback). The text keys that feed it (from localisation): `raid_unit_requirements_equipment_header`, `raid_unit_requirements_module*`, `raid_unit_requirements_battalion`, `raid_success_chance_*`, `tooltip_raid_no_valid_unit` ("No unit fulfills the requirements:"). Our panel can mimic the per-item "+N%" by formatting the same loc key (`raid_success_chance_modifier_value` with `VAL`) into our own textbox, or leave the success chance entirely to the instance window (recommended, since our flow ends in step 3).

## 5. What could not be established

- Exact enum values of the raid type's starting-point list for carrier/submarine (only 0/1/2 confirmed by string mapping; 3/4 inferred).
- Which half of the 16-byte unit ref is the air wing, and the field order of the 0x38 source record beyond what is listed.
- The layout of the 0x58-byte `unit_requirements` entries and which one-call returns the raid type's key string (only the display-name function `FUN_10151f600` was identified).
- Whether the "rocket_site auto-selects source" shortcut in `FUN_1014e77f0` really fires for the missile raids at runtime (code is clear, but `FUN_1015231a0`'s argument is passed in a register that Ghidra dropped; assumed to be the raid type at `mgr+0x50`).
- The semantics of `p12`/`p13` of the command (risk level / launch flag are inferred from usage).
- Exact behaviour of the tail of `FUN_1014e7aa0` (the call `FUN_1014e6e90(mgr,1)` after the instance update); likely re-enters the reset path, but the instance window clearly stays open via `FUN_1014f3380`. Needs a runtime trace.
- Nothing was run in game: all vfn slot meanings (0x48/0x50/0x78/0x80 show/hide, 0xb0 clear list/set frame, 0xe0 list refresh, 0x28 add item, 0x2a0/0x2a8 enable/disable button) are inferred from usage and the existing engine-facts notes.


## Map icons and raid targets (Confirmed by code and by a live dump, 2026-11-26)
- `M = *(gamestate + 0x3b0)`. `*(M+8)` = array of target object pointers (spec of 5 words at target+8: building targets keep an object pointer in word 0, state targets keep `0 0 <state ptr>`). `*(M+0x148)` = records of 0x38 bytes per target id: list of u16 entries, bit `0x2000` = raid type, low 13 bits = index into the raid type array `*(*_pInstance + 0xa0)` (`_pInstance` pointer at `0x103476e68`), bits `0x4000` / `0x8000` = availability flags (`f1` / `f3` / `f7` in the dump). `*(M+0x160)` = records of 0x38 bytes per map icon (index = province id): list of u32 entries, bit `0x10000000` + target id.
- Each map icon is one province; building targets sit in the province of the building, state targets in one province of the state. In a save with Cuba (604 icons, 1203 targets) no target was in two icons.
- `CRaidTargetMapIconData` (vtable `0x103593548`): `+0x938` pointer to the icon record, `+0x948..` copy of the first target spec, vfn5 builds the window (see `docs/gui-interface-guide.md` section 7), `FUN_101517470` rebuilds the data, `FUN_101517290(icon, province id)` binds the record.
- Raid types whose `target_type` is `building` create their own targets; types with `state = { ... }` share the one target of the state. Consequence for the mod: a building class that no base raid targets gives one lone target (and often a lone map icon) per province. Tool: `plugins/missile-system/dev/inject/raidicons.cc` (read-only, per mod raid: targets, targets with only mod raids, lone icons).
