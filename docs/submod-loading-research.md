# How the game finds mod folders, and where a native plugin could add `md-expansion/addon/<id>/`

Status: read-only research (Ghidra on the analysed project in `re-lab/`, no game run, no file changed in `md-expansion/`, `~/Documents` or the playset). Binary: Hearts of Iron IV, macOS x86_64, UUID `C9EFC934-BD4F-38E6-A3B7-366D79A1BD67`.

Question: can a native plugin make the game read `md-expansion/addon/<id>/` (its own `common/`, `interface/`, `localisation/`, `gfx/`) without a playset entry and without copying files into the mod root?

## Chain found (Confirmed by decompile unless marked)

| Step | Function | What it does (evidence) |
|---|---|---|
| entry | `100008c80` (entry) -> `1007f0910` | startup; string `-editor` / `--editor` (Confirmed, string refs) |
| user dir | `1026ab010` | reads `userdir.txt`, `PdxEditor` strings; calls the playset reader (Confirmed, caller list) |
| playset | `102668a30` | opens `dlc_load.json`, reads `enabled_mods` and `disabled_dlcs` into lists (Confirmed, decompile) |
| dlc scan | `102668eb0` | lists `*.dlc` files under the user dir, parses each (Confirmed, decompile) |
| mod scan | `102669410` | lists every `*.mod` under the user `mod/` folder (`.mod` suffix string, Confirmed) |
| validity | `1026697e0` | checks `dlc_signature`; flag byte at object+0xb8 (Confirmed, partial) |
| descriptor keys | `1026172c0` | large keyword table that includes `path`, `dependencies`, `supported_version`, `remote_file_id` (Confirmed: string refs; the same function also holds the `.gui` keyword table, so it is an initializer, not the mod parser) |
| resource roots | `102833510` -> `1028332f0` -> `102832ee0` | registers a relative folder (`common/units`, `common/units/equipment`, `common/defines`, `interface`, ...) with a callback; 53 callers (Confirmed, caller list) |
| reload callback | `10063d830` | registers `common/defines`, `common/units/equipment`, `common/units`, `interface` with `CDefines__OnDirChanged_Reload` and others (Confirmed, decompile) |

Strings with references: `mod/` (`1007b3fc0`, `1007b2670`), `common/units` (`10063d830`), `replace_path` (`1026172c0`), `enabled_mods` (`102668a30`), `dlc_load.json` (`102668a30`). `descriptor.mod` has no direct reference (Confirmed: `FindStringRefs`), so the name is probably built at run time or stored in a shared table (Inferred).

## Interpretation (Inferred)

1. The launcher-independent part of the mod list is built in `102668a30`: the playset names from `dlc_load.json` select which `.mod` files from `mod/` are used. Each `.mod` gives a `path=` root.
2. Resource lookups (`102833510` and its 53 callers) work on relative paths and search the enabled roots. A file is found in the first root that has it.
3. So an extra root added to the same list after step 1 would be searched like any enabled mod. That is the add-on behaviour asked for, without touching the playset file or `Documents/`.

Not found yet: the object that stores the root list (the `.mod` entries), its layout, and the resolver function that turns `common/units/x.txt` into a file path (candidates: `102832ee0`, the function behind `102833510`). Without them the exact insertion point is not known.

## Hook candidates

| Candidate | Where | Pros | Risks |
|---|---|---|---|
| H1 `102669410` (mod scan), wrap: call original, then append an entry for `md-expansion/addon/<id>/` | after the original returns | one call per start; the entry is built with the same code as real mods | must confirm no lock is held by the caller (hook-safety rule: never call an original while holding a lock); entry layout unknown |
| H2 `102668a30` (playset read), wrap: call original, then add the add-on to the enabled list | after the original returns | the enabled list is the place that decides activation | same layout risk; list object shape not decoded |
| H3 `102832ee0` (resolver), wrap: if the path is not found under the usual roots, try `md-expansion/addon/<id>/` | per file lookup | no need to know the root list | called very often (53 callers of the registration); performance and re-entrancy risk; a miss path must be cheap |
| not chosen: `102833510` | registration | a single place | 53 callers, and it runs before the mod list exists in some paths |

