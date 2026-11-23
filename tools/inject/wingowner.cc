// Read-only: where does an air wing keep its country tag? Scans wings of the player (tag from mk::player_country) and of country 139 for 4-byte values equal to the tag and prints the offsets common to every wing.
#include <set>
#include <map>
#include "mk_magazine.h"
#include "nf_inject.h"
static void wings_of(int tag, uintptr_t sl, std::vector<uintptr_t> &out, int max) {
    void *cp = ((mag::country_fn)(uintptr_t)(0x101277ac0 + sl))(&tag); if (!cp) return; void *cont = ((mag::container_fn)(uintptr_t)(0x1012553d0 + sl))(cp); if (!cont) return;
    uint64_t arr = 0; int n = 0; mag::rd((uintptr_t)cont + 0x28, &arr, 8); mag::rd((uintptr_t)cont + 0x28 + 0xc, &n, 4);
    for (int i = 0; i < n && i < 20000 && (int)out.size() < max; i++) { uint64_t base = 0; if (!mag::rd(arr + 8 * (uint64_t)i, &base, 8) || !mag::ptr_like(base)) continue; std::vector<mag::Wing> w; mag::base_wings((uintptr_t)base, w, true); for (auto &x : w) if ((int)out.size() < max) out.push_back(x.wp); }
}
extern "C" void nf_inject_main(const NfEnv *env) {
    int pc = mk::player_country(); int tags[2] = {pc, 139};
    for (int t : tags) { void *cp_t = ((mag::country_fn)(uintptr_t)(0x101277ac0 + env->slide))(&t); std::vector<uintptr_t> w; wings_of(t, env->slide, w, 40); std::map<int, int> hits; int n = 0;
        for (uintptr_t wp : w) { n++; for (int off = 0; off < 0x800; off += 4) { int v = 0; if (mag::rd(wp + off, &v, 4) && v == t) hits[off]++; } for (int off = 0; off < 0x800; off += 8) { uint64_t q = 0; if (mag::rd(wp + off, &q, 8) && q == (uint64_t)(uintptr_t)cp_t) hits[100000 + off]++; } }
        std::string s; for (auto &kv : hits) if (kv.second == n) s += " 0x" + std::to_string(kv.first) + "(hex?)"; mk_log("INJ wingowner: tag %d: %d wings scanned", t, n);
        for (auto &kv : hits) if (kv.second >= n * 9 / 10) mk_log("INJ wingowner:   tag %d %s at wing+0x%x in %d of %d wings", t, kv.first >= 100000 ? "COUNTRY POINTER" : "int", kv.first >= 100000 ? kv.first - 100000 : kv.first, kv.second, n); }
}
