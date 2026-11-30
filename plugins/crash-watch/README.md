# Plugin crash-watch (always active, logging only)

Output: `~/Documents/Paradox Interactive/Hearts of Iron IV/logs/crash_watch.log` (appended, survives restarts) and `P60` lines in `modkit.log`.
- Hook `assert_fail` (`FUN_102c19110`): the engine's assertion routine. Logs expression, message, source line and a backtrace with unslid (Ghidra) addresses, then calls the original. For `SubUnitDef` it also logs the equipment variant seen by the last call of `subunit_for_variant` (`FUN_1009f7570`) on the same thread: archetype key and the variant mask.
- Hook `subunit_for_variant`: remembers its arguments per thread, calls the original.
- Safeguard `introsort_80` (`0x1025f0260`): replaces `CStrategicRegionAirData` dominance introsort with `std::stable_sort` and bounds checks (active in dev and prod).
- Safeguard `mission_dtor` (`0x100026650`): after `~CAirMission`, verifies `CountryAirData+0x98` no longer holds `mission` and scrubs any dangling entry (active in dev and prod).
- Safeguard `air_mission_active_check` (`0x10002c0c0`): validates `CAirMission` (`0x1034abcf8`), `CAirWing` (`0x1034ac5f8`), and pool pointers via `safe_read` before parallel `HourlyUpdateThreadedInternal` checks (active in dev and prod).
- Signal logger for SIGSEGV, SIGBUS, SIGABRT and SIGILL: fault address, RIP and a backtrace (unslid), then chains to the game's own handler. The handler is re-installed from the hook if the game replaced it.
First case: crash 2026-11-19 00:01 (`SubUnitDef` assertion in the AI thread, see `docs/troubleshooting.md`). Map the logged addresses with `re-lab/scripts/DecompAt.java`.
