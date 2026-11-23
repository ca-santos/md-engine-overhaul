// Read-only: does a wing keep a reference KEY of its air base? For wings of the player's ship bases, every 8-byte slot of the wing (0..0x800) with two plausible 32-bit values is looked up with FUN_10280ef30 and compared with the base pointer.
#include <map>
#include "mk_magazine.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    uintptr_t sl = env->slide; int tag = mk::player_country(); void *cp = ((mag::country_fn)(uintptr_t)(0x101277ac0 + sl))(&tag); void *cont = ((mag::container_fn)(uintptr_t)(0x1012553d0 + sl))(cp);
    uint64_t arr = 0; int n = 0; mag::rd((uintptr_t)cont + 0x28, &arr, 8); mag::rd((uintptr_t)cont + 0x28 + 0xc, &n, 4); std::map<int, int> hits; int wings = 0;
    for (int i = 0; i < n && wings < 12; i++) { uint64_t base = 0; if (!mag::rd(arr + 8 * (uint64_t)i, &base, 8) || !mag::ptr_like(base)) continue; std::vector<mag::Wing> w; mag::base_wings((uintptr_t)base, w, false);
        for (auto &x : w) { if (wings >= 12) break; wings++; for (int off = 0; off < 0x800; off += 4) { uint32_t k[2] = {0, 0}; if (!mag::rd(x.wp + off, k, 8)) continue; if (k[0] == 0 && k[1] == 0) continue; if (k[0] > 5000000 || k[1] > 100000000) continue;
                uintptr_t o = (uintptr_t)((mag::lookup_fn)(uintptr_t)(0x10280ef30 + sl))(k); if (o && (o == base || o == base + 0x10 || o - 0x10 == base)) hits[off]++; } } }
    mk_log("INJ wingbase2: %d wings", wings); for (auto &kv : hits) mk_log("INJ wingbase2:   key to the base at wing+0x%x in %d wings", kv.first, kv.second);
}
