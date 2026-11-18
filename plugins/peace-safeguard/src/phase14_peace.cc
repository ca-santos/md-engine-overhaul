// Phase 14: peace-conference safeguard and observer.
//  * console commands `mk_pc_exit` (mark the player's country as DONE in the active peace conference = what the "Confirm and Exit" button's
//    CDonePeaceConferenceCommand does: FUN_10137e400(conference, &countryId)) and `mk_pc_pass` (CPassPeaceConferenceCommand: FUN_10137e500), plus
//    `mk_pc_status` (logs the conference state). The active conference is FUN_101365e60() (null when none); main thread only (console commands run there).
//  * observer: a hook on the conference window's per-frame update (CPeaceConferenceWindow vfn2 @101ea0540) logs "P22" lines about the conference state
//    every few seconds while the window is open, so a UI lock can be seen in modkit.log without screenshots; the Done/Pass functions are logged too.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <chrono>
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include "mk_sdk.h"
static bool rd(uintptr_t a, void *b, size_t n) { mach_vm_size_t g = 0; return mach_vm_read_overwrite(mach_task_self(), a, n, (mach_vm_address_t)b, &g) == KERN_SUCCESS && g == n; }
typedef void *(*conf_fn)(void);               // FUN_101365e60
typedef void (*mark_fn)(void *conf, int *tag);  // FUN_10137e400 (done) / FUN_10137e500 (pass)
static void *active_conference() { return ((conf_fn)(uintptr_t)(0x101365e60 + mk_slide()))(); }
static void describe(const char *why, void *conf) {
    int64_t done = -1, other = -1, n3 = -1; uint8_t f = 0xff; if (conf) { rd((uintptr_t)conf + 0xcd, &f, 1); rd((uintptr_t)conf + 0x1f0, &done, 8); rd((uintptr_t)conf + 0x1d8, &other, 8); }
    mk_log("P22 %s: conference=%p flag@0xcd=%u done-set=%lld set@0x1d8=%lld player=%d date-hours=%d", why, conf, f, (long long)done, (long long)other, mk::player_country(), mk::hours());
    (void)n3;
}
MK_COMMAND(pc_exit, "mk_pc_exit", "Peace conference stuck? Marks your country as done in the active peace conference (same as Confirm and Exit).", mk::NoArgs) {
    void *c = active_conference(); int pc = mk::player_country();
    if (!c) { reply.say("no peace conference is active"); return; }
    if (pc <= 0) { reply.say("no player country"); return; }
    describe("before mk_pc_exit", c); ((mark_fn)(uintptr_t)(0x10137e400 + mk_slide()))(c, &pc); describe("after mk_pc_exit", c);
    reply.say("mk_pc_exit: country %d marked done in the active peace conference (see modkit.log, P22)", pc);
}
MK_COMMAND(pc_pass, "mk_pc_pass", "Peace conference stuck? Passes your country's turn in the active peace conference.", mk::NoArgs) {
    void *c = active_conference(); int pc = mk::player_country();
    if (!c) { reply.say("no peace conference is active"); return; }
    if (pc <= 0) { reply.say("no player country"); return; }
    describe("before mk_pc_pass", c); ((mark_fn)(uintptr_t)(0x10137e500 + mk_slide()))(c, &pc); describe("after mk_pc_pass", c);
    reply.say("mk_pc_pass: country %d passed in the active peace conference (see modkit.log, P22)", pc);
}
MK_COMMAND(pc_status, "mk_pc_status", "Logs the state of the active peace conference (modkit.log, P22).", mk::NoArgs) {
    void *c = active_conference(); describe("mk_pc_status", c); reply.say(c ? "peace conference active (see modkit.log, P22)" : "no peace conference is active");
}
// ---- observer hooks
static std::chrono::steady_clock::time_point g_last; static bool g_seen = false; static long g_ticks = 0;
extern "C" {
MK_ORIG(pc_win_update, uintptr_t, (uintptr_t));
MK_HOOK(pc_win_update, uintptr_t, (uintptr_t win)) {
    uintptr_t r = mkhook_orig_pc_win_update(win); auto now = std::chrono::steady_clock::now(); g_ticks++;
    if (!g_seen || std::chrono::duration_cast<std::chrono::seconds>(now - g_last).count() >= 5) { describe(g_seen ? "conference window open" : "CONFERENCE WINDOW OPENED", active_conference()); g_seen = true; g_last = now; mk_log("P22   window=%p ticks=%ld", (void *)win, g_ticks); }
    return r;
}
MK_ORIG(pc_done, void, (void *, int *));
MK_HOOK(pc_done, void, (void *conf, int *tag)) { mk_log("P22 DONE called for country %d (conference %p)", tag ? *tag : -1, conf); mkhook_orig_pc_done(conf, tag); }
MK_ORIG(pc_pass, void, (void *, int *));
MK_HOOK(pc_pass, void, (void *conf, int *tag)) { mk_log("P22 PASS called for country %d (conference %p)", tag ? *tag : -1, conf); mkhook_orig_pc_pass(conf, tag); }
}
