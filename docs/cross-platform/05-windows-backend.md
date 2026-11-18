# Windows backend

Goal: load the engine into the Windows game, install hooks at run time, run the same loader logic as macOS (playset reading, activation rules, plugin registry, resolver, `mk_status`).

## 1. Facts about the Windows executable (inspected 2026-11-18 on the repack copy; verify on the official depot)
PE32+ x86-64, image base `0x140000000`, ASLR on (relocations present), no CFG, DEP, 6 sections (`.text` 41 MB, `.rdata`, `.data`, `.pdata` 1.7 MB, `.rsrc`, `.reloc`), TLS directory present, 110 exports, imports `OPENGL32.dll` (46), `KERNEL32.dll` (203), `USER32.dll` (119), `GDI32`, `SETUPAPI`, `IMM32`, `VERSION.dll` (3), `WINMM.dll` (20), `WS2_32` (1 ordinal), `XINPUT1_3.dll` (2 ordinals), `d3d11`, `dxgi`, `d3d9`, `d3dx9_43`, `D3DCOMPILER_47`, `steam_api64.dll` (16), `PDXSDK.dll` (38), `SHLWAPI`, `SHELL32`, `ole32`, `OLEAUT32`, `ADVAPI32`, `bcrypt`. A separate `PDXSDK.dll` (x64) and `steam_api64.dll` sit next to it. The game folder has `_CommonRedist` (DirectX June 2010 redistributable: provides `xinput1_3.dll`, `d3dx9_43.dll`).
Assumed, to verify on the official build: no anti-debug or integrity check that rejects extra modules; no Steam DRM wrapper that moves code; the executable is the one Steam launches directly.

## 2. How to get code into the process
### Option A (preferred): proxy DLL
Place a DLL named like a system DLL the game imports, in the game folder, so the loader picks it before the system copy (the application directory comes before System32 in the DLL search order for non-KnownDLLs).
- Candidate DLLs from the import list: `xinput1_3.dll` (2 ordinal imports: the smallest to forward), `version.dll` (3 functions), `winmm.dll` (20 functions). Check `HKLM\...\KnownDLLs`: a known DLL ignores the application directory. `xinput1_3.dll` is a good first choice (legacy, redistributed with the game); `version.dll` is a typical second choice.
- The proxy forwards every export of the real DLL (a `.def` file with forwarders to the System32 copy: `EXPORTS name=C:\Windows\System32\xinput1_3.DllGetXxx`, or by ordinal) and, in `DllMain(DLL_PROCESS_ATTACH)`, starts the engine. Do not do heavy work in `DllMain` while holding the loader lock: create a thread or run the hook install from a tiny stage-two entry called through a safe callback (the pattern: record the intent, perform it from the first call of a forwarded export, or from `DllMain` using only `kernel32` calls that are legal there).
- Benefit: the user starts the game normally from Steam or the Paradox launcher; no special launcher. Installing means adding files to the game folder (no original file is modified).
### Option B: launcher with injection
A small `hoi4nf.exe` creates `hoi4.exe` suspended (`CREATE_SUSPENDED`), writes the path of the engine DLL into the process, starts a remote thread at `LoadLibraryW`, resumes. Needed if the proxy approach is blocked. Downsides: must replicate how Steam starts the game (the Steam client must be running; `steam_appid.txt`), shortcuts must point to the launcher, and Steam's playtime tracking differs.
### Option C: `AppInit_DLLs` and registry hooks: rejected (global, fragile, security-sensitive).
Decision at M4: implement A; keep B as the fallback designed in the same loader code (the engine DLL has one entry point `nf_start()`).

## 3. Detour engine (shared with Linux)
Responsibilities: install an inline hook on a function entry, build a trampoline, support removal, thread safety.
- Instruction length decoding: embed a small, permissively licensed decoder (Zydis, MIT, or hde64) for x86-64. Do not reuse capstone (heavy, Python-side at build time).
- Steps for one hook at `target` with `stolen_bytes = N` (N >= 5 for a rel32 jump or 14 for an absolute jump):
  1. Verify the first N bytes are whole instructions; decode them; reject RIP-relative branches that cannot be re-encoded, and instructions that are targets of jumps from inside the stolen region (`hookable` is computed offline by `nf-bind`; the runtime re-checks).
  2. Allocate the trampoline within ±2 GB of `target` (`VirtualAlloc` near the module with `MEM_RESERVE|MEM_COMMIT`, `PAGE_EXECUTE_READWRITE`, trying addresses upward from the image end) so a `rel32` jump suffices; otherwise use a 14-byte absolute jump (`jmp qword ptr [rip+0]`).
  3. Copy and relocate the stolen instructions into the trampoline (RIP-relative operands re-encoded; `call rel32` and `jmp rel32` retargeted), append a jump back to `target + N`.
  4. Write the jump at `target` after `VirtualProtect(PAGE_EXECUTE_READWRITE)`, restore protection, `FlushInstructionCache`.
