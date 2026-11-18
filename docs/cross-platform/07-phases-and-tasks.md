# Phases, tasks and acceptance

Effort scale (my estimates, not measured): S = a few hours, M = about a day, L = several days, XL = a week or more. Each phase ends with entries in `../verification-log.md`. Do not start a phase before the acceptance of the previous one unless stated.

Dependency map: M0 -> M1 -> (M2 -> M3) -> M4 -> M5 -> M6 -> M7 -> M8; M7's macOS half can start after M1 (it does not need Windows); M9 after M6.

## M0: references and rig (S plus waiting)
Tasks
- [ ] Copy the macOS 1.19.4.2 executable and `libPDXSDK.dylib` to `~/hoi4-refs/macos-1.19.4.2/`, record SHA-256 in `refs.json`.
- [ ] Install `steamcmd`; fetch the official Windows depot for app 394360 into `~/hoi4-refs/windows-<version>/`; record `hoi4_rev.txt`, version string (`launcher-settings.json`), SHA-256 of `hoi4.exe` and `PDXSDK.dll`. If `steamcmd` refuses the platform override, record the exact message; fallback: install the Windows Steam client in a VM and copy the game folder.
- [ ] Compare the official `hoi4.exe` with the repack copy (size, PE timestamp, hash). Note differences: if they differ, the repack is modified and never used for bindings.
- [ ] Choose the Windows test rig (PC or VM), install Steam for Windows there, the game, and copy the engine test build later.
- [ ] Install Ghidra and Java; confirm a headless run works on a small binary.
- [ ] Create `tools/nf/` skeleton, `refs.json`, `indexes/` (git-ignored), `bindings/` (versioned).
Acceptance: `refs.json` lists both executables with hashes; the Windows game starts on the test rig and reaches the main menu without our code.
Files: `refs.json`, `tools/nf/steam_fetch.sh`, `docs/verification-log.md` (entry).

## M1: nf API and bindings on macOS (L to XL)
Tasks
- [ ] Create `core/include/nf/` headers per `01-nf-api-spec.md`; implement the macOS backend (`mach_vm_read_overwrite`, `mk_slide`), a compatibility layer so old macros still compile during migration.
- [ ] Implement the binding loader (JSON parser: a small vendored header such as nlohmann/json single header, MIT) and the resolver library per `03-resolver-and-selftests.md` (static phase, exact and signature methods first; anchors in M3).
- [ ] Write `tools/nf/propose_ids.py`; run it over all plugin sources; hand-name the ids; record in `plugins/<id>/ids.md`. Expected scale: about 60 function addresses, about 100 offsets, about 10 vtables, a handful of globals.
- [ ] Write `bindings/macos/x86_64/1.19.4.2.json` from the current `hooks.tsv`, the offsets in `engine-facts.md` and the sources; fill `prologue`, `size`, `stolen_bytes` from the executable with a script (capstone); generate signatures with `nf-bind`'s signature generator (can be built here first); mark `confidence: confirmed` for everything already exercised in the game (all 58 hooks fired in earlier sessions) and `inferred` otherwise.
- [ ] Migrate `peace-safeguard` first (3 hooks), then `dev-research`, then `missile-system` file by file (`phase10` ... `phase17`).
- [ ] Update `hoi4nf build` to resolve hooks from bindings and run `nf-resolve`; update `install`; keep `hooks.tsv` out.
- [ ] Add the grep test (no `0x1[0-9a-f]{8}` or `mk_slide` in plugin sources) and golden resolver tests.
- [ ] Update `docs/plugin-guide.md`, `docs/plugin-manifest.md` (`needs`), `docs/architecture.md`, skills (`hoi4nf-add-plugin`, `hoi4nf-find-function`).
- [ ] Remove `mk_sdk.h`/`modkit.h` once unused (or keep as a thin compatibility header marked deprecated).
Acceptance (all required)
1. `./hoi4nf test` passes, including the grep test and the golden tests.
2. `nf-verify` on the macOS executable: all ids resolve `exact`; every signature unique.
3. Real game, macOS 1.19.4.2, save loaded, plugins forced: same observations as the 2026-11-17 checks: plugins ACTIVE, `P10 ... capacity 10 -> 4`, handshake line, `mk_status`, the Air Wings by Base screen with the interface additions (open it from the fleet buttons, check filter, picker toolbar, wings count, Back); a naval combat if one can be triggered, with the same `P18/P20` log lines as before.
4. A deliberately broken binding (wrong rva) disables only the affected plugin and the game still starts.
Files touched: `core/**`, `plugins/*/src/*.cc`, `plugins/*/plugin.json`, `bindings/**`, `hoi4nf`, `tools/nf/**`, docs.

