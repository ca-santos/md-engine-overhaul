# Engine facts (macOS x86_64 build, UUID C9EFC934-BD4F-38E6-A3B7-366D79A1BD67)

Evidence levels: Confirmed = seen in the running game or in logs; Inferred = from decompiled code only. Addresses are Ghidra names (`FUN_<hex>`), unslid; the executable is non-PIE, so the slide is 0 in practice but code adds `mk_slide()` anyway. Class layouts also live in `re-lab/types/classes/`.

## Calling and hooking
- x86-64 System V. A C++ method receives `this` as the first argument. A hook with six integer arguments forwards them unchanged (Confirmed).
- A function can be hooked only if its first bytes can be relocated (the patcher validates with capstone; typical prologue `55 48 89 e5 41 57` = 6 bytes).
- To find the real caller of a function: call `backtrace()` inside the hook; the first frames are the trampoline and then the caller. The caller range gives the enclosing function (used to detect "inside the picker build", for example).
- The game's reference objects are keys `{type id, instance id}` resolved by `FUN_10280ef30(key)`; ship key at `member+8`, variant key `{70, id}` at `member+0xa8`.

## Ships and air bases
- `CShip` (vtable 0x10351a380): `+0xc` id, `+0x88` definition, `+0x6c0` strength (x100000), `+0x6c8` organisation, `+0x6d0` experience (x100000, 0..1), `+0x7c8` name object (`std::string` at `+0x58`), `+0x6f0` fleet, `+0x6f8` `CAirBase`. `+0x5f0` bit 0x80 = submarine, `+0x5f4 & 0x20` = launcher (2026-11-26: reads 0 on EVERY launcher base of every country; test the base kind `base+0x7c == 1` instead), `+0x5f2 & 0x40` = carrier hull, `+0x348` carrier_size stat, stat array: lg 25 (`+0x1d0` on the variant), hg 27 (`+0x1e0`), torpedo 29 (`+0x1f0`), submarine 30 (`+0x1f8`), AA 31 (`ship+0x200`), free stat 71 (`+0x340`), carrier size 72, submarine carrier size 73 (`+0x350`).
- `CAirBase` (vtable 0x10351a668): `+0x60` ship key, `+0x68` non-null for land bases, `+0x78` capacity, `+0x7c` kind (0 hangar, 1 launcher, 2 gun emplacement; the kind also selects the per-country list `FUN_1009ec880` / `FUN_1009ec680`), `+0x88` mask, slots array `+0x30` (count `+0x3c`) indexed by country tag.
- Country container (vtable 0x10351a5e8): pool vector `+0xb8` (count `+0xc4`) of `CAirWingPool` (vtable 0x1034ac6c0): wing vector `+0x28` (count `+0x34`). `CAirWing` (vtable 0x1034ac5f8): `+0x74` missile count, `+0x78` base key, `+0x1c8` equipment map (data `+0x20`, count `+0x2c`, entries {variant*, int64 amount x100000}); keep `+0x74` and the map consistent (`wing_add`).
- Pools of a base for a country: `FUN_1009ea270(base, &countryKey)`; slots of a design: `FUN_1009e99a0(base)`; IsCarrier `FUN_1009d7ba0`; launcher test `FUN_1009d8ca0`; AA getter `FUN_1009d9290`.
- Equipment variant (vtable 0x10357de88): stat array at `+0x108 + 8*i`; `naval_strike_attack` = index 47 (`+0x280`) for missiles. The attack used in naval combat comes from the SHARED variant, not from the ship.

## Naval combat
`CNavalCombatant` is one side: `+0x18` combat, group vector `+0xe0` (count `+0xec`) of `CFEXGroup` (members vector `+8`, count `+0x14`); `CFEXMember`: ship key `+8`, variant key `+0xa8`, state `+0xc0` (1/2 fighting, 8 escaping, 0x10/0x20 left). Side initial strength `+0x170`, dealt `+0x178`. Disengage a side: `FUN_10260f160(side, 1)`. Per-round hooks: vfn20 / vfn23 (rounds), vfn12 (end of combat).

## Countries and stockpile
Country by id: `FUN_101277ac0(&id)`; equipment stock `E = *(country+0xd10)`, stock map at `E+0x200` (array `+0x20`, count `+0x2c`, entries {equipment*, int64 amount x100000}). Global state pointer `DAT_10372bf00` (gamestate, hours counter via `mk::hours()`), UI context `DAT_10372be88`.

## Fleet commands
Return to port: `CNavyDetachShipsAndRepairCommand::Execute` `FUN_1008703b0` with a minimal command object (`+0x28` key array, `+0x34` count, `+0x40` fleet key). The fleet key that works is the reference header at `fleet+0x18`. Call it from the main idle function (hook `CInGameIdler::vfn5` at `0x1007a95b0`), never inside the combat tick.

