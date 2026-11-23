// Prints the stat slots (variant+0x108+8*slot, x1e5) of the first SAM variant found on the player's land air bases, to find the slot of air_attack, agility and speed.
#include "mk_magazine.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    int pc = mk::player_country(); uintptr_t sl = env->slide; if (pc <= 0) return;
    void *cp = ((mag::country_fn)(uintptr_t)(0x101277ac0 + sl))(&pc); if (!cp) return; void *cont = ((mag::container_fn)(uintptr_t)(0x1012553d0 + sl))(cp); if (!cont) return;
    uint64_t arr = 0; int n = 0; mag::rd((uintptr_t)cont + 0x28, &arr, 8); mag::rd((uintptr_t)cont + 0x28 + 0xc, &n, 4); const uint64_t VP = 0x1034ac6c0ULL + sl;
    for (int i = 0; i < n && i < 20000; i++) { uint64_t base = 0; if (!mag::rd(arr + 8 * (uint64_t)i, &base, 8) || !mag::ptr_like(base)) continue; uint64_t prov = 0; mag::rd(base + 0x68, &prov, 8); if (!prov) continue;
        uint64_t slots = 0; int sc = 0; if (!mag::rd(base + 0x30, &slots, 8) || !mag::rd(base + 0x3c, &sc, 4) || !mag::ptr_like(slots) || sc < 1 || sc > 4096) continue;
        for (int k = 0; k < sc; k++) { uint64_t cc = 0; if (!mag::rd(slots + 8 * (uint64_t)k, &cc, 8) || !mag::ptr_like(cc)) continue; uint64_t pd = 0; int pn = 0; if (!mag::rd(cc + 0xb8, &pd, 8) || !mag::rd(cc + 0xc4, &pn, 4) || pn < 1 || pn > 16 || !mag::ptr_like(pd)) continue;
            for (int pi = 0; pi < pn; pi++) { uint64_t pool = 0, vt = 0; if (!mag::rd(pd + 8 * (uint64_t)pi, &pool, 8) || !mag::ptr_like(pool) || !mag::rd(pool, &vt, 8) || vt != VP) continue; uint64_t wd = 0; int wn = 0; mag::rd(pool + 0x28, &wd, 8); mag::rd(pool + 0x34, &wn, 4); if (wn < 1 || !mag::ptr_like(wd)) continue;
                for (int w = 0; w < wn && w < 64; w++) { uint64_t wp = 0; int cnt = 0; if (!mag::rd(wd + 8 * (uint64_t)w, &wp, 8) || !mag::ptr_like(wp) || !mag::rd(wp + 0x74, &cnt, 4) || cnt <= 0) continue; uint64_t ea = 0; int ec = 0; mag::rd(wp + 0x1c8 + 0x20, &ea, 8); mag::rd(wp + 0x1c8 + 0x2c, &ec, 4); if (!mag::ptr_like(ea) || ec < 1) continue; uint64_t ep = 0; int64_t am = 0; for (int e = 0; e < ec && e < 64; e++) { uint64_t e1 = 0; int64_t a1 = 0; mag::rd(ea + 16 * (uint64_t)e, &e1, 8); mag::rd(ea + 16 * (uint64_t)e + 8, &a1, 8); if (mag::ptr_like(e1) && a1 > 0) { ep = e1; am = a1; break; } } if (!mag::ptr_like(ep) || am <= 0) continue;
                mk_log("INJ samslots: variant %s", mag::variant_name(ep).c_str()); for (int s = 0; s < 100; s++) { int64_t x = 0; mag::rd(ep + 0x108 + 8 * (uint64_t)s, &x, 8); if (x != 0) mk_log("INJ samslots:   slot %d = %.3f", s, x / 1e5); } return; } } } }
}
