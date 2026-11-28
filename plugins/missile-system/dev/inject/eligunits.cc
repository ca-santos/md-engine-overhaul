// Read-only: the eligible units of the raid shown in the setup window (mgr+0xc8, 16 bytes each, wing key at +8): wing, equipment of the wing, where the wing's base key leads (land base / ship), missile or not.
#include "mk_magazine.h"
#include "mk_strike.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    uintptr_t mgr = env->mgr, sl = env->slide; if (!mgr) { mk_log("INJ ELIG no raid manager"); return; }
    int step = -1; uint64_t type = 0; mag::rd(mgr + 0x48, &step, 4); mag::rd(mgr + 0x50, &type, 8); mk_log("INJ ELIG step %d type '%s'", step, strike::type_name((uintptr_t)type).c_str());
    uint64_t uarr = 0; int un = 0; mag::rd(mgr + 0xc8, &uarr, 8); mag::rd(mgr + 0xd4, &un, 4); mk_log("INJ ELIG %d units, array %p", un, (void *)uarr);
    for (int i = 0; i < un && i < 200 && mag::ptr_like(uarr); i++) { uint32_t u[4] = {0, 0, 0, 0}; if (!mag::rd(uarr + 16 * (uint64_t)i, u, 16)) continue;
        uintptr_t wp = (uintptr_t)((mag::lookup_fn)(uintptr_t)(0x10280ef30 + sl))(u + 2); if (wp > 0x10) wp -= 0x10; if (!mag::ptr_like(wp)) { mk_log("INJ ELIG #%d no wing (key %x %x)", i, u[2], u[3]); continue; }
        uint32_t key[2] = {0, 0}; mag::rd(wp + 0x78, key, 8); uintptr_t o = (key[0] || key[1]) ? (uintptr_t)((mag::lookup_fn)(uintptr_t)(0x10280ef30 + sl))(key) : 0; uint64_t land = 0, ab = 0; int cnt = 0; mag::rd(wp + 0x74, &cnt, 4);
        if (mag::ptr_like(o)) { mag::rd(o + 0x68, &land, 8); mag::rd(o + 0x6f8, &ab, 8); }
        uint64_t arr = 0; int ec = 0; mag::rd(wp + 0x1c8 + 0x20, &arr, 8); mag::rd(wp + 0x1c8 + 0x2c, &ec, 4); std::string eq; for (int e = 0; e < ec && e < 6 && mag::ptr_like(arr); e++) { uint64_t v = 0; int64_t am = 0; mag::rd(arr + 16 * (uint64_t)e, &v, 8); mag::rd(arr + 16 * (uint64_t)e + 8, &am, 8); eq += " [" + mag::variant_name((uintptr_t)v) + " x" + std::to_string((am + 50000) / 100000) + (strike::is_missile((uintptr_t)v) ? " MISSILE" : " plane?") + "]"; }
        mk_log("INJ ELIG #%d wing %p count %d key-> %p land %p +6f8 %p equip:%s", i, (void *)wp, cnt, (void *)o, (void *)land, (void *)ab, eq.c_str()); }
    mk_log("INJ ELIG done");
}
