// Read-only: unslid address of vfn +0x3b0 of the in-game controller (global 0x10372be88) = the "unit counters visible" test the naval base icon and the province settings call.
#include "mk_magazine.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    uint64_t c = 0, vt = 0, fn = 0; mag::rd(0x10372be88ULL + env->slide, &c, 8); mag::rd(c, &vt, 8); mag::rd(vt + 0x3b0, &fn, 8);
    mk_log("INJ CTRLVFN ctrl %p vtable %p vfn3b0 %p unslid %p", (void *)c, (void *)vt, (void *)fn, (void *)(fn - env->slide));
}
