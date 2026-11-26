---
name: hoi4nf-troubleshooting
description: Index of the errors met while building the missile plugin and how each was solved, plus a checklist for a new crash or a feature that does nothing. Use first when something fails.
---
# Troubleshooting

The full tables are in `docs/troubleshooting.md` (crashes and hangs, wrong results, script errors, build tooling, test environment). Process lessons: `docs/lessons-learned.md`.

Before posting a game command from native code: decompile its constructor and check what each argument is dereferenced as (the deploy command takes the base OBJECT; a key by value crashed the game with SIGBUS, see `docs/troubleshooting.md`). AI missile support: skill `hoi4nf-missile-ai`.

Checklist for "it does nothing"
1. Is the plugin active (`mk_status`, `modkit.log` shows `ACTIVE`)? Is the hook in the manifest (`grep hook build/game/modkit/modkit.manifest`) or was only `install` run after a hook list change?
2. Does the hook run? Add a budgeted log line at its entry. Did a log budget run out?
3. Is the data you read where you think? Log the offset empirically (nearest object, scan a struct for a known value: `tools/inject/destscan.cc`).
4. A cache or a time slice in the game may hold the old result (the raid status cache); invalidate it.
5. Another caller may be the one that decides (log `__builtin_return_address`).

Checklist for a crash
1. `crashes/<newest>/exception.txt`; a null call at 0x0 means a null function or object pointer; `malloc_zone_error` means a double free (look for unlocked shared buffers); a frozen process means a deadlock (`sample <pid> 3`).
2. Check the last log lines of `modkit.log` and whether the last action was an injected call or a command with a guessed argument.
3. Was a lock held across `mkhook_orig_*`?
