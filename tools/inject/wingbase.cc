// Read-only: where does a wing keep a pointer to its air base? For wings found through the bases of a country (container+0x28) it scans the first 0x800 bytes of each wing for the base pointer (also base+0x10 and the ship pointer) and prints the offsets common to most wings.
#include <stdio.h>
#include <map>
#include "mk_magazine.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    uintptr_t sl = env->slide; int tags[2] = {mk::player_country(), 139};
    for (int tag : tags) { void *cp = ((mag::country_fn)(uintptr_t)(0x101277ac0 + sl))(&tag); if (!cp) continue; void *cont = ((mag::container_fn)(uintptr_t)(0x1012553d0 + sl))(cp); if (!cont) continue; uint64_t arr = 0; int n = 0; mag::rd((uintptr_t)cont + 0x28, &arr, 8); mag::rd((uintptr_t)cont + 0x28 + 0xc, &n, 4);
        std::map<int, int> hits; int wings = 0;
        for (int i = 0; i < n && i < 20000 && wings < 60; i++) { uint64_t base = 0; if (!mag::rd(arr + 8 * (uint64_t)i, &base, 8) || !mag::ptr_like(base)) continue; std::vector<mag::Wing> w; mag::base_wings((uintptr_t)base, w, false);
            for (auto &x : w) { wings++; for (int off = 0; off < 0x800; off += 8) { uint64_t q = 0; if (mag::rd(x.wp + off, &q, 8) && q == base) hits[off]++; } } }
        mk_log("INJ wingbase: tag %d: %d wings scanned", tag, wings); for (auto &kv : hits) if (kv.second * 10 >= wings * 8) mk_log("INJ wingbase:   base pointer at wing+0x%x in %d of %d wings", kv.first, kv.second, wings); }
}