## Hook-safety risks (see `hoi4nf-hook-safety`)

- Re-entrancy: H1/H2 run during start-up; H3 runs during resource lookups that may be under a lock. Calling the original from inside a lock deadlocks.
- Thread: lookups may come from worker threads; any state the hook writes must be read-only after start.
- Layout: the entry struct and list objects are not decoded. A wrong offset corrupts the mod list and can crash at load.
- Build change: a new Hearts of Iron IV build moves all of this; the binding must be re-checked (`hoi4nf-binding-update`).

## Verdict

Feasible in principle (Inferred), not proven. The chain and the insertion points exist. What is missing is the layout of the root list and the resolver, which needs a read-only pass (decompile `102832ee0` and the code that fills the `.mod` entries after `102669410`) and then one logging-only probe that prints the list of roots at start-up (one batched run, owner informed).

Smallest next step: decompile `102832ee0`, `102669410` (the part after the `.mod` read) and the consumer of the enabled list; write the struct offsets in this file as Confirmed or Inferred; then write one probe that logs the root list once at start-up, with the add-on path included as a dry run (no effect on the game).

Scratch outputs of the Ghidra runs are in the system temp folder (not in this repository).

## Second pass (Track A2, read-only, 2026-11-28)

Decompiled (Confirmed): `102832ee0` is NOT the resolver. It creates an FSEvents stream on the registered folders (hot reload of files), so it is a file watcher. H3 as written in the first pass is therefore wrong.

- `102669410` (mod scan): lists `*.mod` in the user folder (`FUN_102c5fb30(dir, ".mod")`), then for each file calls `10266a560(this, path)`. It first clears the list at `this+0xa0`.
- `10266a560` (add mod by path, Confirmed): reads the `.mod` file at the given path, validates it (`1026667a0`), builds the mod object (`1026703d0`) and appends it to `this+0xa0` (`102673240`). It takes ANY path, so a `.mod` outside the user folder can be added through it.
- `10266e280` (second caller, Confirmed by strings): installs a Workshop item. It calls `10266a560` with `ugc_<id>.mod` and then registers the item in a map at `this+0x14` (`1026719f0`, keyed by the id).
- `102668a30` (playset read, Confirmed): stores the `enabled_mods` strings in the vector at `this+0x58` and `disabled_dlcs` at `this+0x40`. The `enabled_mods` values are paths relative to the user folder (`mod/ugc_123.mod`).

Interpretation (Inferred): a mod is enabled when its `mod/<file>.mod` string is in the enabled vector. Adding an entry through `10266a560` alone would load the object but probably leave it disabled. The enabled check, the map key at `this+0x14` and the object layout are not decoded yet.

Open before a probe: (1) decode the enabled check (the consumer of `this+0x58` and of `this+0xa0`); (2) decode the map `this+0x14` key; (3) decide whether adding a string to the enabled vector is safe (vector growth, hook-safety rule 1). Until then the probe would only show the object being added, not the files being read.

## Third pass (Track A3, read-only, 2026-11-28): the enabled check

Confirmed by decompilation (Ghidra, re-lab scripts DecompAt, CallersByAddr, FindStringRefs, DispSearch):

- Startup chain: `1007f0910` -> `1026ab010` -> `102668a30` (playset read). `102668a30` calls `102668eb0`, then the mod scan `102669410`, then reads `dlc_load.json` (`enabled_mods` into the vector at `this+0x58`, `disabled_dlcs` into `this+0x40`). The string `enabled_mods` is used only by `102668a30`.
- Mod scan `102669410`: lists `*.mod` in the user folder, builds the path `<userdir>/<file>.mod` and calls `10266a560` for each. `10266a560` validates the descriptor (`1026667a0`), builds the mod object (`1026703d0`: a 24-byte string, then the descriptor part via `102670490`) and appends it to the list at `this+0xa0` (`102673240`). It does NOT check enabled state.
- Enabled check `10266afa0` (Confirmed by the loop shape; field names Inferred): for each mod node of the list at `this+0xa0` it scans the `enabled_mods` vector at `this+0x58` (stride 0x18 strings). Each enabled string is split (`1026afa20` and helpers) and the last component is compared with a string stored in the mod node (the SSO flag byte at node+0x70, size at node+0x78, pointer at node+0x80). A match marks the mod enabled. The function fills a new vector that is the result (the enabled mods).
- `10266b460` and `102667380` read the same two vectors (`+0xa0` and `+0x58`); not decoded in detail.
- `1007b3fc0` (the `mod/` string user) is a game-state function for another purpose (save or session data), not the playset check.

