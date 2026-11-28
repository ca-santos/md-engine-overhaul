// Read-only: raw fields around wing+0x70..0x98 of the first eligible wings of the open raid, and what the lookup FUN_10280ef30 answers for the key at +0x78.
#include "mk_magazine.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    uintptr_t mgr = env->mgr, sl = env->slide; if (!mgr) return; uint64_t ua = 0; int un = 0; mag::rd(mgr + 0xc8, &ua, 8); mag::rd(mgr + 0xd4, &un, 4); int shown = 0;
    for (int i = 0; i < un && shown < 12 && mag::ptr_like(ua); i += (un > 24 ? 7 : 1)) { uint32_t u[4] = {0, 0, 0, 0}; if (!mag::rd(ua + 16 * (uint64_t)i, u, 16)) continue; uintptr_t w0 = (uintptr_t)((mag::lookup_fn)(uintptr_t)(0x10280ef30 + sl))(u + 2); uintptr_t wp = w0 > 0x10 ? w0 - 0x10 : 0; if (!mag::ptr_like(wp)) continue;
        uint32_t f[10]; mag::rd(wp + 0x70, f, 40); uint32_t k[2] = {f[2], f[3]}; uintptr_t o = (uintptr_t)((mag::lookup_fn)(uintptr_t)(0x10280ef30 + sl))(k); uintptr_t o2 = (uintptr_t)((mag::lookup_fn)(uintptr_t)(0x10280ef30 + sl))(k); (void)o2;
        mk_log("INJ WB #%d wing %p (unit key %x %x) +70..: %x %x [%x %x] %x %x %x %x %x %x -> lookup %p", i, (void *)wp, u[2], u[3], f[0], f[1], f[2], f[3], f[4], f[5], f[6], f[7], f[8], f[9], (void *)o); shown++; }
}
