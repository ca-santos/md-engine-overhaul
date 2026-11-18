---
name: hoi4nf-hook-safety
description: Rules for writing hooks in this engine so the game does not deadlock, corrupt memory or crash (locks, re-entrancy, threads, return address, restoring temporary changes). Read before writing or editing any MK_HOOK.
---
# Hook safety rules (learned from real crashes, see docs/troubleshooting.md section A)

1. **Never call `mkhook_orig_<name>` while holding a mutex.** The original often re-enters other hooks (fleet update -> repair tick -> fleet update). Decide under the lock, copy what you need, release, then call. A deadlock looks like a frozen window with the process alive: `sample <pid> 3` shows the main thread in `std::mutex::lock`.
2. **Know the thread.** Gamestate functions assert the thread (`_ThreadForbidCount`). Raid status cache work runs on worker threads (parallel for). Do game calls on the main thread (the idle tick hook) and let worker-thread hooks read a snapshot (lock-free table or a short lock).
3. **Shared mutable state needs one owner.** Each plugin source is its own dylib; statics are per dylib. Put hooks that share state in one dylib (the missile plugin includes the headers into `phase12_combat_probe.cc`). Prefix header globals (`g_rmx`) so they do not clash with the .cc.
4. **Temporary changes to game data must be restored on the same thread right after the original call** (strength lowered for a detach weight, `ship+0x8c4` raised during a repair tick). Document them.
5. **The hook is entered by a jump**, so `__builtin_return_address(0) - mk_slide()` is the original caller; use it to tell callers apart (see the wing capacity hook). Frames from `backtrace()` index 1 are the caller too.
6. **Read memory with `rd()` (mach_vm_read_overwrite)** before dereferencing game pointers; check `ptr_like`; guard sizes and counts.
7. **Do not invent ids for game commands** (mission id 0 crashed the game). Read what the UI passes.
8. **Logging**: use a budget and a distinct tag per feature (`P50` requirement, `P51` reservation, `P52` panel, `P53` diagnostics, `P54` guard, `P55` ship trips, `P56` caller log); remember that a spent budget hides events while the code keeps acting.
9. A function has one replacement across plugins (`./hoi4nf check`). Hook list changed -> `./hoi4nf build`; body only -> `./hoi4nf install`.
10. Return types: the pass-through hooks use `uintptr_t`; for `bool` or `int` mask the result (`r & 0xff`, `(int)(r & 0xffffffff)`).
