// Read-only: for the air bases of the player that hold an eligible wing: base+0x60 key words and the +0x78 words of their wings, to match wing -> base.
#include <set>
#include "mk_magazine.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    uintptr_t mgr = env->mgr, sl = env->slide; if (!mgr) return; std::set<uintptr_t> elig; uint64_t ua = 0; int un = 0; mag::rd(mgr + 0xc8, &ua, 8); mag::rd(mgr + 0xd4, &un, 4);
    for (int i = 0; i < un && mag::ptr_like(ua); i++) { uint32_t u[4] = {0, 0, 0, 0}; if (!mag::rd(ua + 16 * (uint64_t)i, u, 16)) continue; uintptr_t w = (uintptr_t)((mag::lookup_fn)(uintptr_t)(0x10280ef30 + sl))(u + 2); if (w > 0x10) elig.insert(w - 0x10); }
    int pc = mk::player_country(); void *cp = ((mag::country_fn)(uintptr_t)(0x101277ac0 + sl))(&pc); void *cont = ((mag::container_fn)(uintptr_t)(0x1012553d0 + sl))(cp); uint64_t arr = 0; int n = 0; mag::rd((uintptr_t)cont + 0x28, &arr, 8); mag::rd((uintptr_t)cont + 0x28 + 0xc, &n, 4); int shown = 0;
    for (int i = 0; i < n && shown < 6; i++) { uint64_t b = 0, land = 0; mag::rd(arr + 8 * (uint64_t)i, &b, 8); if (!mag::ptr_like(b)) continue; mag::rd(b + 0x68, &land, 8); std::vector<mag::Wing> w; mag::base_wings(b, w, true); for (auto &x : w) if (elig.count(x.wp)) { uint32_t bk[4] = {0, 0, 0, 0}, wk[2] = {0, 0}; mag::rd(b + 0x58, bk, 16); mag::rd(x.wp + 0x78, wk, 8); mk_log("INJ WB2 base %p land %d key@58 %x %x %x %x  wing %p key@78 %x %x", (void *)b, land != 0, bk[0], bk[1], bk[2], bk[3], (void *)x.wp, wk[0], wk[1]); shown++; break; } }
}
