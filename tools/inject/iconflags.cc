// Read-only: hidden flag (+0x65 bit 0x10) of the family icons of the missile rows and the class icons of the ship rows of the salvo panel (window of the raid manager view).
#include "mk_magazine.h"
#include "nf_inject.h"
typedef uintptr_t (*find_fn)(uintptr_t, const char *, int, int);
extern "C" void nf_inject_main(const NfEnv *env) {
    uintptr_t mgr = env->mgr; if (!mgr) return; uint64_t win = 0; mag::rd(mgr + 0x130 + 0x80, &win, 8); if (!mag::ptr_like(win)) { mk_log("INJ iconflags: no window"); return; }
    uint64_t vt = 0, f = 0; mag::rd(win, &vt, 8); mag::rd(vt + 0x88, &f, 8); if (!f) return; const char *fam[] = {"guided", "hypersonic", "ballistic"};
    for (int i = 0; i < 5; i++) for (const char *x : fam) { char nm[48]; snprintf(nm, sizeof nm, "mk_rt%d_ic_%s", i, x); uintptr_t b = ((find_fn)f)(win, nm, (int)strlen(nm), 1); uint8_t fl = 0xee; if (b && !(b & 7)) mag::rd(b + 0x65, &fl, 1); mk_log("INJ iconflags: %s = %p flag65 %02x (%s)", nm, (void *)b, fl, (fl & 0x10) ? "hidden" : "SHOWN"); }
}