## M2: indexes for both binaries (L)
Tasks
- [ ] `nf-index` for the macOS executable: converter from `re-lab/out/hoi4_index6.tsv` and the pseudo-C (strings, constants, calls) to the common tables. If the pseudo-C lacks operand constants, run the Ghidra export script on the existing project.
- [ ] `nf-index` for the Windows executable: `import_pdata.py` to create functions from `.pdata`; auto-analysis (hours, unattended); `export_index.py`.
- [ ] Cross-check: every `.pdata` function exists in the index; compare function counts per size bucket with macOS (expect similar order of magnitude: about 134 thousand on macOS).
- [ ] Spot check 10 strings (`air_selection_view`, `select_btn`, `back_from_ship_list`, `mission_toolbar`, `btn_close`, `air_wing_toolbar`, `permission_wings_count`, `capacity`, `bottom_window`, `back`) in both indexes.
Acceptance: index directories for both builds with `meta.json`; spot checks present; function table sizes recorded in the verification log.

## M3: matcher on the known functions (L)
Tasks
- [ ] Implement `nf-match` per `04-tools.md` (layers 1, 3, 4, 5, bidirectional check).
- [ ] Seeds: the 58 hooked functions plus the helper functions the plugins call (about 25 more: pools, slots, lookup, selection, map mode, flags, country, console copy/insert).
- [ ] Run macOS -> Windows and Windows -> macOS; produce the report: matched, ambiguous, missing.
- [ ] Human review of every ambiguous and a sample of the matched ones (read both pseudo-C versions); fill `review.yaml`.
- [ ] `nf-bind` for the Windows binding (functions only; offsets are M5/M6 work).
- [ ] `nf-verify` static on the Windows executable: signature uniqueness, prologues, `hookable`.
- [ ] Decide per plugin and per slice what is portable (table in the verification log: functions found, functions missing, parts that depend on missing ones).
Acceptance: `bindings/windows/x86_64/<version>.json` exists with every found function (confidence `matched`), a table of not-found functions with a plan for each (manual analysis, or the slice stays macOS-only), report committed. Decision recorded: go or stop for M4 (kill criterion below).

