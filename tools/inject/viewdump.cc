// Dumps the pointers and hidden flags of the vanilla raid setup view pieces (what the salvo panel hides).
#include "mk_magazine.h"
#include "nf_inject.h"
typedef uintptr_t (*find_fn)(uintptr_t, const char *, int, int);
static uintptr_t vf(uintptr_t o, int off) { uintptr_t vt = 0, f = 0; if (!mag::rd(o, &vt, 8) || !vt || !mag::rd(vt + off, &f, 8)) return 0; return f; }
static uintptr_t fnd(uintptr_t w, int off, const char *n) { uintptr_t f = vf(w, off); if (!f) return 0; uintptr_t b = ((find_fn)f)(w, n, (int)strlen(n), 1); return (b && !(b & 7)) ? b : 0; }
extern "C" void nf_inject_main(const NfEnv *env) {
    uintptr_t mgr = env->mgr; if (!mgr) { mk_log("INJ viewdump: no manager"); return; }
    uintptr_t view = mgr + 0x130, win = 0; mag::rd(view + 0x80, &win, 8); int step = -1; mag::rd(mgr + 0x48, &step, 4);
    mk_log("INJ viewdump: mgr %p view %p win %p step %d", (void *)mgr, (void *)view, (void *)win, step);
    const int offs[] = {0x90, 0x98, 0xa0, 0xa8, 0xb8, 0x528};
    for (int o : offs) { uintptr_t p = 0; mag::rd(view + o, &p, 8); uint8_t fl = 0xee; if (mag::ptr_like(p)) mag::rd(p + 0x65, &fl, 1); mk_log("INJ viewdump: view+0x%x = %p flag65=%02x", o, (void *)p, fl); }
    const char *cn[] = {"raid_selection_window", "raid_creation_steps"};
    for (auto n : cn) { uintptr_t c = fnd(win, 0x1f8, n); uint8_t fl = 0xee; if (c) mag::rd(c + 0x65, &fl, 1); mk_log("INJ viewdump: container %s = %p flag65=%02x", n, (void *)c, fl); }
    const char *bn[] = {"unit", "source", "mk_rp_ok"};
    for (auto n : bn) { uintptr_t c = fnd(win, 0x88, n); uint8_t fl = 0xee; if (c) mag::rd(c + 0x65, &fl, 1); mk_log("INJ viewdump: button %s = %p flag65=%02x", n, (void *)c, fl); }
}