- Timing: install from the proxy before the game's main runs (single-threaded at that point in the process start), so no other thread is executing the first bytes. For hooks installed later, suspend all other threads of the process around the write (`CreateToolhelp32Snapshot`, `SuspendThread`) and check that no thread's instruction pointer is inside the patched region (move it to the trampoline copy if needed).
- ABI stub: the hook entry saves nothing special; because `NF_HOOK` functions are normal Microsoft x64 functions with the same signature as the target, the detour jumps directly to them; the original is called through the trampoline pointer. Pass-through hooks declare six integer parameters; arguments 5 and 6 are read from the caller's stack (above the shadow space). The trampoline preserves them because the hook calls the original with the same six values; the callee ignores unused ones.
- Hot-path cost: one indirect jump per call; acceptable.

## 4. Playset, user directory, logs
- User directory: `%USERPROFILE%\Documents\Paradox Interactive\Hearts of Iron IV` (resolve with `SHGetKnownFolderPath(FOLDERID_Documents)`; the game may be redirected by OneDrive: use the known folder API, not a hard-coded path). Files: `dlc_load.json`, `mod\*.mod`, same format as macOS (the playset parser is portable C and already unit tested).
- Log: `nf.log` in the game folder next to the DLL (fall back to `%TEMP%` if not writable). Truncated per run by the installer wrapper or by the DLL at attach (configurable).
- Activation rules, registry, `mk_status`: the same C++ code as macOS (core library), compiled for Windows.

## 5. Console commands
`mk_core` on macOS hooks the command table initialiser and clones an existing command record. On Windows the same technique needs: the function that builds the table (bound id `console.init_table`), the table global (`console.table`), the record size and field offsets (`console.record_size`, `console.rec_name`, `console.rec_help`, `console.rec_handler`, `console.rec_flags`), the copy and insert helpers (`console.rec_copy`, `console.table_insert`). Record layouts contain `std::string` fields: on MSVC they are 32 bytes. The binding supplies sizes; the code uses `GameString`. Handler ABI: Microsoft x64 `void *h(uint8_t *out, uint8_t *args)` with the same result object convention (verify layout on the real build).
Fallback if the table layout cannot be matched: a log-based command channel (a text file the engine polls) and an in-game overlay is out of scope.

## 6. Dev tooling on Windows
- Screenshot and key injection (the macOS `ui_driver` equivalent): `PrintWindow` or DXGI desktop duplication for screenshots (the game is OpenGL, so `PrintWindow` may return black; use `BitBlt` from the window DC with `CAPTUREBLT`, or capture the OpenGL framebuffer via `glReadPixels` inside a hook of `SwapBuffers`), `SendInput` for keys (works only for the foreground window).
- A command file protocol identical to the macOS driver (`shot`, `key`, `type`, `enter`, `wait`) so the same test scripts run on both.
- Debugging: x64dbg or WinDbg on the VM; crash dumps: the game writes crash directories to the user directory like on macOS.

## 7. Build of the Windows binaries
- Cross-compile from macOS with `clang --target=x86_64-pc-windows-msvc` and a Windows SDK / CRT headers (xwin) or with `mingw-w64`. Constraint: the game boundary uses `nf::GameString`, never C++ library types, so the standard library choice does not affect the ABI. Plugins use their own C++ runtime statically linked (`-static`), no dependence on the MSVC runtime installed on the user's machine.
- Output: `nf.dll` (the engine and plugins as one DLL, or engine DLL plus plugin DLLs in a `plugins` folder, mirroring macOS), `xinput1_3.dll` (proxy). Code signing: not available; Windows SmartScreen may warn on unsigned downloads; document the unblock steps.
- CI: build in a Windows runner for reproducibility (needs no game).

## 8. Risks specific to Windows
- A proxy DLL name collision with another mod loader (the user already has a modified `xinput1_3.dll`): installer checks and picks the next candidate or reports.
- Antivirus false positives for hooking DLLs: expect some; document; release source and hashes.
- Steam "verify integrity of game files" may remove unknown files: tell users to rerun the installer; `doctor` detects it.
- The game's launcher (Paradox launcher) may check file integrity of mods only, not the game folder: assumed, to verify.
- Multiplayer: the checksum includes game files; our DLL does not change the checksum but changed behaviour desynchronises: single player only, documented.