## Selection and map mode (UI)
`ctx = DAT_10372be88`; the unit selection is the list at `ctx+0x500` (head node `ctx+0x530`, count `ctx+0x540`; node `{obj, prev, next at +0x10, flag}`); select `FUN_1006bce50(ctx, obj, clearFirst, checkSelectable)`, clear `FUN_1006bd0e0`. Map mode: `OnMapModeChange(inst, mode, flag)` at `0x10081a1c0`, instance `0x10081aac0`, current mode `**(u32**)(inst+8)`; mode 2 = fleet panel, mode 1 = air screen; entering mode 1 clears the selection. The view-id history (`sel+0xa8`) is not used by these jumps.

## GUI patterns (all Confirmed in the game)
- Containers: vfn `+0x88` finds a button by name `(container, name, len, 1)`, `+0xa8` an icon, `+0x98` a text box, `+0x1f8` a sub window.
- Visibility: hide = vfn `+0x80` AND set flag `0x10` in the byte at `element+0x65`; show = clear that flag, then vfn `+0x78`. Icons did not hide reliably; buttons do.
- Click handler: create a signal with `FUN_101e1b900` (28 arguments, zeroed 0x500 byte buffer; `owner`, `handler` pointer), add it to `button+0x70` with `(*(vt70+0x10))(button+0x70, signal)`. The handler receives `owner`. Do NOT call `button vfn +0x240(owner)` unless the owner is a tooltip handler class (it crashed).
- Set a text box text: `FUN_1029624a0(textbox, std::string*)` (libc++ layout).
- Tooltips: prefer `pdx_tooltip = "KEY"` in the gui file (no native code).
- A window created once and reused: the picker popup is built once; only its list is rebuilt on open (hook the list function to reset state).
- Shortcuts: a gui button can have `shortcut = "BACKSPACE"` (works; several buttons with the same shortcut: only visible ones react).
- Sprites: the game's own Back button is `GFX_NV_btn_select` (134x31 texture, 2 frames = 67x31 button), close `GFX_NV_btn_close` 31x31, both at y=3 in the fleet entry; in the base header the close button is at x=519 y=8.

## Console and defines
Console commands: table initializer `0x100136020` (hook `ext_cmds`); `add_equipment <amount> <equipment>` (amount first, only equipment the country knows). Defines are written natively after load (`NAir::MISSILE_LAUNCHER_CAPACITY` via `mk_define_set`); a defines file cannot lower it below 10 (the game clamps).

## Global flags (script flags set from native code)
Console `set_global_flag` is `FUN_100172560`; the script effect is `FUN_1010d1e90`. Both end in `SetGlobalFlag = FUN_1006b7a90(*(gamestate + 0x220), flagId, value, days)` with `gamestate = *DAT_10372bf00` (value 1, `days` > 0 = expiry in game days, 0 = permanent). The flag id comes from `FUN_102c02480(&{const char *ptr, size_t len})` (a string VIEW, not a `std::string`: passing a `std::string` crashed the game); it returns 0 when no loaded script mentions the flag. Call it from the main thread (the idle hook). Confirmed: the id is found and the call returns when a script mentions the flag. Not confirmed: that `has_global_flag` sees the value.

## Console hygiene
The in-process driver types into whatever has focus; typing without a focused console triggers map hotkeys.

## Known unknowns
Fleet object validity after deletion (the Back button keeps raw pointers); whether `hg/lg` attacks can hit submarines; run-time behaviour on other builds.

## Added 2026-11-18: raids, wings, fleets (Confirmed in the running game unless marked)
Details and evidence in `missile-raids.md` and `missile-ship-logistics.md`.

Wings and the magazine
- Slide of the executable is 0 on this machine (`slide: 0x0`); Ghidra addresses are used as they are plus `mk_slide()`.
- Wing: `+0x74` missile count (int), equipment map at `+0x1c8` (`+0x20` data, `+0x2c` count, entries `{variant*, amount x1e5}`; keep both in sync), composition read by raids = `wing + 0x1c8`, raid key `+0x9c4`, pool `+0x30`, `+0x40` of the pool = base. A unit key resolves (`FUN_10280ef30`) to the object header +0x10.
- Launcher bases of the country: `FUN_1012553d0(country)` container, launcher list at `+0x28` (array, count `+0xc`), hangar list `+0x10`; a ship base has `base+0x68 == 0` (a rocket site has a province pointer there). Country object: `FUN_101277ac0(&tag)`; stockpile map `*(country+0xd10)+0x200` (`+0x20` data, `+0x2c` count, entries `{equipment*, amount x1e5}`).
- Wing capacity `FUN_10004dc20(wing)` is asked by the supply code (`FUN_100054ad0`, `FUN_100054b20`, `FUN_100055640`, `FUN_100055810`), the hourly update `FUN_10004ed70`, the excess return `FUN_10004f180` and the UI. The game drops a wing whose capacity is 0.
- Hourly wing update `FUN_10004ed70`; adding planes `FUN_10004aa40`, removing `FUN_10004aba0`, random loss `FUN_10004ac20`; the player's deploy command `CDeployAirWingCommand` -> `FUN_1009f4ea0`.

