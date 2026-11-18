# Risks, kill criteria, decisions and untested assumptions

## Risk register
| # | Risk | Likelihood (my guess) | Impact | Mitigation | Kill or fallback criterion |
|---|---|---|---|---|---|
| R1 | The matcher finds too few of the 58 functions | medium | high effort | combine string anchors with hand analysis; prioritise slices; start with GUI and console | if under 40 percent after tuning, do hand analysis of the Windows binary per slice (effort comparable to the macOS work) |
| R2 | Offsets or container layouts differ between ABIs | medium | slice unusable | Phase B checks disable safely; re-measure on live objects | slice stays macOS-only |
| R3 | The detour engine crashes the Windows game | medium | blocks Windows | start with load-time install, decoder tests, `hookable` precheck, hook only entries with simple prologues | if unstable after two designs, Windows is read-only tools only |
| R4 | Proxy DLL blocked (KnownDLLs, other loaders, antivirus) | medium | install friction | several candidate DLLs; launcher injection fallback | document unsupported setups |
| R5 | Steam `steamcmd` cannot fetch the Windows depot on macOS | medium | delays M0 | Windows VM with the Steam client; or the maintainer copies the folder from a Windows PC | none |
| R6 | One-patch drift between macOS 1.19.4.2 and Windows 1.19.5.0 hides real changes | high | wrong matches | match same-OS versions first when macOS 1.19.5.0 exists; confirm in game | none |
| R7 | Binding maintenance cost grows with every patch | high | ongoing | M8 routine, automation, `experimental` status, keep the plugin surface small | none |
| R8 | The prebuilt patch descriptor is a legal problem | unknown | release | from-source mode computes locally; ask before publishing | do not publish prebuilt patches |
| R9 | Antivirus or SmartScreen flags the Windows DLLs | high | adoption | publish source, hashes, unblock instructions | none |
| R10 | Game changes break the Phase B checks silently (an offset still plausible but wrong) | low | wrong behaviour | invariants per plugin (`nf_selftest_dynamic`), confirm in game after updates | disable the plugin |
| R11 | The intermittent load crash (about 1 in 13 on macOS) also appears on Windows or is caused by hooks | unknown | trust | keep investigating; log timing; test the Windows build without any hook as a control | none |
| R12 | Time: this plan is large | high | schedule | phases deliver value alone (M1 alone improves macOS maintainability; M7 macOS half gives the one-command install) | stop after M1 and M7-macOS if Windows is not pursued |

## Kill criteria for starting Windows work
After M3: if fewer than half of the functions of the two chosen first slices (console table and the Air Wings by Base interface functions) have a usable binding, do not start M4; decide between manual analysis and dropping Windows.

## Open decisions (owner: project owner)
1. Windows test rig: PC or VM. Needed before M4.
2. Who runs `steamcmd` (needs the Steam login and 2FA). Needed in M0.
3. Where bindings live: in this repository, or a separate one so they update without code releases. Default: this repository.
4. Whether to ship prebuilt macOS dylibs and a patch descriptor, or only the from-source path (legal and effort).
5. Whether to support Linux (M9) and Proton.
6. Whether to put the repository on a public host and when.
7. License of the engine.

## Assumptions never tested (must be tested before relying on them)
- `steamcmd +@sSteamCmdForcePlatformType windows` downloads the Windows depot of an owned game on macOS.
- The Windows game accepts a proxy `xinput1_3.dll` (or another candidate) in its folder without integrity failures or crashes.
- Detours work in the Windows game without conflicts with the Steam overlay or Paradox launcher.
- The matcher's feature set discriminates well between compilers (clang libc++ vs MSVC).
- The game's own container types have the same layout on both ABIs.
- The Windows console command table has the same record structure as macOS apart from string size.
- Windows `PrintWindow`/`BitBlt` can capture the OpenGL window for evidence.
- Game saves are portable between platforms (not needed by the engine, useful for test data).
- Steam "verify integrity" does not delete added files (if it does, the installer must be re-run).

## Things deliberately out of scope
Recompiling the game, Wine/CrossOver, the submod and Millennium Dawn content (explicit instruction: only the engine), multiplayer, mobile, console. Revisit only by decision.
