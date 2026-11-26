// Runs the equipment button's click handler (closure RefreshActiveViewCache $_14, 0x101cc9080: toggles the equipment view object at view+0x3a58) once and logs the open state
// (FUN_1021b7c80) before and after. View address from /private/tmp/nf_des_view. Output lines start with "INJ EQCLICK". The equipment view opens on screen: click its close button or run again to close it.
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include "mk_magazine.h"
#include "nf_inject.h"
static uint64_t rq(uint64_t a) { uint64_t v = 0; if (a > 0x10000) memcpy(&v, (void *)a, 8); return v; }
extern "C" void nf_inject_main(const NfEnv *env) {
    char b[64] = ""; FILE *f = fopen("/private/tmp/nf_des_view", "r"); if (!f || !fgets(b, sizeof b, f)) { mk_log("INJ EQCLICK no view"); return; } fclose(f);
    uintptr_t view = strtoull(b, nullptr, 16); uintptr_t ev = rq(view + 0x3a58);
    if (ev < 0x10000 || rq(view) != rq(view)) { mk_log("INJ EQCLICK no equipment view object"); return; }
    typedef char (*open_t)(uintptr_t);
    open_t is_open = (open_t)(0x1021b7c80ULL + env->slide);
    mk_log("INJ EQCLICK view %lx equipment view %lx open before=%d", view, ev, (int)is_open(ev));
    alignas(16) uint64_t fake[2] = {0, view};
    ((void (*)(void *))(0x101cc9080ULL + env->slide))(fake);
    mk_log("INJ EQCLICK handler ran, open after=%d", (int)is_open(ev));
}
