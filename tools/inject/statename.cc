// Read-only: finds how to get the name of the state of a land base. province = FUN_1009e8030(base); the states of the region of the province are in the array region+0x60 (count +0x68); looks for a province field that points to one of them,
// then for an int field of the state whose "STATE_<value>" localisation differs from the key, and prints the localised names.
#include <set>
#include "mk_magazine.h"
#include "nf_inject.h"
static std::string loc(uintptr_t sl, const char *key) { alignas(16) unsigned char buf[64] = {0}; ((void (*)(void *, const char *, uintptr_t, uintptr_t))(uintptr_t)(0x10281c840 + sl))(buf, key, 0, 0); std::string s; if (buf[0] & 1) { uint64_t n = *(uint64_t *)(buf + 8); const char *p = *(const char **)(buf + 16); s.assign(p, n > 80 ? 80 : n); } else s.assign((const char *)buf + 1, buf[0] >> 1); return s; }
extern "C" void nf_inject_main(const NfEnv *env) {
    uintptr_t sl = env->slide; int pc = mk::player_country(); void *cp = ((mag::country_fn)(uintptr_t)(0x101277ac0 + sl))(&pc); void *cont = ((mag::container_fn)(uintptr_t)(0x1012553d0 + sl))(cp);
    uint64_t arr = 0; int n = 0; mag::rd((uintptr_t)cont + 0x28, &arr, 8); mag::rd((uintptr_t)cont + 0x28 + 0xc, &n, 4); int shown = 0;
    for (int i = 0; i < n && shown < 2; i++) { uint64_t base = 0, p68 = 0; mag::rd(arr + 8 * (uint64_t)i, &base, 8); mag::rd(base + 0x68, &p68, 8); if (!p68) continue; shown++;
        typedef uintptr_t (*f1)(uintptr_t); uintptr_t prov = ((f1)(uintptr_t)(0x1009e8030 + sl))((uintptr_t)base); uint64_t reg = 0; mag::rd(prov + 0xc8, &reg, 8); uint64_t sa = 0; int sc = 0; mag::rd(reg + 0x60, &sa, 8); mag::rd(reg + 0x68, &sc, 4);
        std::set<uint64_t> states; for (int k = 0; k < sc && k < 64; k++) { uint64_t st = 0; mag::rd(sa + 8 * (uint64_t)k, &st, 8); states.insert(st); }
        mk_log("INJ statename: base %p province %p region %p with %d states", (void *)base, (void *)prov, (void *)reg, sc);
        for (int off = 0; off < 0x400; off += 8) { uint64_t q = 0; if (mag::rd(prov + off, &q, 8) && states.count(q)) { mk_log("INJ statename:   province+0x%x points to a state of its region (%p)", off, (void *)q);
                for (int so = 0; so < 0x300; so += 4) { int v = 0; if (!mag::rd(q + so, &v, 4) || v < 1 || v > 20000) continue; char key[32]; snprintf(key, sizeof key, "STATE_%d", v); std::string s = loc(sl, key); if (s != key && !s.empty()) mk_log("INJ statename:     state+0x%x = %d -> \"%s\"", so, v, s.c_str()); } } } }
}
