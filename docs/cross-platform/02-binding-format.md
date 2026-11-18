# Binding file format

One file per (os, arch, game version): `bindings/<os>/<arch>/<version>.json`. Examples: `bindings/macos/x86_64/1.19.4.2.json`, `bindings/windows/x86_64/1.19.5.0.json`. Plain JSON, human readable, reviewed in pull requests. `schema` = 1.

## Top level
```json
{
  "schema": 1,
  "build": {
    "os": "windows", "arch": "x86_64", "version": "1.19.5.0", "rev": "7c6c1c59503ea8e28335eede4c74383709238197",
    "image": {"size": 56535160, "sha256": "<hash of the executable>", "pe_timestamp": 1793890379, "image_base": "0x140000000"},
    "source": "official steam depot, downloaded 2026-11-20 by steamcmd"
  },
  "functions": { "<id>": { ... } },
  "offsets":   { "<id>": { ... } },
  "vtables":   { "<id>": { ... } },
  "globals":   { "<id>": { ... } },
  "constants": { "<id>": { ... } },
  "abi": { ... }
}
```
macOS: `image.uuid` (Mach-O UUID) replaces `pe_timestamp`; `image_base` is `0x100000000`, non-PIE.

## `functions`
```json
"ui.fleet_click": {
  "rva": "0x00a1b2c0",
  "size": 312,
  "prologue": "55 48 89 e5 41 57",
  "signature": "55 48 89 e5 41 57 41 56 ?? ?? 48 8b 05 ?? ?? ?? ??",
  "anchors": [
    {"kind": "string_xref", "string": "select_btn", "select": "enclosing_function"},
    {"kind": "callee_of", "id": "ui.fleet_entry_setup", "index": 3}
  ],
  "convention": "native",
  "args": "pointer pointer int",
  "returns": "pointer",
  "hookable": true,
  "stolen_bytes": 6,
  "confidence": "confirmed",
  "evidence": "backtrace of a real click, session 2026-11-12; same function matched on windows 1.19.5.0 score 0.94",
  "notes": ""
}
```
Fields:
- `rva`: address minus image base (macOS: minus `0x100000000`). Used first, verified.
- `size`: function size from the index (used by the match checks and the detour engine).
- `prologue`: the first bytes expected at the function entry, used to validate the cached `rva` cheaply and to check relocatability.
- `signature`: hex bytes with `??` wildcards. Must match exactly once in the code section. At least 24 fixed bytes after wildcarding; wildcards cover RIP-relative displacements, call targets, immediates that are addresses and, for stability across patches, immediates that look like struct offsets only if marked `volatile` by `nf-bind`.
- `anchors`: ordered fallbacks. Kinds: `string_xref` (a string in the read-only data, `select`: `enclosing_function` | `first_callee` | `caller_of_unique`), `import_call` (calls a named import such as `OpenGL32!glGenTextures` with a count), `vtable_slot` (`{"vtable": "CShip", "slot": 12}`), `callee_of` / `caller_of` (relation to another resolved id with an index), `constant` (a distinctive immediate set).
- `convention`: `native` (the platform's own: System V on macOS, Microsoft x64 on Windows) or `thiscall_like` (a method; `this` first). Plugins pass `this` explicitly.
- `args` / `returns`: `int`, `pointer`, `double`, `void`, `bool`; documentation for exact-signature hooks and for `nf::call` checks.
- `hookable`: false for functions the detour engine cannot relocate (short, RIP-relative branch in the first bytes, etc.); `nf-verify` computes it.
- `stolen_bytes`: number of whole-instruction bytes to copy (at least the jump size); filled by `nf-bind` with the disassembler of the target platform.
- `confidence`: `confirmed` (seen in the running game on this build), `matched` (matcher score above threshold and human reviewed), `inferred` (matcher only or static reading). Plugins may require `confirmed`; `mk_status` prints the confidence of each id of an active plugin.
- `evidence`: free text, mandatory for `confirmed` and `matched`.

## `offsets`
```json
"airbase.kind": {
  "value": "0x7c", "size": 4, "type": "int32",
  "check": {"kind": "range", "min": 0, "max": 2},
  "object": "CAirBase", "confidence": "confirmed", "evidence": "log P10 lines, kind 0/1/2 values observed"
}
```
Checks (run by the resolver after the game state exists, on live objects): `range`, `ptr_heap`, `ptr_in_image`, `vtable_is` (`{"kind":"vtable_is","vtable":"CShip"}` at offset 0), `fixed_point_range` (x100000 values), `count_range`, `key_resolves` (a `{type,id}` key that the game's key lookup resolves). A failing check disables the plugins that need the offset.

## `vtables`
```json
"CShip": {"rva": "0x03a1c380", "slots": 64, "check": "first_slot_in_code", "confidence": "confirmed"}
```
Itanium layout (macOS): the object's first word points at the first virtual function (as in `*(obj) == vtable + 0`, current code compares to `0x10351a380`). MSVC: the object's first word points at slot 0 too, but the preceding word holds RTTI (`COL`), useful for naming. The binding stores what the object's first word equals.

## `globals`
```json
"state.gamestate": {"rva": "0x04e3bf00", "type": "pointer", "check": "ptr_heap_when_in_game"}
```
Addresses of static variables holding pointers (the game state `DAT_10372bf00`, the UI context `DAT_10372be88`). `ptr_heap_when_in_game`: null in menus, a heap pointer in a game.

## `constants`
Small named integers that differ between builds and are not offsets or addresses: the `NAir::MISSILE_LAUNCHER_CAPACITY` storage address belongs in `globals`, but values like the console command record size, the number of vtable slots we index, bit masks of ship flags go here: `{"console.record_size": {"value": 360}}`.

## `abi`
```json
"abi": {
  "string": {"size": 32, "layout": "msvc_sso16"},
  "convention": "ms_x64",
  "vptr_first": true,
  "int_is_32": true
}
```
Consumed by `nf_abi.h` to select the `GameString` layout and the call stubs. macOS: `{"size": 24, "layout": "libcxx_sso23", "convention": "sysv"}`.

## Naming and stability rules for ids
- Ids are never reused for a different function. Renaming requires a migration note.
- One id per function, one per field, even if a structure is accessed from many places.
- Ids describe what the function does for us, not Ghidra names (`ui.fleet_click`, not `FUN_101e14d60`). The Ghidra name goes in `notes`.
- Class fields use `<class>.<field>` with the class names from `engine-facts.md` (`ship.fleet`, `airbase.kind`, `wing.count`, `wing.base_key`, `combat.side_groups`).

## Versioning
`schema` increases when the format changes; the resolver refuses unknown schemas. A binding file is immutable once published for a release, except for `confidence` upgrades and `evidence` text; changes to addresses create a new file with a new `build.image.sha256`.
One binding can cover several builds only if their `image.sha256` list is declared (`images`: array); otherwise each executable has its own file.

## Validation of the file itself (`nf-verify --lint`)
JSON schema check, unique ids, every `needs` of every plugin present, no duplicate `rva` for different ids unless declared `alias`, signatures unique in the supplied executable, `prologue` equals the bytes at `rva`.