Not decoded (Unknown): which descriptor field is stored in the node string at node+0x70 (the file name, the `path=`, or the descriptor name); the split rule of `1026afa20`; the layout of the list node beyond these offsets; the key format of the map at `this+0x14`.

Verdict for a write probe: NOT SAFE YET (hook-safety rules 1 and 2). Adding a `mod/<file>.mod` entry to the `this+0x58` vector means building std::string entries with the game's allocator (`PTR_Alloc_1034998d8`) inside the playset read, and the match key (node+0x70) is not decoded, so an added entry could be silently ignored or could corrupt the vector. No probe was built and no game run was made in this pass.

Smallest next step that does not write anything: one read-only probe that wraps `10266afa0` (or `10266a560`) and logs, for every list node, the SSO flag, size and text at node+0x70, plus every `enabled_mods` string. One run then fixes the key format. Only after that is a write probe reasonable (second authorised run).

## Read-only probe (Track A4, 2026-11-29): built and installed, NOT run

Status: the probe plugin `plugins/submod-loader/` (manual activation, `NF_ACTIVATE=submod-loader`) is built (`./hoi4nf build`) and installed (`./hoi4nf install`, 8 plugins, 6 forced). It writes nothing: four observers call the original unchanged and log with tags SL1..SL5. The run was NOT made: a `hoi4` process from `build/game/hoi4_mod.app` (PID 94463, started 18:08, `-continuelastsave`) was already running, and `build/game/modkit/modkit.log` did not exist. The fork did not close that process (it may be the owner's session) and did not start a second instance over it. Next: the owner closes that game, or confirms it can be closed; then one run with `NF_ACTIVATE=submod-loader ./hoi4nf run --yes -- -continuelastsave`.

Hooks (`plugins/submod-loader/hooks.tsv`): `sl_enabled_check` 0x10266afa0, `sl_enabled_load` 0x102668a30, `sl_mod_add` 0x10266a560 (an extra observer, the mod-scan step that builds the list nodes), `sl_install` 0x10266e280 (Workshop install, logs only if called).

Decoded from the decompile (Ghidra `DecompAt`, Confirmed for the offsets, Inferred for the meaning):
- `10266afa0(out, self)`: for each node of the list at `self+0xa0` (tree, leftmost first, sentinel `self+0xa8`), it scans the `enabled_mods` vector and compares the node's text with a derived string. Confirmed: node text is read from `node+0x70` (flag byte; bit 0 clear = SSO with size `byte>>1` and text at `node+0x71`; bit 0 set = size at `node+0x78`, pointer at `node+0x80`).
- Confirmed: the derived string is built from an `enabled_mods` entry by `1026afa20` (a split), then a constant string (address `0x103264b63`, content not read yet) is appended, then the last part; the comparison is an exact byte match.
- Confirmed: the `enabled_mods` vector has data pointer at `self+0x58`, count `uint` at `self+0x64`, stride 0x18 (std::string, SSO flag in bit 0 of byte 0).
- Inferred: `node+0x70` is the descriptor name or file stem of the mod (not decided by the decompile; the probe's SL2 line answers it).
- Not decoded: the constant at `0x103264b63`, the split rule of `1026afa20`, the key format of the map at `this+0x14` (not seen: `10266e280` is only called on a Workshop install, and its first argument is not the same object as `this`).

Verdict for a write probe: still not safe until the SL2/SL3 lines of one run show the key format (the text of `node+0x70` for `ugc_2804006894`-style and name-style entries, and the `enabled_mods` entries they must match).

## Write probe (Track A5, 2026-11-29): run once, NOT successful

Code: `plugins/submod-loader/dev/write_probe.inc` (switch `NF_SL_WRITE=1`, scratch folder `NF_SL_SCRATCH`; default OFF). The probe calls the game's own add-mod function (`10266a560`, through `mkhook_orig_sl_mod_add`) once after the playset read, with an absolute path to a `.mod` file in the scratchpad (outside `~/Documents`, outside the `md-expansion/` root), and logs the mod list before and after. The probe writes no file and does not touch the enabled vector.

Run (one): `NF_ACTIVATE=submod-loader NF_SL_WRITE=1 NF_SL_SCRATCH=<scratchpad>/submod_probe ./hoi4nf run --yes -- -continuelastsave`. Plugin ACTIVE, 4 hooks loaded (Confirmed, modkit.log 19:35:56).

Result (Confirmed, modkit.log 19:36:01):
- `SLW write probe: add "<scratchpad>/submod_probe/addon_probe.mod"` logged, then the list before and after the call: the same six nodes (`ugc_2966389264`, `md_expansion`, `ugc_3562097190`, `ugc_2804006894`, `ugc_2777392649`, `total_war_2030`). No node was added.
- No `SL4` line for the scratch path, and no error line in modkit.log about the file.
- The playset read showed the same five enabled entries as the read-only run.

Interpretation (Inferred, not tested): `10266a560` did not accept the absolute path. The scan passes relative `mod/<file>.mod` strings, so the function probably joins the path to the user folder; then the absolute path became an invalid file and was dropped without a message. Not confirmed: a relative path (`mod/...`) would need a file in `~/Documents`, which this probe must not create.

Also fixed in the probe (Confirmed by the layout: left +0x0, right +0x8, parent +0x10): the in-order successor climbed the wrong side, so the read-only dump showed one node instead of six. The read-only dump of the playset (SL3) is unchanged.

Verdict: the in-memory add with an outside path does NOT work as tried. Enabled-check result not reached: no node was added. Next step (needs a new decision from the owner): either test the relative form with a file created in the user folder (writes to `~/Documents`, the owner must allow it), or decode the path join inside `10266a560` (read-only) to see whether an absolute path is ever accepted.

## Path join (A6, read-only, no game run)
Evidence from the decompilation (re-lab outputs in `re-lab/out/a6/`). Ghidra addresses, one per line.

- Confirmed: `10266a560(this, path)` joins nothing. It copies the string (`FUN_102c5ee20`), wraps it in a reader (`FUN_102c02db0` -> `FUN_102c00c50`) and opens it through `FUN_102c60480` -> `FUN_102c60220` (CVirtualFile) with flag 1. The string is passed as given.
- Confirmed: the virtual file open path ends in `FUN_102c7d910`, which uses the PhysFS API (`PTR_PhysFS_*` globals, a recursive mutex, `FUN_102c7f4e0` init). A PhysFS open takes a virtual path relative to the mounted search path, not an OS path.
- Confirmed: failure message `Could not open file: <path>, error: ...` in `FUN_102c60300` (log text, used when `FUN_102c56720` returns -1).
- Confirmed: scan `102669410` builds `<base> + <separator 0x103264b63> + <file>.mod` (`std::string::append`) and calls `10266a560` for each `.mod` found by `FUN_102c5fb30(dir, ".mod")`. The base is the string at `this+0x28`/`this+0x38`, set from the user folder. Runtime log (read-only run): the scan passes `mod/<file>.mod`, so the base is the relative folder `mod`.
- Confirmed: install `10266e280` formats `"%s/ugc_%llu.mod"` (line 301 of the decompile) and calls `10266a560` (line 483) with that string. Same pattern: relative to the mounted base.
- Inferred: an absolute OS path such as `/Volumes/.../md-expansion/addon/...mod` is not an OS path for PhysFS. PhysFS treats a leading `/` as a virtual root, so the path resolves to a non-existent `Volumes/...` entry and the open fails. This matches the write probe, where the add with the scratchpad absolute path changed nothing. Not tested with a file in the user folder.
- Inferred: a `.mod` outside the mounted folders cannot be read through `10266a560`. A `.mod` inside the mounted user folder can.

Verdict (Inferred, needs a test): the add function reads through PhysFS, so the path must be relative to a mounted root. The addon folder can be used only if it is mounted in PhysFS first (a PhysFS mount of `md-expansion/addon/<id>` under a virtual name such as `mod/addon_md_new_companies`), or if a `.mod` file in the user folder points to it. A mount is the option without writing in `~/Documents`, but it changes the virtual file system of the game and must be tested with one run. The PhysFS mount function was not decoded here; next step: find the call that adds a directory to the search path (search for `PHYSFS_mount` callers in `FUN_102c7f*`).

## Mount (A7, read-only, no game run)
Source: decompiled export `re-lab/out/src/anon/102c.c` (addresses from the function index). Evidence per line.

- Confirmed: core mount `FUN_102c7ad00(0, dir, mountpoint, append)` (line 87177). Mount point defaults to `"/"` when NULL. It checks a list of mounts by the `dir` string (a duplicate dir returns 1 without a second mount), creates a mount object with `FUN_102c7a0c0(dir, mountpoint, ..)` and links it at the head (`append == 0`) or the tail (`append != 0`) of the game's own list. It takes the recursive mutex (`PhysFS` singleton `PTR_PhysFS_10349cf40`) unless flag bit `[0xda] & 1` is set.
- Confirmed: wrappers `FUN_102c7b0e0(dir, mountpoint, append)` (line 87382) and `FUN_102c7b110(dir, append)` (mount point `"/"`). The failure text `Failed to mount '%s' on '%s': %d (%s)` is in `FUN_102c65160` (line 69263).
- Confirmed: the mount takes a native path (the first argument of PhysFS mount is an OS path); the open path of `10266a560` is virtual. These are different calls, so the earlier "absolute path does not work" result applies to the mod-add function, not to the mount. (Inferred from the PhysFS API; the call itself is not tested.)
- Confirmed callers of the wrapper: `FUN_102c64870` (68781), `FUN_102c64b80` (68945), `FUN_102c65a70` (69721), loop in `FUN_102c64c40`-area (69233, roots of a list), `FUN_102c65160` (69273). Only caller of `FUN_102c65160` is `1026.c:33511`, the Workshop install path (mount name built from the item).
- Confirmed: `FUN_102c7b750(param_1, param_2, list, param_4, ..)` (line 87681) mounts `lVar2` with append 0 and `lVar3` with append 1, then, when `param_4 != 0`, mounts every entry of a list from `FUN_102c91020(FUN_102c7f590)` with append 1. No direct caller in the export (called through a pointer or not decompiled).
- Confirmed: `FUN_102c7be60` (line 87997) mounts a file by name when the name ends with an extension it checks (`FUN_102c80ae0`), `dir + "/" + name`, append from `param_1+2`. No direct caller in the export.
- Not decoded: which code mounts each enabled `mod/<file>.mod` folder at start. The candidate is `FUN_102c7b750` or the callers of `FUN_102c7be60`; the probe below answers it.
- Not decoded: whether the mount point may be any string (no check seen in `FUN_102c7ad00`; Inferred yes).

Verdict (Inferred until tested): an add-on folder can be mounted at startup with `FUN_102c7ad00(0, "<absolute md-expansion/addon/md-new-companies>", "/", append)`. Mount point `"/"` is required, because the game looks for `common/units/...` from the root. `append = 0` (head) lets the add-on override base files, which breaks the `keep_base` rule; `append = 1` (tail) keeps base files first, so the add-on only adds new paths (`New_land_units.txt`, `Extra_companies.txt`, icons) and the copy of `infantry.txt` would be shadowed by the base. The owner must choose.

Hook safety (Inferred): calling the mount from our own hook is safe only outside any game VFS call and never while the recursive mutex is held by us. A candidate hook point is a wrapper around `FUN_102c7b750` (call the original, then mount the add-on).

Smallest next step: one WRITE probe under `plugins/submod-loader/dev/` (switch `NF_SL_MOUNT=1`) that wraps `FUN_102c7b750`, calls the original, then calls `FUN_102c7ad00(0, <abs addon path>, "/", 1)` once, and logs the return value and the list of mounts before and after. Success = return 1 and a later log line showing a unit key from `Extra_companies.txt` loaded (or a missing-key error gone). Needs the owner's authorisation for one run.

## Mount probe (A8, one in-game run, 2026-11-29 20:48-20:50)
Code: `plugins/submod-loader/dev/mount_probe.inc` (switch `NF_SL_MOUNT=1`, folder `NF_SL_MOUNT_DIR`, default OFF), called once from the `sl_enabled_load` observer after the original returns. `hooks.tsv` unchanged (no build), install only.
- Deviation from the plan (Inferred reason): the plan wrapped `FUN_102c7b750`, but the export shows no direct caller, so the hook may never fire at start. The trigger used is `sl_enabled_load` (Confirmed to fire at start: SL1 line at 20:49:04).
- Confirmed: the call is `FUN_102c7b0e0(dir, "/", 1)` (the wrapper of `FUN_102c7ad00`); return value 1 (log line `SLM mount ... -> return 1`), i.e. success by the return value.
- Confirmed: before the mount, `md-expansion/addon/md-new-companies/common/units/New_land_units.txt` exists on disk (`SLM disk check ... present`).
- Not confirmed: that the game opened or used the mounted file. `modkit.log` has no line about it after the mount. The game's `logs/error.log` has no line naming `New_land_units`, `Extra_companies` or a new unit key; the 6 error lines are base errors (`width`, `context_type`, autosave factories), not addon errors. An absent error is not proof of a load (Inferred).
- Not logged: the mount list before/after (the layout of the mount list is not decoded).
- Hook-safety caveat (Inferred): the caller of the playset reader may hold a game lock; the probe runs inside that call stack. The run did not deadlock (the game ran to the save and closed with SIGTERM).
- Game: closed with SIGTERM after 5 s. No SIGKILL. Nothing written to `md-expansion/`, the playset, `~/Documents` (only read: the game logs), or `submods/`.
Verdict: the mount call works with the addon folder (return 1). Whether the units from the addon are used is still not shown. Next step (needs owner's authorisation for one run): a check that uses a unit key only the addon defines, for example `logistics_company` lookup, or a save that references an addon unit, and read the game's error.log for "unknown sub-unit" or "missing" errors on those keys.

## Unit lookup probe (2026-11-29, one run, verdict: inconclusive)
Build: `plugins/submod-loader/dev/lookup_probe.inc` (switch `NF_SL_LOOKUP=1`, default OFF). It calls the game's localisation formatter `loc_lookup` (`0x10281c840`, same call as `missile-system/src/mk_strike.h`) from the shared idle tick, about 300 ticks after start, for four keys. Run: `NF_ACTIVATE=submod-loader NF_SL_MOUNT=1 NF_SL_MOUNT_DIR=<addon> NF_SL_LOOKUP=1`.
- Confirmed (log 20:54:09 to 20:55:50): plugin ACTIVE, 4 hooks; shared 7 hooks; install 144 hooks; mount call returned 1 (`SLM mount ... append=1 -> return 1`), with `New_land_units.txt` present before the mount.
- Confirmed: all four keys came back unchanged (`fuel_tanker_company`, `ammunition_company`, `Military_Police_Bat`, `zz_sl_missing_key`).
- Confirmed: `Military_Police_Bat` has no localisation text in the base mod (`grep -rn` over `localisation/` of the workshop copy finds nothing). So the control was invalid: it cannot tell a working lookup from a broken one.
- Not known: whether the add-on's `Extra_companies_l_english.yml` was loaded, or whether `loc_lookup` works at all from this probe (no key with known text was used).
- Not shown: that the sub-unit `fuel_tanker_company` is loaded. No sub-unit lookup by key is known in this project (the search of `docs/` and `plugins/` found none; `re-lab/out/hoi4_index.tsv` lists 54 sub-unit functions, none matched by name yet).
- `error.log`: no line mentions `fuel_tanker`, `ammunition_company` or `Extra_companies` (Confirmed, nothing found).
- Next run needs: a control key with known text (for example `STATE_772`, Maryland, per `mk_strike.h`), and a sub-unit lookup by key, which is not decoded yet. Needs the owner's authorisation for another run.
- Game state: closed with SIGTERM (exit within 60 s). No SIGKILL. Nothing written to `md-expansion/`, the playset, `~/Documents` or `submods/`.

## Root injection (A10, read-only analysis, 2026-11-29, NO game run, NO code change)
Source: decompiled export `re-lab/out/src/anon/` (files 1006.c, 1026.c, 1028.c, 102c.c). Evidence per line.

- Confirmed: `FUN_102833510` (1028.c:31814) and `FUN_1028332f0` (1028.c:31720) create a watch object (0xC0 bytes, counter `DAT_10370dbc8`) per relative folder with a reload callback. They serve hot reload (`CDefines__OnDirChanged_Reload`), not the lookup. Registration sites are in `FUN_10063d830` (1006.c:31960-32030): `common/defines`, `common/units/equipment`, `common/units`, `interface`.
- Confirmed: `FUN_102832ee0` (1028.c:31543) is the folder observer that uses CoreFoundation arrays; it does not resolve paths.
- Confirmed: the mod object built by `FUN_10266a560` is a `CDLCDescriptor` (vtable `1036ab0f0`) with the `.mod` name at `+0x00` and the parsed descriptor from `+0x18` (`FUN_1026703d0`, `FUN_102670490`, 1026.c:34694, 1026.c:34736). It is appended to the list at `this+0xa0` (`FUN_102673240`).
- Confirmed: `FUN_10266afa0` (1026.c:31385) walks the list at `this+0xa0` and, for each node, builds `entry_text + 0x103264b63 + node_text` and compares it with the `enabled_mods` entries at `this+0x58`. On a match it calls a virtual method (`vtbl+0x18`) on a list object. The function that receives that call is NOT identified yet, so whether this step adds the mod root to the lookup is Inferred, not Confirmed.
- Confirmed: `FUN_102c7b750` (102c.c:87681) mounts `FUN_102c798f0(...)` with append 0 and `FUN_102c79ac0()` with append 1 (base and user roots, `FUN_102c79ac0` sets up the PhysFS singleton state). The optional list it mounts with append 1 comes from `FUN_102c91020`, which enumerates mounted volumes through IOKit and `getmntinfo` (102c.c:105196), NOT the enabled mods. So enabled mods are not mounted through this path.
- Consequence (Inferred from the two lines above): the earlier mount probe mounted the addon into PhysFS, but the game's content lookup for `common/*` and `interface` does not read PhysFS for mods. That matches the sentinel result (no parse error logged for any of the four folders).
- Not decoded: the consumer of the `vtbl+0x18` call made by `FUN_10266afa0`; the resolver that maps `common/units/x.txt` to a file (the lookup that the 53 callers of `FUN_102833510` feed); the layout of the object that stores the active roots.
- Verdict: not solved. A root injection needs (1) the consumer of the `vtbl+0x18` call, to learn the root object layout, and (2) a read-only probe that logs that object's root strings before the first `common/units` read. Only then is an in-memory injection of the addon root (copy of an existing `md_expansion` root, changing the path) worth a batched run.
- Not run: the game (no sentinel was created, no game process started by this step).

## Virtual receiver (A11, read-only, 2026-11-29)
- Source: `re-lab/out/src/anon/1026.c:31385` (`FUN_10266afa0`), body 31385..31600.
- Confirmed: `param_1[2] = PTR_Alloc_1034998d8` (line 31390). The out-vector is an allocator-backed container. The `vtbl+0x18` calls (31446, 31555, 31651) receive a buffer and free it: they are `deallocate`-style calls on the container's allocator, not root registration.
- Confirmed: the receiver variables `local_38` (31413) and `local_78` (31406) are never assigned on the paths that call `vtbl+0x18`. The decompile is not reliable here; the receiver cannot be read from this file.
- Confirmed: the only caller in the report path is `1007.c:143792`, which prints `HasMods: true/false` from the result. So `FUN_10266afa0` builds the list of enabled mods for a report, not a root table used by resource lookup.
- Inferred: the real root table is not in `FUN_10266afa0`. The enabled-mod check (`this+0x58` strings vs `this+0xa0` nodes) is for status only.
- Result: the object and its `+0x18` method are NOT identified; the root structure layout is NOT found; no minimal in-memory change is proposed yet. A single batched run cannot verify a change until the root table is found.
- Next (read-only): find the function that resolves relative paths for `common/units` lookups (callers of the lookup that take a relative path string), and the structure it iterates.

## Solution (Confirmed in code and verified in game, 2026-11-29)
- Root cause of earlier failures:
  1. `FUN_1007ee200` (`1007.c:142991`, called from startup at `1007.c:145561`) calls `FUN_102c64c40(0,0,1)` (remounts base game and rebuilds `DAT_1037f2f38`) and then `FUN_102667380(CDLCManager*)` (`1007.c:143178`, `1026.c:28816`), which sorts and mounts all enabled DLCs and mods via `FUN_102c5ede0(const char *dir)` (`102c.c:64600` -> `FUN_102c650c0`, mounting with `append = 0` at `"/"` and refreshing `DAT_1037f2f38` via `FUN_102c7b440`), and registers all `replace_path` rules into `DAT_1037f2f40` (`FUN_102c66f70`).
  2. The earlier `mount_probe` ran inside `sl_enabled_load` (`FUN_102668a30`), which runs **before** `FUN_1007ee200`/`FUN_102667380`, called `FUN_102c7b0e0` with `append = 1` (tail of PhysFS), and never refreshed `DAT_1037f2f38`.
  3. Millennium Dawn declares `replace_path = "common/units"` and `replace_path = "common/technologies"` (`descriptor.mod` lines 43, 47). In `FUN_102c67040` (`102c.c:70823..71102`), when a folder matches a `replace_path`, only files whose real OS path contains one of `DAT_1037f2f38[0 .. replace_idx]` are enumerated. Anything mounted with `append = 1` sits after `replace_idx` and is silently dropped.
  4. `FUN_102c737d0` (`102c.c:81238`) is the worker-thread TLS check (`FUN_102c77ab0()`), NOT a disk-vs-PhysFS branch; forcing it to 1 dereferenced a null worker pointer.
- Fix in `plugins/submod-loader/src/submod_loader.cc`:
  - Activation changed to `requires_mods: ["MD Expansion"]`.
  - Hooks `sl_mount_mods` (`0x102667380`), calls original first (mounting base + playset mods + `replace_path`s), then calls `FUN_102c5ede0` (`0x102c5ede0`) for each subdirectory under `<repo>/md-expansion/addon/`. This places addons at `search_path[0]` (head of `DAT_1037f2f38`, ahead of Millennium Dawn) without touching `~/Documents` or `dlc_load.json`.
- Verified in game:
  - `modkit.log`: `plugin submod-loader: ACTIVE (all required mods enabled (MD Expansion))`, `mounted addon ".../md-expansion/addon/md-new-companies"`, `search_path[0]` = addon folder, `search_path[5]` = Millennium Dawn base.
  - `setup.log`: `SubUnit loaded 'common/units/Extra_companies.txt' #8` and `SubUnit loaded 'common/units/New_land_units.txt' #22`.
  - `NF_SL_LOOKUP=1`: English localisation resolved for `fuel_tanker_company`, `ammunition_company`, `logistics_company`, `water_purification_company`.
  - `error.log`: 0 errors from `Extra_companies.txt`, `New_land_units.txt`, `air_techs.txt`, `infantry.txt`, or addon `.gfx` files after fixing the 3 submod data issues.

