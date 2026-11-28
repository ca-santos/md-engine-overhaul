// Read-only (Phase 0): stat slots (variant+0x108+8*i, x1e5) and the pointer-looking words of variant+0x3c0..0x5c0 for one variant of every distinct aircraft type among the eligible wings of the open raid
// (to find the aircraft range slot and where the designer modules are stored). Missiles use slot 43 for range.
#include <set>
#include "mk_magazine.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    uintptr_t mgr = env->mgr, sl = env->slide; if (!mgr) return; uint64_t ua = 0; int un = 0; mag::rd(mgr + 0xc8, &ua, 8); mag::rd(mgr + 0xd4, &un, 4); std::set<uintptr_t> done; int shown = 0;
    for (int i = 0; i < un && shown < 5 && mag::ptr_like(ua); i++) { uint32_t u[4] = {0, 0, 0, 0}; if (!mag::rd(ua + 16 * (uint64_t)i, u, 16)) continue; uintptr_t w = (uintptr_t)((mag::lookup_fn)(uintptr_t)(0x10280ef30 + sl))(u + 2); if (w <= 0x10) continue; w -= 0x10;
        uint64_t ea = 0; int ec = 0; mag::rd(w + 0x1c8 + 0x20, &ea, 8); mag::rd(w + 0x1c8 + 0x2c, &ec, 4); for (int e = 0; e < ec && e < 8 && mag::ptr_like(ea); e++) { uint64_t v = 0; int64_t am = 0; mag::rd(ea + 16 * (uint64_t)e, &v, 8); mag::rd(ea + 16 * (uint64_t)e + 8, &am, 8); if (!mag::ptr_like(v) || am <= 0 || !done.insert((uintptr_t)v).second) continue; shown++;
            std::string s; for (int k = 0; k < 90; k++) { int64_t x = 0; mag::rd(v + 0x108 + 8 * (uint64_t)k, &x, 8); if (x) { char t[48]; snprintf(t, sizeof t, " s%d=%.2f", k, x / 1e5); s += t; } }
            mk_log("INJ STATS %s:%s", mag::variant_name((uintptr_t)v).c_str(), s.c_str());
            std::string q; for (int k = 0x3c0; k < 0x5c0; k += 8) { uint64_t x = 0; mag::rd(v + k, &x, 8); if (mag::ptr_like(x)) { char t[48]; snprintf(t, sizeof t, " +%x:%llx", k, (unsigned long long)x); q += t; } }
            mk_log("INJ STATS ptrs of %s:%s", mag::variant_name((uintptr_t)v).c_str(), q.c_str()); break; } }
}
