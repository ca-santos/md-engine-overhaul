# Architecture

## Components

1. **Patched executable copy** (`build/game/hoi4_mod.app`). `core/tools/patch.py` copies the game executable and writes, at the entry of every hooked function, a `jmp [slot]` into a table of slots in a data segment, plus one extra load command that makes the OS load `libmodkit.dylib`. Code pages cannot be modified at run time on Apple silicon under Rosetta, so detours are written into the copy on disk; only the slot table is written at run time. The original `hoi4.app` is never written (the build checks its sha256 before and after).
2. **Loader** (`core/src/loader.c`, `libmodkit.dylib`). Runs as a constructor before the game starts: checks the executable UUID against the manifest, builds a trampoline per hook (the stolen original bytes plus a jump back, so a replacement can call the original), loads the dylibs, fills the slots (a replacement or the trampoline), logs everything to `modkit.log`.
3. **Core mods** (`core/mods_src/`, loaded from `modkit/mods/`): `mk_core`, which hooks the console command table initializer so any plugin can register console commands with `MK_COMMAND`.
4. **Plugins** (`plugins/<id>/`, loaded from `modkit/plugins/<id>/`): the features. A plugin is a set of dylibs plus a manifest.
5. **Playset gating** (`core/src/nf_playset.h`): reads `dlc_load.json` and the `.mod` descriptors in the user directory to know which mods are enabled.
6. **Tooling**: `hoi4nf` (bash) and `tools/nf_plugins.py` validate manifests, merge hook lists, compile, and write `plugins.runtime`.

## Life of a start

1. The OS loads the patched executable, which loads `libmodkit.dylib`; the constructor runs.
2. The loader parses `modkit.manifest` (hook table written at build time) and verifies the UUID.
3. It builds trampolines for ALL hooks of ALL plugins (the executable was patched for all of them).
4. It loads the core mods (`modkit/mods/*.dylib`).
5. It reads `plugins.runtime` (written at install time) and the playset. For each plugin it decides active or inactive (rules below) and logs `plugin <id>: ACTIVE|inactive (<reason>)`. Only active plugins are `dlopen`ed. Loading is two-phase: first every dylib of the plugin is opened and its optional self-test is run, then, only if all self-tests passed, its hooks are bound (see Self-tests).
6. It fills every slot: the replacement of the plugin that defines `mkhook_<name>`, or the trampoline (original behaviour) when no loaded dylib defines it. An inactive plugin therefore changes nothing in the game.

## Activation rules (in this order)

1. `NF_DEACTIVATE` lists the id: inactive.
2. `NF_ACTIVATE` lists the id, or `local/local.json` `force_active` lists it: active.
3. `activation: "always"`: active.
4. `activation: "requires_mods"`: active when EVERY name in `requires_mods` is enabled in the playset. A name matches the `name="..."` of a `.mod` descriptor or its file stem (for example `ugc_123456`).
5. `activation: "manual"` (or anything else): inactive.

## Why hooks are patched in the file, not at run time

On this machine (Apple silicon, Rosetta) `vm_protect` on existing code pages fails and the process crashes. The patcher therefore writes the detours into a copy of the executable and the loader only writes the slot table (data). Trampolines live in anonymous executable memory, which works under Rosetta. On Windows and Linux, run-time inline hooking is possible and signature scanning replaces the build step (`platform-notes.md`).

## Hook rules

- A function can have only ONE replacement across core and all plugins (`./hoi4nf check` rejects duplicates by name and by address). When two plugins need the same function or GUI helper, put the hook in `plugins/shared/` (`docs/shared-plugin.md`, `nf_shared.h`) rather than coupling feature plugins directly.
- The patcher validates with capstone that the overwritten bytes (at least 6) form whole instructions and can be relocated; unsafe functions are refused.
- A replacement must call the original (`mkhook_orig_<name>`) unless it intentionally replaces the behaviour.
- The six-integer-argument pass-through pattern (`uintptr_t a..f`) is used for functions whose signature is unknown: x86-64 System V passes the first six integer arguments in registers, so the original receives them unchanged. Floating point arguments are not forwarded.
- Hooks run on whatever thread calls the function (often the main thread). Do not block. Use `mach_vm_read_overwrite` (`rd()`) for pointers you did not validate.

## Data flow of a plugin build

`plugins/<id>/hooks.tsv` -> merged by `nf_plugins.py hooks` into `build/hooks.merged.tsv` -> `patch.py build` writes the slot table and the manifest -> at `install`, `nf_plugins.py compile` builds each source into `modkit/plugins/<id>/<name>.dylib` -> `nf_plugins.py runtime` writes `plugins.runtime`.
Changing a hook list requires `./hoi4nf build` again; changing only source code requires `./hoi4nf install`.

## Self-tests (step 2)
A dylib may export `extern "C" int nf_selftest(char *msg, size_t cap)`. The loader calls it right after `dlopen`, before any hook of that plugin is bound. Return 0 if the executable still looks like the build the offsets were measured on (vtables point into the executable, storages hold plausible values, ...); a non-zero return disables the whole plugin: no hook is bound, the log says `SELF-TEST FAILED ... DISABLED by a failed self-test`, and `mk_status` shows the reason. The self-test runs at load time, before the game state exists: it can check the executable image and static storages only. `NF_FAIL_SELFTEST=<id>` forces a failure for testing. The `missile-system` self-test (in `phase10_launcher_capacity.cc`) checks six vtables and the define storage (which holds 0 until the defines load; the first version required a value of 1 or more and disabled the plugin by mistake, caught in the first real run).

## Plugin registry and `mk_status`
The loader keeps the decisions in a registry (`nf_plugin_count`, `nf_plugin_at` in `modkit.h`). The core mod `nf_status.cc` registers the console command `mk_status`, which prints each plugin with ACTIVE or inactive, the reason, and the number of dylibs and hooks it loaded.
