# Cross-platform plan (decision: option C, 2026-11-18)

> The execution manual with specifications, task lists, test plan and risks is in `cross-platform/README.md`. This file is the overview and the reasoning.

Decision: keep every platform's own native game executable (macOS, Windows, later Linux) and make the ENGINE and the PLUGINS single. The game logic is written once against logical function names; per-platform, per-version "binding" files say where each function and structure lives. The Windows executable of the current Steam version is the reference for the detailed analysis; the others are matched to it. We do not recompile the game and we do not use Wine (rejected: poor performance; recompilation: see `platform-notes.md`).

Goals, in order: (1) one command and one icon for the user, (2) the same plugin code on every platform, (3) a game update costs hours, not weeks, (4) a failure to match disables a plugin instead of crashing the game.

## 1. Inputs and what is known (2026-11-18)

| Item | State |
|---|---|
| macOS executable 1.19.4.2 (rev `2da5`), x86_64, non-PIE (fixed base `0x100000000`) | analysed, 58 hooks working |
| Windows executable 1.19.5.0 (rev `7c6c`), PE32+ x86-64, ASLR (relocations present), no CFG | inspected only: 41 MB code, `.pdata` (all function boundaries), `.reloc`, 110 exports, OpenGL renderer (`OPENGL32.dll`), about 450 imported Win32 functions, strings `air_selection_view`, `mission_toolbar`, `back_from_ship_list` present |
| macOS executable 1.19.5.0 | not available (Steam on the author's Mac still serves 1.19.4.2; the Mac build lags the Windows build) |
| Linux executable | not obtained; Steam can serve it; not in scope until Windows works |
| The Windows copy at `~/Pictures/WindowsGame/...` | a third-party repack (a `.url` of a game-repack site and a `Run Me!.bat` are in the folder). Use it only to study. The reference for anything we publish must be the official Steam depot: `steamcmd +@sSteamCmdForcePlatformType windows +login <account> +app_update 394360 validate` (not yet tried on this machine) |

Facts that favour matching: both builds come from the same source revision family (one patch apart), the renderer is OpenGL on both, many functions reference unique strings, and the game's own data structures (Clausewitz containers) are likely laid out the same on both ABIs.
Facts that complicate it: different compilers (clang libc++ vs MSVC STL), different calling conventions (System V vs Microsoft x64), different vtable layout rules for overloaded virtuals, different `std::string` size (24 vs 32 bytes), one patch of drift between the two binaries.

## 2. Architecture

```
plugin code (portable C++)        uses only the nf API and logical names
        |
 nf API ("engine SDK")            nf::call, nf::hook, nf::read, nf::str, nf::slide, nf::log, nf::console
        |
 binding layer                    logical name -> address/offset for THIS build (files per os+version)
        |
 platform backend                 macOS: patched copy + loader   |   Windows: proxy DLL + inline hooks   |   (Linux: LD_PRELOAD)
        |
 the game (native executable of the platform)
```

### 2.1 Rules for plugin code
- No raw addresses, no vtable offsets, no struct offsets in plugin code: use `nf::fn("ui.fleet_click")` and `nf::off("ship.fleet")`. The binding file supplies the value.
- No `std::string`, no `std::vector` across the game boundary: use `nf::GameString` and `nf::GameVec<T>`, plain structs whose layout the binding selects per ABI (the macOS libc++ string is 24 bytes, MSVC is 32).
- Hooks are declared by logical name and signature: `NF_HOOK("ui.fleet_click", void, (uintptr_t fleet, ...))`. The backend generates the ABI stub (System V pass-through or the Microsoft x64 equivalent; the first four arguments are in registers on Windows, further ones on the stack).
- Calling a game function goes through `nf::call<R(Args...)>(id, args...)`, which applies the right convention.
- A plugin declares which logical names and offsets it needs (`needs` in `plugin.json`). The loader resolves them before enabling the plugin; any unresolved name disables the plugin with a clear message.

### 2.2 Binding file (`bindings/<os>/<version>.json`)
```json
{
  "build": {"os": "windows", "arch": "x86_64", "version": "1.19.5.0", "rev": "7c6c1c59", "id": "<pe timestamp+size+hash>"},
  "functions": {
    "ui.fleet_click": {
      "rva": "0x00a1b2c0",
      "signature": "55 48 89 e5 41 57 ?? ?? ?? ?? 48 8b ?? ??",
      "anchors": [{"string": "select_btn", "path": "xref>enclosing"}],
      "expect_prologue": "..." ,
      "confidence": "confirmed|matched|inferred",
      "evidence": "backtrace in session 2026-11-20 / matcher score 0.93"
    }
  },
  "offsets": {"ship.fleet": {"value": "0x6f0", "check": "ptr_in_heap"}, "airbase.kind": {"value": "0x7c", "check": "range 0..2"}},
  "vtables": {"CShip": {"rva": "0x...", "check": "first_slot_in_text"}},
  "globals": {"gamestate": {"rva": "0x...", "check": "ptr_in_heap"}}
}
```
`rva` is relative to the image base (not an absolute address), so ASLR and non-PIE are handled the same. The resolver tries, in order: the cached `rva` verified against `signature`; a signature scan of the code section (must match exactly once); the string anchor path. A function that resolves only by a weaker method is logged and marked in `mk_status`.

### 2.3 Resolver and self-tests
The resolver runs at load (before any hook is installed) and again after the game state exists. Checks per category: signature uniqueness; prologue sanity; vtable first slot inside the code section; offsets validated with the declared `check` against real objects once they exist (for example a `CAirBase` whose kind is 0..2). Failures disable the affected plugin and are listed by `mk_status`. This generalises the `nf_selftest` introduced in step 2.

## 3. Tools (offline, run by the maintainer, not by users)
1. **`nf-index`**: Ghidra headless export of a binary: function list (from `.pdata` on Windows, the Ghidra analysis on macOS), string references per function, constants per function, call graph, vtables. Output: one TSV/JSON per binary (the existing `re-lab/out` index is the macOS one).
2. **`nf-match`**: matches the functions of a reference binary to a target binary. Features: referenced strings (strongest), distinctive immediates (struct offsets like `0x6f8`, `0x7c`), call-graph neighbours already matched, size and basic block count, imported function usage. Iterative: start from string-unique anchors, propagate through the call graph. Output: candidate mapping with a score and the second best, so ambiguous matches are visible.
3. **`nf-bind`**: turns a reviewed mapping for the functions our plugins need into a binding file, computes signatures (wildcards over displacements and immediates), checks uniqueness, writes `bindings/<os>/<version>.json`.
4. **`nf-verify`** (also available to users as `./doctor`): loads a binding file against the real executable on disk (no game start): signature uniqueness, vtable and global sanity, prologue relocatability. Reports resolved, weak and failed.
Acceptance of the matcher: on the macOS 1.19.4.2 index and the Windows 1.19.5.0 index, at least the functions that carry unique strings must match with a score above a set threshold; for the 58 functions we hook today, report how many match automatically, how many need a human, how many fail.

## 4. Backends
- **macOS** (exists): patched copy of the executable with a jump table, loader dylib. Needs the build step on the user's machine (or a prebuilt patch for the exact executable hash). Binding replaces the hex addresses in `hooks.tsv`.
- **Windows** (new): runtime inline hooks (a small detour engine: relocate the stolen prologue, trampoline, thread-safe patching) loaded by a proxy DLL of a system DLL the game imports and that is not a Windows "known DLL" (to be chosen in the spike: candidates from the import list such as `version.dll`, `winmm.dll`, `xinput1_3.dll`), or by a small launcher that starts the game suspended and injects the DLL. The Steam copy of the game must be started in a way that keeps Steam working (the launcher starts `hoi4.exe` from the game folder). Exception-safe reads (`ReadProcessMemory` on self or SEH), `VirtualProtect` for patching.
- **Linux** (later): `LD_PRELOAD` plus the same inline hook engine as Windows (shared code).
Shared code between Windows and Linux: the inline hook engine. Shared by all: loader logic (activation rules, registry, `mk_status`, self-tests), plugin API, bindings.

## 5. Phases, deliverables, acceptance

**M0: references and rig (1 to 2 days of setup, mostly waiting).**
Get the official Windows depot with steamcmd and record its hash; keep a copy of the macOS 1.19.4.2 executable (Steam may update it). Decide how Windows is tested: a Windows PC, or a Windows VM (an x64 Windows guest on Apple silicon runs through the VM's emulation, slower but enough for a hook smoke test; the game itself is the heavy part). Acceptance: both executables hashed and stored outside the repository; a way to start the Windows game under test is available.

**M1: the nf API and bindings on macOS (no behaviour change).**
Introduce `nf::fn/off/call/hook/GameString`, the binding file format, the resolver, `nf-verify`. Generate the macOS 1.19.4.2 binding from the current `hooks.tsv` and the offsets used in the plugin sources. Port the three plugins to the API (mechanical). Acceptance: `./hoi4nf test` green; a real session with the save loaded behaves as before (the same checks as `verification-log.md`: plugins active, handshake, `mk_status`, doctrine log lines in a short combat if available); no hex address left in plugin sources (a grep check in the tests).

**M2: indexes for both binaries.**
`nf-index` for the macOS executable (reuse the existing Ghidra export) and for the official Windows executable. Acceptance: function counts, string reference tables and vtable lists produced for both, with the `.pdata` boundaries cross-checked against the Ghidra function list for the Windows binary.

**M3: the matcher on the 58 known functions.**
Implement `nf-match`, run reference=macOS 1.19.4.2, target=Windows 1.19.5.0. Acceptance report: for each of the 58 hooked functions and each offset used, matched with high confidence, matched with ambiguity, or not found; list the functions where the Windows build differs in behaviour (a patch changed it). Decide per plugin which parts can come over (for example the interface and the console part first, the naval combat part after review).

**M4: Windows loader spike.**
Minimal DLL: proxy or injected, detour engine, one hook that only logs, `mk_status` equivalent through the log, the playset reader (Windows user directory: `Documents\Paradox Interactive\Hearts of Iron IV`). Acceptance: the Windows game starts with the DLL, the log shows the hook firing with plausible arguments, no crash for ten minutes; Steam stays working.

**M5: first plugin on Windows (`peace-safeguard`).**
Bindings for its 3 functions; console command registration on Windows (the command table hook must be matched like any other function). Acceptance: `mk_pc_status` works in the Windows console.

**M6: `missile-system` on Windows in slices.**
In order: capacity and slots and the carrier protection; the interface (buttons, empty-wing filter, picker, wings count, Back); the combat doctrine, retreat, reload and return to port; the handshake. After each slice a real-game check on Windows. Acceptance per slice: the macOS behaviour reproduced, evidence in the verification log. Slices that cannot be matched are documented and stay disabled on that platform.

**M7: installers and releases.**
macOS: `./install`, desktop icon (`.app` wrapper), `./doctor`, `./uninstall`, prebuilt dylibs. Windows: `install.ps1`, desktop shortcut, prebuilt DLL (cross-compiled on the Mac or built in CI), `doctor`, `uninstall`. Both: read the game version, compare with the list of supported builds, say clearly when unsupported, never modify the game files in place. Acceptance: a clean user account on each OS installs with one command and starts the game from the icon.

**M8: update routine.**
A new game version arrives: run `nf-index` and `nf-verify` for the new binary against the previous binding: report resolved, weak, failed. Matcher fills the gaps; a human reviews; publish the binding (a data file, no code change when everything resolves). Acceptance: dry run on 1.19.4.2 vs 1.19.5.0 for macOS-to-Windows matching measures the procedure.

**M9: Linux (optional).** Same steps as M4 to M6 with the Linux executable, after the Windows path is stable.

## 6. Risks and kill criteria
- The matcher finds fewer than about 60 percent of the 58 functions automatically: fall back to hand analysis of the Windows binary for the rest (as done for macOS); effort rises, plan still holds.
- A core structure differs in layout (for example a container used by the naval code): that plugin part stays macOS-only until re-measured; no crash because the offset check fails.
- The Windows detour engine is unstable on the real game (crashes, anti-tamper): decide before M5 whether to use a launcher-injection model or accept Windows as read-only (console tools only).
- One-patch drift (1.19.4.2 vs 1.19.5.0) hides real changes: use the official macOS 1.19.5.0 when it exists to separate "OS difference" from "version difference".
- Legal: publish bindings and signatures only if derived from official builds; the repack copy is for study only. Do not publish anything extracted from it.

## 7. Open decisions
1. Windows test rig: PC or VM.
2. Official Windows depot via steamcmd: needs your Steam login with 2FA, run by you.
3. Whether to keep the macOS patched-copy backend as is, or move macOS to run-time hooks too (it cannot: code pages cannot be patched at run time under Rosetta on this machine; the patched copy stays).
4. Where bindings live: in this repository (data files) or a separate repository so they can be updated without code releases.

## 8. First actions (when work starts)
M0 (references) then M1 (nf API on macOS). M1 is the only large piece of work that needs no Windows access and it removes the main source of platform risk from plugin code.
