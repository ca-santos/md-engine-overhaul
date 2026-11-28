// Read-only (Phase 0): decode variant+0x490..0x5c0 of the first aircraft variant whose name contains the text in /private/tmp/nf_planes_arg (default "B-52H"): qwords, and the C strings they point at (module names?).
#include <set>
#include <string.h>
#include "mk_magazine.h"
#include "nf_inject.h"
static std::string cstr(uint64_t a) { char b[64] = {0}; if (!mag::ptr_like(a) || !mag::rd(a, b, 63)) return ""; for (int i = 0; i < 63 && b[i]; i++) if ((unsigned char)b[i] < 32 || (unsigned char)b[i] > 126) return ""; return b; }
extern "C" void nf_inject_main(const NfEnv *env) {
    uintptr_t mgr = env->mgr, sl = env->slide; if (!mgr) return; char want[64] = "B-52H"; if (FILE *f = fopen("/private/tmp/nf_planes_arg", "r")) { if (fgets(want, 63, f)) { size_t n = strlen(want); while (n && (want[n - 1] == '\n' || want[n - 1] == ' ')) want[--n] = 0; } fclose(f); }
    uint64_t ua = 0; int un = 0; mag::rd(mgr + 0xc8, &ua, 8); mag::rd(mgr + 0xd4, &un, 4);
    for (int i = 0; i < un && mag::ptr_like(ua); i++) { uint32_t u[4] = {0, 0, 0, 0}; if (!mag::rd(ua + 16 * (uint64_t)i, u, 16)) continue; uintptr_t w = (uintptr_t)((mag::lookup_fn)(uintptr_t)(0x10280ef30 + sl))(u + 2); if (w <= 0x10) continue; w -= 0x10;
        uint64_t ea = 0; int ec = 0; mag::rd(w + 0x1c8 + 0x20, &ea, 8); mag::rd(w + 0x1c8 + 0x2c, &ec, 4); for (int e = 0; e < ec && e < 8 && mag::ptr_like(ea); e++) { uint64_t v = 0; int64_t am = 0; mag::rd(ea + 16 * (uint64_t)e, &v, 8); mag::rd(ea + 16 * (uint64_t)e + 8, &am, 8); if (!mag::ptr_like(v) || am <= 0) continue; std::string nm = mag::variant_name((uintptr_t)v); if (nm.find(want) == std::string::npos) continue;
            mk_log("INJ MODS variant %p '%s' (+0x3e0 type, +0x3f8 flags)", (void *)v, nm.c_str());
            for (uint64_t k = 0x490; k < 0x5c0; k += 8) { uint64_t x = 0; mag::rd(v + k, &x, 8); if (!x) continue; std::string s = cstr(x); char t[200]; snprintf(t, sizeof t, "INJ MODS +%llx: %llx %s", (unsigned long long)k, (unsigned long long)x, s.c_str()); if (k < 0x4a0 || x > 0x1000) mk_log("%s", t); else mk_log("%s", t); }
            // inline libc++-style strings: a std::string at v+k is also readable directly
            for (uint64_t k = 0x4a0; k < 0x5c0; k += 0x48) { char b[24] = {0}; mag::rd(v + k + 1, b, 22); uint64_t p = 0; mag::rd(v + k + 8, &p, 8); mk_log("INJ MODS entry +%llx inline '%s' / heap '%s'", (unsigned long long)k, b, cstr(p).c_str()); }
            return; } }
    mk_log("INJ MODS no variant named like '%s'", want);
}
