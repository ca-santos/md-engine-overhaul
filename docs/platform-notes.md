# Platforms and game updates

Today: macOS x86_64 (Rosetta on Apple silicon), one build. This document is the plan to widen that, not a promise.

## What is platform specific
| Part | macOS (done) | Linux | Windows |
|---|---|---|---|
| Injection | patched copy with an extra load command; `libmodkit.dylib` | `LD_PRELOAD` or a patched copy | proxy DLL (`version.dll` or similar) or a launcher that injects |
| Hook install | detours written into the file copy; slot table at run time (code pages cannot be patched at run time under Rosetta) | run-time inline hooks work | run-time inline hooks work |
| Finding functions | fixed addresses from Ghidra (`hooks.tsv`) | signature scan + string anchors | signature scan + string anchors |
| Object layouts | measured on the macOS build | compiler differs (probably libstdc++ strings and vtables, Itanium ABI): re-verify every offset | MSVC ABI: vtable layout, `std::string`, calling convention (4 register arguments) all differ |
| Calling convention | System V | System V | Microsoft x64 (a six-argument pass-through hook must be rewritten) |
| Memory access helper | `mach_vm_read_overwrite` | `process_vm_readv` or guarded reads with signal handler | `ReadProcessMemory`/SEH guarded reads |
| UI driver | Cocoa screenshots | X11/Wayland | Win32 |

## Portable parts today
`plugin.json`, `hooks.tsv` (names; addresses become signatures), `nf_playset.h` (needs only the user directory path), the plugin tooling (Python), the game logic of the plugins (doctrine, formulas) once the object accessors are abstracted.

## Strategy to survive updates and other systems
1. **String-anchored discovery.** Many functions we hook mention fixed strings (`"back_from_ship_list"`, `"air_selection_view"`, `"mission_toolbar"`, `"btn_close"`). Strings exist on every platform. Find the string in `.rodata`, find the code that references it, walk to the enclosing function. Per hook a recipe: `{anchor string, path to the function, expected prologue}`.
2. **Byte signatures with wildcards** where no string exists (mask out relative displacements and immediates). Store signatures in files per platform and per build (`signatures/<os>/<build>.json`), separate from code, so a community contribution is a data file.
3. **Offset probes.** Before a plugin uses a structure offset, check it in a self test (vtable pointer inside the executable, plausible counts, known invariants). If a check fails, disable only that plugin and say why in the log.
4. **Build matrix.** A table of supported builds per plugin (`game_builds` in `plugin.json`), enforced by the loader.
5. **ABI shims.** A thin layer: `call_game(fn, args...)`, `read_ptr(addr)`, `string_set(textbox, text)`, per platform. Plugin code calls the shim.
6. **Per-platform reverse engineering.** The Windows and Linux executables must be analysed like the macOS one (function index, class layouts, vtables). This is the dominant cost.

## Why not recompilation
Static recompilation (translating the executable to portable C) targets platforms the game does not run on. The game has native builds on all three systems; the problem is only that addresses and layouts differ. Recompiling 134 thousand functions, with C++ exceptions, TLS, jump tables and the graphics layer, costs months, must be redone for each game update, and produces a derivative of the game code. See `re-lab/RECOMPILACAO.md`.

## Linux first
Linux is the most promising second target: same architecture and calling convention as macOS, run-time hooks possible. The unknown is the compiler and standard library of the Linux build (string layout, vtable layout), which can be checked in a day with the string and vtable probes.

## Game updates on the same platform
A new build changes the executable UUID; the loader aborts with a clear message. Until string-anchored discovery exists (roadmap step 2), a new build means re-deriving about 60 addresses; the Ghidra index and the documented anchors make that a one or two day task.
