// Scans an element of the raid setup view for its position/size values (to move it off screen).
#include "mk_magazine.h"
#include "nf_inject.h"
typedef uintptr_t (*find_fn)(uintptr_t, const char *, int, int);
static uintptr_t vf(uintptr_t o, int off) { uintptr_t vt = 0, f = 0; if (!mag::rd(o, &vt, 8) || !vt || !mag::rd(vt + off, &f, 8)) return 0; return f; }
static uintptr_t fnd(uintptr_t w, int off, const char *n) { uintptr_t f = vf(w, off); if (!f) return 0; uintptr_t b = ((find_fn)f)(w, n, (int)strlen(n), 1); return (b && !(b & 7)) ? b : 0; }
static void scan(const char *label, uintptr_t el) {
    for (int o = 0; o < 0x800; o += 4) { float f = 0; int v = 0; mag::rd(el + o, &f, 4); mag::rd(el + o, &v, 4);
        if (f == 16.0f || f == 136.0f || f == 320.0f || f == 552.0f || v == 16 || v == 136 || v == 320 || v == 552 || v == 544 || v == 312 || v == 8 || v == 128 || v == 304) mk_log("INJ posdump: %s +0x%x int %d float %g", label, o, v, f); }
}
extern "C" void nf_inject_main(const NfEnv *env) {
    uintptr_t mgr = env->mgr; if (!mgr) return; uintptr_t view = mgr + 0x130, win = 0, list = 0; mag::rd(view + 0x80, &win, 8); mag::rd(view + 0xa0, &list, 8);
    uintptr_t c = fnd(win, 0x1f8, "raid_selection_window"); mk_log("INJ posdump: container %p list %p", (void *)c, (void *)list);
    if (c) scan("container", c); if (list) scan("list", list);
    uintptr_t ok = fnd(win, 0x88, "mk_rp_ok"); mk_log("INJ posdump: ok button %p (design 176,656 136x32)", (void *)ok);
    if (ok) { for (int o = 0; o < 0x200; o += 4) { float f = 0; int v = 0; mag::rd(ok + o, &f, 4); mag::rd(ok + o, &v, 4); if (f == 176.0f || f == 656.0f || f == 136.0f || v == 176 || v == 656 || v == 136) mk_log("INJ posdump: ok +0x%x int %d float %g", o, v, f); } }
}
