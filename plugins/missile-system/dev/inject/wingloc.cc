// Read-only: qwords of wing+0x78..0xd0 (the location block at +0x88: type via FUN_10002c7d0, region at +0x88+0x30) for eligible wings, with the base that holds them when the country container knows it (+0x68 state / province, +0x60).
#include <set>
#include <map>
#include "mk_magazine.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    uintptr_t mgr = env->mgr, sl = env->slide; if (!mgr) return; uint64_t ua = 0; int un = 0; mag::rd(mgr + 0xc8, &ua, 8); mag::rd(mgr + 0xd4, &un, 4); std::map<uintptr_t, uintptr_t> inbase;
    int pc = mk::player_country(); void *cp = ((mag::country_fn)(uintptr_t)(0x101277ac0 + sl))(&pc); void *cont = ((mag::container_fn)(uintptr_t)(0x1012553d0 + sl))(cp); uint64_t arr = 0; int n = 0; mag::rd((uintptr_t)cont + 0x28, &arr, 8); mag::rd((uintptr_t)cont + 0x28 + 0xc, &n, 4);
    for (int i = 0; i < n; i++) { uint64_t b = 0; mag::rd(arr + 8 * (uint64_t)i, &b, 8); if (!mag::ptr_like(b)) continue; std::vector<mag::Wing> w; mag::base_wings(b, w, true); for (auto &x : w) inbase[x.wp] = b; }
    std::map<std::pair<uint64_t, long>, int> hist; int shown = 0;
    for (int i = 0; i < un && mag::ptr_like(ua); i++) { uint32_t u[4] = {0, 0, 0, 0}; if (!mag::rd(ua + 16 * (uint64_t)i, u, 16)) continue; uintptr_t w = (uintptr_t)((mag::lookup_fn)(uintptr_t)(0x10280ef30 + sl))(u + 2); if (w <= 0x10) continue; w -= 0x10;
        long ty = ((long (*)(uintptr_t))(uintptr_t)(0x10002c7d0 + sl))(w + 0x88); uint64_t q[14]; mag::rd(w + 0x78, q, 112); uint64_t reg = q[(0x88 + 0x30 - 0x78) / 8]; hist[{reg, ty}]++;
        if (shown < 8 && (i % 11 == 0 || inbase.count(w))) { shown++; uintptr_t b = inbase.count(w) ? inbase[w] : 0; uint64_t b68 = 0, b58[4] = {0, 0, 0, 0}; if (b) { mag::rd(b + 0x68, &b68, 8); mag::rd(b + 0x58, b58, 32); }
            mk_log("INJ WL #%d wing %p type %ld q78..: %llx %llx %llx %llx %llx %llx %llx %llx %llx %llx base %p (+68 %llx)", i, (void *)w, ty, (unsigned long long)q[0], (unsigned long long)q[1], (unsigned long long)q[2], (unsigned long long)q[3], (unsigned long long)q[4], (unsigned long long)q[5], (unsigned long long)q[6], (unsigned long long)q[7], (unsigned long long)q[8], (unsigned long long)q[9], (void *)b, (unsigned long long)b68); } }
    for (auto &kv : hist) mk_log("INJ WL region %llx type %ld : %d wings", (unsigned long long)kv.first.first, kv.first.second, kv.second);
}
