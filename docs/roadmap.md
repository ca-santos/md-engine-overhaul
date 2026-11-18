# Roadmap

Step 1 (done, 2026-11-17): core and plugins separated; playset gating; manifest validation and conflict detection; offline tests; real-game verification of the gating (`verification-log.md`); documentation; skills.

## Step 2: handshake and robustness (macOS) (done 2026-11-17, partly)
Done:
- **`mk_status`** console command (core mod `nf_status.cc`) with the loader's plugin registry.
- **Self-tests**: `nf_selftest` per dylib, two-phase load, a failure disables the plugin (`NF_FAIL_SELFTEST` to test). First implementation for `missile-system` (6 vtables, define storage).
- **Handshake**: `mk_native_missile_vls_active` global flag set from the idle hook, 3 day expiry refreshed daily (`FUN_1006b7a90`, flag id via `FUN_102c02480` taking a string view). Submod side: weekly on_action, event, English localisation.
- **Submod**: `submod-missile-vls/` (descriptor, byte copies of the six replaced files, handshake files, `sync.sh`).
Not done (moved to later steps):
- **Per-plugin build check** (`game_builds` enforced per plugin in the loader).
- **Self-tests that need the game state** (run once after the game loads), for offsets of runtime objects.
- **Settings file** per plugin instead of environment variables.
- **Plugin dependency order** (`requires_plugins`).
- **Handshake end to end**: the warning event firing with the plugin off, and `has_global_flag` seeing the native value, were not observed.

> Superseded in part by `cross-platform-plan.md` (decision of 2026-11-18): steps 3 to 5 below are replaced by phases M0 to M9 of that plan. Kept for reference.

## Step 3: string-anchored discovery on macOS
Replace fixed addresses by recipes (`docs/platform-notes.md`). Acceptance: the same 58 hooks resolve to the same addresses on the current build, and a deliberate build with shifted code (test by patching a copy) still resolves.

## Step 4: Linux
Loader (`LD_PRELOAD`), run-time hooks, ABI shims, signature files. Acceptance: the `peace-safeguard` plugin (small) works first, then `missile-system` parts.

## Step 5: Windows
Same as Step 4 with the MSVC ABI. The missile plugin's UI parts need re-measured layouts.

## Step 6: packaging (only if you decide to share)
Installer script that builds the local copy from the user's own install, signature packs, version matrix, a release checklist (`legal-and-distribution.md`).

## Features
- Missile plugin: show-empty-wings toggle with a fleet summary line; group by type (needs the mixed carrier); Back on other screens; the mixed carrier (hangar plus missiles); SAM doctrine; validate mixed submarine and surface enemies in battle. Details: `docs/missile-system.md` section 11 and `re-lab/plans/ui-plan.md` section 17.
