// Read-only: histogram of the pool vtables (slot+0xb8 array of pools) and wing counts over all air bases of the player, land and ship separately (mag::base_wings only reads pools whose vtable is 0x1034ac6c0).
#include <map>
#include "mk_magazine.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    uintptr_t sl = env->slide; int pc = mk::player_country(); void *cp = ((mag::country_fn)(uintptr_t)(0x101277ac0 + sl))(&pc); void *cont = ((mag::container_fn)(uintptr_t)(0x1012553d0 + sl))(cp); uint64_t arr = 0; int n = 0; mag::rd((uintptr_t)cont + 0x28, &arr, 8); mag::rd((uintptr_t)cont + 0x28 + 0xc, &n, 4);
    std::map<std::pair<int, uint64_t>, std::pair<int, long>> h; int landb = 0, landw = 0;
    for (int i = 0; i < n; i++) { uint64_t b = 0, land = 0, slots = 0; int sc = 0; mag::rd(arr + 8 * (uint64_t)i, &b, 8); if (!mag::ptr_like(b)) continue; mag::rd(b + 0x68, &land, 8); mag::rd(b + 0x30, &slots, 8); mag::rd(b + 0x3c, &sc, 4); if (land) landb++; if (!mag::ptr_like(slots) || sc < 1 || sc > 4096) continue;
        for (int k = 0; k < sc; k++) { uint64_t cc = 0, pd = 0; int pn = 0; mag::rd(slots + 8 * (uint64_t)k, &cc, 8); if (!mag::ptr_like(cc) || !mag::rd(cc + 0xb8, &pd, 8) || !mag::rd(cc + 0xc4, &pn, 4) || pn < 1 || pn > 16 || !mag::ptr_like(pd)) continue;
            for (int q = 0; q < pn; q++) { uint64_t pool = 0, vt = 0; int wn = 0; mag::rd(pd + 8 * (uint64_t)q, &pool, 8); if (!mag::ptr_like(pool) || !mag::rd(pool, &vt, 8)) continue; mag::rd(pool + 0x34, &wn, 4); auto &e = h[{land != 0, vt - sl}]; e.first++; e.second += wn; if (land) landw += wn; } } }
    for (auto &kv : h) mk_log("INJ POOLVT land %d vtable %llx : %d pools, %ld wings", kv.first.first, (unsigned long long)kv.first.second, kv.second.first, kv.second.second);
    mk_log("INJ POOLVT bases %d land %d");
}
