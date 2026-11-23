// Read-only: does an air wing keep a pointer to a province (its base province)? For the wings of one country (tag in /private/tmp/nf_country) from the air container pools, finds 8-byte slots of the wing whose value points to an object whose +0x188 is the owner tag (a province) and prints the offsets common to the wings.
#include <stdio.h>
#include <map>
#include "mk_magazine.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    int tag = 139; { FILE *f = fopen("/private/tmp/nf_country", "r"); if (f) { int t = 0; if (fscanf(f, "%d", &t) == 1 && t > 0) tag = t; fclose(f); } } uintptr_t sl = env->slide;
    void *cp = ((mag::country_fn)(uintptr_t)(0x101277ac0 + sl))(&tag); void *cont = ((mag::container_fn)(uintptr_t)(0x1012553d0 + sl))(cp); uint64_t pools = 0; int np = 0; mag::rd((uintptr_t)cont + 0x58, &pools, 8); mag::rd((uintptr_t)cont + 0x64, &np, 4);
    std::map<int, int> hits; std::map<int, uint64_t> sample; int wings = 0;
    for (int i = 0; i < np && i < 5000; i++) { uint64_t pool = 0; mag::rd(pools + 8 * (uint64_t)i, &pool, 8); if (!mag::ptr_like(pool)) continue; uint64_t wd = 0; int wn = 0; mag::rd(pool + 0x28, &wd, 8); mag::rd(pool + 0x34, &wn, 4); if (!mag::ptr_like(wd) || wn < 1 || wn > 5000) continue;
        for (int k = 0; k < wn; k++) { uint64_t wp = 0; int cnt = 0; if (!mag::rd(wd + 8 * (uint64_t)k, &wp, 8) || !mag::ptr_like(wp) || !mag::rd(wp + 0x74, &cnt, 4) || cnt <= 0) continue; wings++;
            for (int off = 0; off < 0x800; off += 8) { uint64_t q = 0; if (!mag::rd(wp + off, &q, 8) || !mag::ptr_like(q)) continue; int own = 0; if (mag::rd(q + 0x188, &own, 4) && own == tag) { hits[off]++; sample[off] = q; } } } }
    mk_log("INJ wingprov: tag %d: %d wings", tag, wings); for (auto &kv : hits) if (kv.second * 2 >= wings) { int pid = -1; mag::rd(sample[kv.first] + 0x9c, &pid, 4); mk_log("INJ wingprov:   province-like pointer at wing+0x%x in %d of %d wings (sample %p, id@+0x9c %d)", kv.first, kv.second, wings, (void *)sample[kv.first], pid); }
}
