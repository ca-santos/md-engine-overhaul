// Read-only: where does a CAirWing keep its own reference key {u32 type, u32 id}? The raid unit entries of the game's eligible list hold {division key, wing key}; the wing key resolves with FUN_10280ef30(key) to wing+0x10.
// For aircraft wings of the player (pools of the flat list container+0x58): every 4-byte-aligned offset in [wing-0x20, wing+0x80) whose u32 equals the type word seen in the game's unit keys (69) and whose pair resolves back to wing+0x10 is printed.
#include <map>
#include "mk_magazine.h"
#include "nf_inject.h"
extern "C" void nf_inject_main(const NfEnv *env) {
    uintptr_t sl = env->slide; int pc = mk::player_country(); void *cp = ((mag::country_fn)(uintptr_t)(0x101277ac0 + sl))(&pc); void *cont = ((mag::container_fn)(uintptr_t)(0x1012553d0 + sl))(cp); if (!cont) return;
    uint64_t parr = 0; int pn = 0; mag::rd((uintptr_t)cont + 0x58, &parr, 8); mag::rd((uintptr_t)cont + 0x64, &pn, 4); std::map<int, int> hits; int tested = 0, found = 0;
    for (int i = 0; i < pn && tested < 40; i++) { uint64_t p = 0, wd = 0; int wn = 0; if (!mag::rd(parr + 8 * (uint64_t)i, &p, 8) || !mag::rd(p + 0x28, &wd, 8) || !mag::rd(p + 0x34, &wn, 4) || wn < 1 || !mag::ptr_like(wd)) continue;
        uint64_t w = 0; if (!mag::rd(wd, &w, 8) || !mag::ptr_like(w)) continue; tested++; for (int off = -0x20; off < 0x80; off += 4) { uint32_t k[2] = {0, 0}; if (!mag::rd(w + off, k, 8) || k[0] != 69) continue; uintptr_t o = (uintptr_t)((mag::lookup_fn)(uintptr_t)(0x10280ef30 + sl))(k); if (o == w + 0x10) { hits[off]++; found++; if (found <= 4) mk_log("INJ WKEY wing %p: key {%u, %u} at wing%+d resolves to wing+0x10", (void *)w, k[0], k[1], off); } } }
    for (auto &kv : hits) mk_log("INJ WKEY offset %+d: %d of %d wings", kv.first, kv.second, tested); mk_log("INJ WKEY done: %d wings tested, %d hits", tested, found);
}
