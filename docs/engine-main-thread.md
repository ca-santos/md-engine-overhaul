# Engine main thread at game speed 5 (measured 2026-11-23)

Evidence: `sample <pid> 10` of the main thread of the running game (7265 samples, 125-137% process CPU, i.e. one core saturated, the ~30 `Task_N`/`Task_BN` workers mostly waiting). Build: the amphibious worktree (merged missile plugin), game speed 4 (gamestate `+0x47c`, index 0..4 = speed 1..5, Confirmed with `tools/inject/speedprobe.cc`).

## Where the main thread goes (Confirmed, sample)
Frame = `CInGameIdler::vfn5` (`0x1007a95b0`, 11 KB), called from the application loop `FUN_1027ed1f0`. Inclusive samples of its calls:

| Call site in vfn5 | Target | Samples | Share | What |
|---|---|---|---|---|
| `0x1007abff6` `call [rax+0x100]` | `FUN_1006b8b20` -> `CInGameIdler::vfn33` (`0x1007b5b70`) | 2692 | 37% | the whole draw of the frame: map, interface (`CSprite::vfn11`, `FUN_1029df2b0`), text (`FUN_1028c3800`), buffer flush |
| `0x1007a986b` | `FUN_100646410` | 1051 | 14% | gamestate work (not named yet) |
| `0x1007ab597` | `FUN_101500340` | 890 | 12% | gamestate work (not named yet) |
| `0x1007a9f30` | `FUN_102256ba0` ("interface.tick") | 790 | 11% | interface update |
| `0x1007ab5ce` | `FUN_101a7f0f0` | 367 | 5% | not named |
| `0x1007ab71e` | `FUN_101b9fc40` | 322 | 4% | not named |
| `0x1007aa970` | `FUN_1029574a0` ("Unknown event type") | 294 | 4% | input events |

Inside the draw: 1794 samples in the OpenGL driver (OpenGL is translated to Metal by Apple, on the CPU, on this thread). 720 of them come from `FUN_1029df2b0`, one `glDrawArrays` per sprite; the cost is the number of draws (`GLDContextRec::setRenderState`), not the uniforms or texture binds.

## Why more threads/cores do not help directly
- OpenGL commands must come from one thread (the main thread owns the context).
- Writes to the gamestate assert `ThreadIsMainThread()`; workers (`PdxParallelFor`) only read. See `docs/game_engine_performance_study.md`.
- The sample shows the workers waiting, so the parallel parts are already short; the serial part is the limit (Amdahl).

## Done
- `perf-optimizer` hook `render_frame` (`0x1007b5b70`): at speed 4/5 the draw runs at most every 33 ms (30 fps); iterations in between only simulate and handle input. Console: `mk_perf_render <ms>` (0 = off), counters in `mk_perf_stats`. Status: compiled and installed in this worktree, NOT yet run in the game (the game that was running belonged to another worktree).

## Candidates to take load off the main thread (not done)
1. Same cap for `interface.tick` (`FUN_102256ba0`, 11%) at speed 4/5: update the interface every 100 ms instead of every iteration. Needs a check that clicks still register.
2. Name and read `FUN_100646410` and `FUN_101500340` (26% together): find out if part of the work can run less often or on a worker (reads only).
3. Fewer sprite draws: batch consecutive sprites with the same texture/shader in `FUN_1029df2b0` (large change; a mistake corrupts the interface). Or fewer sprites in the Millennium Dawn interface.
4. `gfx_draw_indexed` hook of this plugin only counts draws and adds an atomic increment to every draw call: remove it (or sample) if the counters are not needed.
5. Never scan game memory on the main thread from plugins (done for the missile plugin; see `docs/missile-raids.md`, performance section).

## Render cap test and simulation profile (same day, build from main, amphibious-ops deactivated)
Method: game at speed 5 (set by injection of `FUN_1006fd930(gamestate, 4)`, then the owner unpaused), game hours read with `mk::hours()` through the injector, interval taken from the log time stamps; `sample <pid> 10`.

| Cap (`mk_perf_render`) | Game hours | Interval | Hours per second | Draw share of the idle tick |
|---|---|---|---|---|
| 0 (off) | 313 | 33 s | 9.5 | 7% (466 of 6817) |
| 33 ms | 357 | 31 s | 11.5 | 5% (345 of 6634) |

One run per side, back to back: about +21% is an estimate (day/night and daily updates change the load); the draw share alone (7% -> 5%) explains only part of it. In the earlier sample of the amphibious build at speed 5 the draw was 37% of the frame, so the cap matters more on a busy screen than here. (Confirmed: the cap works, `mkhook_render_frame` appears in the sample; Inferred: the exact gain.)

