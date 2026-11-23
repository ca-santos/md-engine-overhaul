// Read-only test with the raid panel open: provinces of the fighters' region (array at region+0x60, count at +0x68) and the air distance from each to the raid target through a hand-made source struct of kind 1 (province at +8).
#include "mk_magazine.h"
#include "nf_inject.h"
#include "mk_strike.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    uintptr_t mgr = env->mgr, sl = env->slide; if (!mgr) return; int step = -1; mag::rd(mgr + 0x48, &step, 4); if (step < 1) { mk_log("INJ regdist: open the raid panel first (step %d)", step); return; }
    uintptr_t regs[2] = {0x7fa26d030740ULL, 0x7fa26d032e00ULL}; strike::g_k = 6325.56;
    for (uintptr_t r : regs) { uint64_t arr = 0; int cnt = 0; mag::rd(r + 0x60, &arr, 8); mag::rd(r + 0x68, &cnt, 4); mk_log("INJ regdist: region %p: %d provinces (array %p)", (void *)r, cnt, (void *)arr);
        for (int i = 0; i < cnt && i < 12 && mag::ptr_like(arr); i++) { uint64_t st = 0, p1 = 0, prov = 0; mag::rd(arr + 8 * (uint64_t)i, &st, 8); mag::rd(st + 8, &p1, 8); mag::rd(p1, &prov, 8); int id = -1, own = -1; mag::rd(prov + 0x9c, &id, 4); mag::rd(prov + 0x188, &own, 4);
            uint32_t src[24]; memset(src, 0, sizeof src); src[0] = 1; ((uint8_t *)src)[4] = 1; *(uint64_t *)((uint8_t *)src + 8) = prov;
            strike::R16 d = ((strike::R16(*)(uint32_t *, uintptr_t))(uintptr_t)(0x10153ec40 + sl))(src, mgr + 0x58);
            mk_log("INJ regdist:   state %p first province %p id %d owner %d: distance raw %llu = %.0f km (valid %d)", (void *)st, (void *)prov, id, own, (unsigned long long)d.a, d.a / 6325.56, (int)(d.b & 0xff)); } }
}
