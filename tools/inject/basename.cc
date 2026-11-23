// Read-only: strings of the land air bases of the player (direct or one pointer away, first 0x300 bytes), to find a name for a land launcher in the panel; and the strategic region of the base province (*(prov+0xc8)).
#include "mk_magazine.h"
#include "nf_inject.h"
static bool printable(const std::string &s) { if (s.size() < 3 || s.size() > 60) return false; for (unsigned char c : s) if (c < 32 || c > 126) return false; return true; }
extern "C" void nf_inject_main(const NfEnv *env) {
    uintptr_t sl = env->slide; int pc = mk::player_country(); void *cp = ((mag::country_fn)(uintptr_t)(0x101277ac0 + sl))(&pc); void *cont = ((mag::container_fn)(uintptr_t)(0x1012553d0 + sl))(cp);
    uint64_t arr = 0; int n = 0; mag::rd((uintptr_t)cont + 0x28, &arr, 8); mag::rd((uintptr_t)cont + 0x28 + 0xc, &n, 4); int shown = 0;
    for (int i = 0; i < n && shown < 3; i++) { uint64_t base = 0, prov = 0; mag::rd(arr + 8 * (uint64_t)i, &base, 8); mag::rd(base + 0x68, &prov, 8); if (!prov) continue; shown++; uint64_t reg = 0; mag::rd(prov + 0xc8, &reg, 8); int pid = -1; mag::rd(prov + 0x9c, &pid, 4);
        typedef uintptr_t (*f1)(uintptr_t); uintptr_t pv = ((f1)(uintptr_t)(0x1009e8030 + sl))((uintptr_t)base); uint64_t reg2 = 0; int pid2 = -1, own2 = -1; if (mag::ptr_like(pv)) { mag::rd(pv + 0xc8, &reg2, 8); mag::rd(pv + 0x9c, &pid2, 4); mag::rd(pv + 0x188, &own2, 4); }
        mk_log("INJ basename: land base %p base+0x68 %p; FUN_1009e8030(base) = %p id %d owner %d region %p", (void *)base, (void *)prov, (void *)pv, pid2, own2, (void *)reg2);
        for (int off = 0; off < 0x300; off += 8) { std::string s = mag::read_std_string(base + off); if (printable(s)) mk_log("INJ basename:   +0x%x \"%s\"", off, s.c_str()); uint64_t p = 0; if (mag::rd(base + off, &p, 8) && mag::ptr_like(p)) for (int o2 : {0, 8, 0x10, 0x18, 0x20, 0x28, 0x30, 0x58}) { std::string t = mag::read_std_string(p + o2); if (printable(t)) { mk_log("INJ basename:   +0x%x -> +0x%x \"%s\"", off, o2, t.c_str()); break; } } } }
}