### Simulation profile (self time attributed to the nearest game function, 6.8k samples)
The profile is flat. `FUN_100646410` (81% inclusive) is only a wrapper: it marks the gamestate accessible and calls `FUN_10284da30`, which re-enters the loop (the idle tick appears again deeper in the stack), so inclusive numbers overlap.

| Self samples | Function | What |
|---|---|---|
| 640 (9.4%) | `FUN_102c6ea90` | yield wait of `CStealTask` (thread pool); the main thread runs the task body `FUN_1015415a0` (2283 B) inside `PdxParallelFor` (617 of them) |
| 632 (9.3%) | `FUN_10070c9a0` | `ai_update` (AI hourly, already time-sliced by this plugin) |
| 505 + 155 (9.7%) | plugin `mkhook_raid_amt`, `mkhook_wing_cap` | missile plugin: 7.4% after the `group_of` cache (was ~17%); `wing_cap` 2.3% |
| 203 + 200 | `FUN_1029df2b0`, `FUN_1027b7be0` | sprite draw, buffer flush |
| ~600 | many functions of 40-100 samples | no single hot spot |

`FUN_101500340` (called once per idle frame from `vfn5` at `0x1007ab597`) refreshes cached data when `param_1+8` (a country id) differs from the gamestate's current one (`+0x4d8`) or when called with a non-zero flag, then runs `FUN_101500950` (a `PdxParallelFor`). Not yet named; if the flag is always set it recomputes every frame.

### Next
1. Missile plugin: `raid_amt` still reads process memory per call: reduce the calls or cache the whole fake composition per wing for a short time.
2. `FUN_101500340`: find who passes the non-zero flag and whether the work can run once per game hour at speed 4/5.
3. `ai_update` (9.3%): raise the time-slicing interval at speed 5 (`mk_perf_tune`), a quality trade-off for minor AI.

### Same profile with the USA at war with China and Russia (owner declared the wars in the interface, speed 5, cap 33 ms)
- Game hours: 305 in 41 s (log time stamps 20:29:24 and 20:30:05) = **7.4 h/s** (peace with the same cap: 11.5 h/s, -36%). Process CPU about 205%.
- Idle tick 6845 of 6900 main-thread samples; draw 568 (8%), the simulation call `0x1007a9870` 5436 (79%, inclusive and overlapping, see above).
- Self time: `ai_update` `FUN_10070c9a0` 8.4% (peace: 9.3%), thread pool yield `FUN_102c6ea90` 7.2% (9.4%), plugin `mkhook_raid_amt` 7.0% (7.4%), `mkhook_wing_cap` 1.7%, sprite draw 3.1%, map arrows `FUN_10257b790` 1.8%, flush 1.8%. The profile stays flat; nothing new dominates, the war mostly slows every part.
- Not measured under war: cap off. Script used: `scratchpad/prof.py` logic (self time to the nearest game function), repeat with `mk_perf_render 0` to compare.

## Raid status cache throttle and `raid_amt` fixes (2026-11-23, missile plugin)
- `FUN_101500340` is `CPlayerStatusCache::Update` (raid planner lists). The idle function calls it every frame with flag 1 (full re-evaluation: `PdxParallelFor` over ~12.7k units, each asking the `raid_amt` requirement hook). Read in the running game: object country id = player (133), dirty byte 0, so the full path comes from the flag argument (idler byte `+0xa48`), not from a country mismatch (Confirmed, `scratchpad/objprobe.cc` logic).
- The `raid_amt` self time was `std::mutex` lock/unlock (several `PdxParallelFor` workers queueing on `raids::g_rmx`): the hook rebuilt the pool under the mutex per call and three diagnostic blocks took the mutex on every call after their log budget was spent; `wing_cap` ran `stat()` per call. Fixed in `mk_raids.h`: per-wing answer cache (1 s, dropped by `raids::WLock` epoch bumps), diagnostics guarded by their budgets, `stat()` every 2 s.
- `cache_update` hook (missile plugin): at game speed 4/5 the update runs at most every 250 ms (inventory change still runs it at once). Switch for A/B without restart: create `/private/tmp/nf_no_cache_throttle`.
- A/B, speed 5, same save, one run each: throttle on 312 h in 38 s = **8.2 h/s**, `raid_amt` 3.0% of the main thread; throttle off 279 h in 37 s = **7.5 h/s**, `raid_amt` 13.4%. About +9% (one run per side; war state of the save not checked). Before these changes (peace/war samples earlier today): `raid_amt` 7.0-7.4%.
- Not verified: raid planner lists in the interface with the 250 ms lag; the first throttled log line `P53 raid status cache update throttled` appeared.
