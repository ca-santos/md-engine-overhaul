// Debug: stage by stage reading of the land bases of the player's country (why base_wings finds no SAM wing there).
#include <set>
#include <map>
#include "mk_magazine.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    int pc = mk::player_country(); uintptr_t sl = env->slide; void *cp = ((mag::country_fn)(uintptr_t)(0x101277ac0 + sl))(&pc); void *cont = ((mag::container_fn)(uintptr_t)(0x1012553d0 + sl))(cp);
    uint64_t arr = 0; int nb = 0; mag::rd((uintptr_t)cont + 0x28, &arr, 8); mag::rd((uintptr_t)cont + 0x28 + 0xc, &nb, 4); const uint64_t VP = 0x1034ac6c0ULL + sl; mk_log("INJ samdbg: slide %llx mk_slide %llx", (unsigned long long)sl, (unsigned long long)mk_slide());
    { uint64_t base = 0x60001f9b0480ULL; std::vector<mag::Wing> w; mag::base_wings((uintptr_t)base, w, false); mk_log("INJ samdbg: SAM base %p: base_wings returned %zu records", (void *)base, w.size()); for (size_t k = 0; k < w.size() && k < 5; k++) mk_log("INJ samdbg:   wing %p equip %p count %d key %s", (void *)w[k].wp, (void *)w[k].equip, w[k].count, [](uintptr_t v) { uint64_t arch = 0, sp = 0; static char key[64]; memset(key, 0, sizeof key); if (mag::rd(v + 0x3e0, &arch, 8) && mag::ptr_like(arch) && mag::rd(arch + 0x20, &sp, 8) && mag::ptr_like(sp)) mag::rd(sp, key, 63); return (const char *)key; }(w[k].equip)); }
    int shown = 0; for (int i = 0; i < nb && shown < 4; i++) { uint64_t base = 0; mag::rd(arr + 8 * (uint64_t)i, &base, 8); uint64_t prov = 0; mag::rd(base + 0x68, &prov, 8); if (!prov) continue; shown++;
        uint64_t slots = 0; int sc = 0; mag::rd(base + 0x30, &slots, 8); mag::rd(base + 0x3c, &sc, 4); mk_log("INJ samdbg: land base %p slots %p count %d", (void *)base, (void *)slots, sc);
        int pools = 0, wings = 0; for (int k = 0; k < sc && k < 64; k++) { uint64_t cc = 0; mag::rd(slots + 8 * (uint64_t)k, &cc, 8); uint64_t pd = 0; int pn = 0; mag::rd(cc + 0xb8, &pd, 8); mag::rd(cc + 0xc4, &pn, 4); for (int pi = 0; pi < pn && pi < 16; pi++) { uint64_t pool = 0, vt = 0; mag::rd(pd + 8 * (uint64_t)pi, &pool, 8); mag::rd(pool, &vt, 8); pools++; if (vt == VP) { uint64_t wd = 0; int wn = 0; mag::rd(pool + 0x28, &wd, 8); mag::rd(pool + 0x34, &wn, 4); wings += wn; mk_log("INJ samdbg:   slot %d pool %d vt ok wings %d", k, pi, wn); } else if (pools < 4) mk_log("INJ samdbg:   slot %d pool %d vtable %llx (expected %llx)", k, pi, (unsigned long long)vt, (unsigned long long)VP); } }
        std::vector<mag::Wing> w; mag::base_wings((uintptr_t)base, w, false); mk_log("INJ samdbg:   pools %d wings %d, base_wings returned %zu", pools, wings, w.size()); }
}
