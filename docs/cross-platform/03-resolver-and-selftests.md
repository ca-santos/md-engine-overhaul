# Resolver and self-tests

## One implementation, two uses
The resolver is a C++ library (`core/resolver/`) with a command line (`nf-resolve`) built from the same source.
- Build time (macOS): `./hoi4nf build` runs `nf-resolve` on the original executable file to produce the hook table that the patcher writes into the copy (addresses are needed at build time because the copy is patched on disk).
- Run time (all platforms): the loader links the library and resolves against the executable image in memory.
- Tests: golden test vectors (`core/tests/resolver/`) run the same inputs through both entry points and compare results; a mismatch fails `./hoi4nf test`.
A Python re-implementation is forbidden: it would drift.

## Inputs
The binding file for the detected build, the executable image (a file on disk or memory), and the list of ids the active plugins need (`needs`).

## Identifying the build
1. Read the image: size, a hash of the headers plus the first and last megabyte of the code section (fast), and the UUID (macOS) or PE timestamp (Windows).
2. Find the binding whose `build.image` matches. If none: report `unsupported build` with what was detected and the nearest known versions, disable every plugin that needs bindings, still load the core (so `mk_status` works), and exit cleanly. Never guess.
3. The full SHA-256 of the executable is computed by the installer, not at every start.

## Algorithm per function id
Input: entry `E` of `functions`, the code section `C`.
1. **Cached RVA.** `A = base + E.rva`. Accept if the bytes at `A` equal `E.prologue` and (when `E.signature` exists) the signature matches at `A`. Result `exact`.
2. **Signature scan.** If step 1 fails and `E.signature` exists: scan `C` for the pattern. Exactly one match: `signature` result (log the delta from the cached rva: a shift suggests a small build change). Zero or more than one: continue.
3. **Anchors**, in order, first success wins:
   - `string_xref`: find the string in read-only data (all occurrences), collect instructions that reference it (RIP-relative `lea`/`mov` on x86-64; on macOS Mach-O the same), map each to its function using the function table (`.pdata` on Windows, a boundary table from the index on macOS), apply `select`. Succeeds only if exactly one function results.
   - `import_call`: find calls through the import thunk of the named import inside functions of the expected size range.
   - `vtable_slot`: read slot `n` of a resolved vtable.
   - `callee_of` / `caller_of`: use a resolved id as the starting point and pick the n-th call target (ordered by address) or the unique caller.
   - `constant`: functions containing all listed immediates and nothing else matching.
4. **Validate the candidate**: prologue sanity (whole instructions, first instruction not a branch target of another function), `size` within 25 percent of `E.size` unless the file marks the function `size_volatile`, relocatability of `stolen_bytes` bytes.
5. **Result** `{id, address, method, confidence_in_run}`; `method` is `exact`, `signature`, `anchor:<kind>`. Anything other than `exact` is logged as a warning and listed by `mk_status`.
6. **Failure**: `unresolved(id, reason)`.

Performance target: all ids of all plugins in under 1 second for a 56 MB executable (a single pass building a hash of 8-byte windows for the signatures, or a Boyer-Moore-Horspool with the longest fixed run per signature).

## Offsets, vtables, globals
- Offsets are literals from the file; their validity is checked later on live objects (below).
- Vtables: `rva` verified by `first_slot_in_code` (the first slot points into the code section) and, on Windows, by the RTTI complete object locator when present.
- Globals: `rva` verified by being inside the data section; the value check runs when the game state exists.

## Two phases
- **Phase A (static, at load, before hooks):** function ids, vtable and global addresses, signature uniqueness, `stolen_bytes`. If a required id fails, the plugin is disabled and its hooks are not installed.
- **Phase B (dynamic, once the game state exists):** offset `check`s on live objects. Trigger: the first tick of the main-thread idle hook after a game is loaded (`state.gamestate` non-null and `state.player_country > 0`), repeated when a new game is loaded. A failing check disables the plugin's behaviour at run time: hooks remain installed but call the original (the stub consults a per-plugin `enabled` flag), a log line and `mk_status` explain the reason.

## Self-test hooks for plugins
- `nf_selftest_static(msg, cap)`: Phase A, as `nf_selftest` today.
- `nf_selftest_dynamic(msg, cap)`: Phase B, may read live game objects; plugin-specific invariants (for example "ship `launcher` flag consistent with base kind for 20 ships").
Each returns 0 for ok. Failing self-tests disable the plugin (a single plugin; the core and other plugins continue).

## Reporting
`mk_status` shows per plugin: ACTIVE/inactive/DISABLED, reason, number of ids resolved by method (`exact`/`signature`/`anchor`), the weakest confidence among its ids. A line in the log for every non-exact resolution. `./doctor` prints the same without starting the game (static phase only).

## Error taxonomy (log prefixes)
`NF-E001 unsupported build`, `NF-E010 id unresolved: <id> (<reason>)`, `NF-E011 signature ambiguous: <id> (<n> matches)`, `NF-E012 prologue mismatch`, `NF-E020 offset check failed: <id> (<detail>)`, `NF-E030 plugin disabled by self-test`, `NF-W001 resolved by signature, rva moved by <delta>`, `NF-W002 resolved by anchor`. Documented in `../operations.md` when implemented.