Ships and fleets (`CTaskForce`, the "fleet")
- Ship: `+0xc` id, `+0x6f0` fleet, `+0x6f8` air base, `+0x6c0` strength (x1e5), max strength `FUN_1009d7bf0(ship)`, strength ratio `FUN_1009da600` (used by the UI: do not hook), `+0x8c4` damaged critical parts (non-zero keeps the repair trip alive), `+0x7c8` name object.
- Fleet: `+0x340` ships (array of pointers), `+0x34c` count, `+0x1f0` province (`+0x9c` id, `+0x188` owner; owner 0 at sea), `+0x1d8` home reference, `+0x24` destination of the current order (a move order writes the province id there), `+0x338` mission object (a fleet on a naval mission; the mission object vtable `0x1034fc698`), `+0x45c` repair mode (0 and 5 = none), `+0x4b0` activity (0 none, 1 repair, 2 refit, 3 and 4 other), `+0x4b8` activity target, `+0x4ec` detach-ships option, `+0x710` repair cooldown (24).
- Per-tick fleet update `FUN_100ac78e0`; repair-need count `FUN_100ad1250`; whole-fleet repair `FUN_100ad1c60`; detach n ships `FUN_100ad14d0` (weights `max - strength`); port finder `FUN_100ad3a50` (returns none when no ship is damaged) which calls `FUN_100ad7420(fleet, fleet+0x1d8, province id, damaged count, flag)` -> port id = naval base province id; repair-activity tick `FUN_100ad1ca0`.
- Commands (Execute at): `CNavyDetachShipsAndRepairCommand` `0x1008703b0` (`+0x28` ship keys, `+0x34` count, `+0x40` fleet key), `CNavalMoveCommand` `0x10087a8d0` (`+0x28` fleet keys, `+0x34` count, `+0x40` target province id, `+0x44/+0x45` flags), `CNavalMissionMoveCommand` `0x100879030` (mission id at `+0x44`; an invalid id crashes), `CNavyCancelActivityCommand` `0x100875c70`.
- No automatic fuel or supply return exists for ships; `CTaskForce::HasLowSupply` is not implemented for the navy (only `CArmy`).

Raids (see `missile-raids.md` for the full list)
- Raid unit = one air wing; requirement test `FUN_10152bec0`; status cache `FUN_101500340` (dirty byte `+0x132`); launch `FUN_101538f60`; end `FUN_101537ca0(raid, outcome)` (5 = canceled); creation `FUN_10151d780`; setup window refresh `FUN_1014e5ff0`.
- Gamestate: `*(0x10372bf00)`; flag store `*(gamestate+0x220)`; `SetGlobalFlag = FUN_1006b7a90(store, id, value, days)`, id from `FUN_102c02480({char*, len})`; the id is 0 when no script mentions the flag.

Interface (new)
- Find a child by name: button `vfn +0x88`, text box `vfn +0x98`, signature `(container, name, len, 1)`; show/hide = clear/set flag `0x10` at `+0x65` plus `vfn +0x78/+0x80`.

- Country by id `FUN_101277ac0(&id)` indexes a table with `id` and has no bounds check (Confirmed by disassembly and a crash 2026-11-26); validate ids read from memory.
- Raid targets and map icons: see `docs/raid-engine-notes-ui.md` section "Map icons and raid targets" (icon = province, target records, `state` vs `building` targets).

## Added 2026-11-26 (AI missile readings, `missile-ai-research.md`)
- Equipment manager E = `*(country+0xd10)`: production lines = array of pointers at `E+0x58`, count `E+0x64`; line: variant `+0x88`, requested factories (int) `+0xe8`, unit cost x1e5 (int64) `+0x28`, progress (int64) `+0x38`. Stockpile map at `E+0x200` as before.
- `CDeployAirWingCommand` constructor `FUN_100202100` (= `FUN_100201e60`): `(cmd 0xa8 bytes, int *tag, int *exile, base OBJECT, 0, pool, 0, flag, 0)`. Pool: `FUN_1011df0f0(pool)` (0x80 byte buffer), `FUN_1011e1e90(pool, variant, amount)`, byte `pool+0x38 = 1`. Queue: `*(DAT_10372be88)`, vfn `+0x90` returns the queue, `FUN_10284d480(queue, cmd, 0)`. Accepted for AI countries in single player.
- A ship launcher base keeps at most the wings the game gave it; wings are counted from `base_wings(..., include_empty)`; the AI ships carry wings of 4 missiles.