## M4: Windows loader spike (L)
Tasks
- [ ] Core library port: playset reader (`SHGetKnownFolderPath`), log, plugin registry, activation rules, `mk_status` data. Reuse the portable C of `nf_playset.h`.
- [ ] Detour engine (`core/detour/`): decoder integration, trampoline allocation near the module, relocation of stolen bytes, thread-safe install at load; unit tests on small test executables (`core/tests/detour_toy.c`, built for Windows and run on the test rig).
- [ ] Proxy DLL generator (`tools/nf/make_proxy.py`: reads the real DLL's export table from System32 on the rig or a list, produces a `.def` file with forwarders); build the proxy for `xinput1_3.dll`.
- [ ] Engine DLL (`nf.dll`): entry `nf_start()`, resolver static phase on the live image, one log-only hook on a function whose binding is `matched` and that fires at start (choose from the matched list a function called at menu time).
- [ ] Windows screenshot and key driver prototype (optional at this phase).
- [ ] Run on the rig: start from Steam, confirm the proxy is loaded (log line), the hook fires with plausible arguments, the game reaches the menu and loads a save, runs ten minutes without a crash.
Acceptance: log shows resolver results, the hook firing, `plugins: ...` decisions; no crash in a 10 minute session; Steam overlay and the launcher unaffected. Record crash dumps if any.
Fallback decisions: proxy blocked -> option B launcher injection; detour crash -> reduce to a hook on an entry that is known to be safe, diagnose with the decoder output.

## M5: first plugin on Windows (M to L)
Tasks
- [ ] Bind and verify the console table functions (`console.init_table`, `console.table`, record layout constants); implement the Windows `mk_core` using `GameString`.
- [ ] `mk_status` works in the Windows console.
- [ ] `peace-safeguard`: bind its 3 functions; test `mk_pc_status` outside a conference (it should report no active conference) and, if possible, in a conference.
- [ ] Offset checks (Phase B) running on live objects for the offsets this plugin uses.
Acceptance: `mk_status` and `mk_pc_status` typed in the Windows console return the expected text; dynamic self-tests pass; log without NF-E errors.

## M6: `missile-system` on Windows, in slices (XL)
Order and per-slice acceptance:
1. **Capacity and slots, carrier protection** (`phase10`): launcher design capacity matches the macOS numbers for the same design (compare the `P10 launcher design ... capacity` log lines for a set of designs); a carrier keeps its hangar; no crash opening the design screen and the assignment screen.
2. **Missile picker stock marker and wings** (`phase11`, `phase13`): the picker lists variants; the stock marker behaves as on macOS.
3. **Interface** (`phase16`, `phase17`): fleet buttons, empty-wing filter, wings count, Back, picker toolbar. Needs the submod interface files in the playset; use the temporary test copy method used before for the handshake (not part of this plan to produce the submod). Compare screenshots with the macOS ones.
4. **Combat** (`phase12`): doctrine, retreat, reload, return to port in a real battle; same log structure and plausible numbers; the return-to-port command object layout must be re-verified on Windows (the key offsets of the fleet object).
5. **Handshake**: flag set and visible.
Rules: each slice is behind a plugin switch so it can be disabled alone on Windows. A slice that cannot be matched stays disabled on Windows with a note in `mk_status` (`slice interface: unresolved id ui.sel_build`).
Acceptance for M6 overall: the plugin runs on Windows with all slices that resolved; verification log lists each slice with evidence (log lines and screenshots) and each slice left disabled with its reason.

## M7: installers and releases (L)
macOS half (can start after M1):
- [ ] `install`, `doctor`, `uninstall`, `tools/make_app.sh`, prebuilt dylibs and patch descriptor tools, `supported_builds.json`.
- [ ] Test in a clean macOS user account (a second user on this Mac) with the game installed from Steam in that account or sharing the library path.
Windows half (after M5):
- [ ] `install.ps1`, `doctor.ps1`, `uninstall.ps1`, release zip, hash file.
- [ ] Test on a clean Windows install/VM snapshot.
Acceptance: from a clean account, one command installs; macOS icon starts the game with the engine; Windows normal Steam launch has the engine; `mk_status` shows the plugins; uninstall removes everything it added and leaves the game as before (compare file lists before and after).

## M8: update routine (M)
- [ ] Write `09-update-routine.md` steps as scripts: `tools/nf/new_version.sh` runs fetch, index, verify, match, report.
- [ ] Dry run: macOS 1.19.4.2 binding applied to the Windows 1.19.5.0 build and vice versa as a "version drift" exercise; record how many ids survive by signature alone.
Acceptance: a measured time and a list of manual steps for a new version; the procedure doc is accurate (followed once end to end).

## M9: Linux (optional, L)
Same as M4 to M6 with the Linux executable: `LD_PRELOAD` loader, shared detour engine, `libstdc++` string layout in `abi`, bindings, installer script, Proton note (the Windows build under Proton can use the Windows engine: test once).

## Cross-cutting tasks
- [ ] After M1: update skills (`hoi4nf-find-function` to produce binding entries; `hoi4nf-add-plugin` to the `needs` workflow; new skill `hoi4nf-binding-update` for the update routine).
- [ ] Keep `docs/engine-facts.md` as the human-readable twin of the binding offsets: each offset id has a line there.
- [ ] Put the repository under git before M1 (a commit per migrated plugin file).
- [ ] Keep the verification log current at the end of every phase.
