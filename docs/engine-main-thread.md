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
