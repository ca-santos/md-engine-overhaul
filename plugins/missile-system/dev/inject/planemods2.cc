// Read-only (Phase 0): module table of an aircraft variant (FUN_1011fb350: sorted array at variant+0xa8, count +0xb4, entries {int slot token, pad, module*}; slot definitions at type+0x60 (0x40 bytes each, token at +8, count at type+0x6c), type = *(variant+0x3e0)).
// The variant named by /private/tmp/nf_planes_arg (default B-52H) among the eligible wings of the open raid. Names of tokens through FUN_102c02710(id) (std::string of a token).
#include <string.h>
#include "mk_magazine.h"
#include "nf_inject.h"
static std::string tok(uintptr_t sl, int id) { if (id <= 0) return ""; uintptr_t sp = ((uintptr_t (*)(int))(uintptr_t)(0x102c02710 + sl))(id); return mag::ptr_like(sp) ? mag::read_std_string(sp) : ""; }
extern "C" void nf_inject_main(const NfEnv *env) {
    uintptr_t mgr = env->mgr, sl = env->slide; if (!mgr) return; char want[64] = "B-52H"; if (FILE *f = fopen("/private/tmp/nf_planes_arg", "r")) { if (fgets(want, 63, f)) { size_t n = strlen(want); while (n && (want[n - 1] == '\n' || want[n - 1] == ' ')) want[--n] = 0; } fclose(f); }
    uint64_t ua = 0; int un = 0; mag::rd(mgr + 0xc8, &ua, 8); mag::rd(mgr + 0xd4, &un, 4);
    for (int i = 0; i < un && mag::ptr_like(ua); i++) { uint32_t u[4] = {0, 0, 0, 0}; if (!mag::rd(ua + 16 * (uint64_t)i, u, 16)) continue; uintptr_t w = (uintptr_t)((mag::lookup_fn)(uintptr_t)(0x10280ef30 + sl))(u + 2); if (w <= 0x10) continue; w -= 0x10;
        uint64_t ea = 0; int ec = 0; mag::rd(w + 0x1c8 + 0x20, &ea, 8); mag::rd(w + 0x1c8 + 0x2c, &ec, 4); for (int e = 0; e < ec && e < 8 && mag::ptr_like(ea); e++) { uint64_t v = 0; int64_t am = 0; mag::rd(ea + 16 * (uint64_t)e, &v, 8); mag::rd(ea + 16 * (uint64_t)e + 8, &am, 8); if (!mag::ptr_like(v) || am <= 0) continue; std::string nm = mag::variant_name((uintptr_t)v); if (nm.find(want) == std::string::npos) continue;
            uint64_t type = 0, slots = 0, tab = 0; int ns = 0, nmod = 0; mag::rd(v + 0x3e0, &type, 8); mag::rd(type + 0x60, &slots, 8); mag::rd(type + 0x6c, &ns, 4); mag::rd(v + 0xa8, &tab, 8); mag::rd(v + 0xb4, &nmod, 4);
            mk_log("INJ MOD2 variant %p '%s': type %p with %d slot(s), %d module(s) in the table %p", (void *)v, nm.c_str(), (void *)type, ns, nmod, (void *)tab);
            for (int s = 0; s < ns && s < 40 && mag::ptr_like(slots); s++) { int id = 0; uint64_t q[8]; mag::rd(slots + 0x40 * (uint64_t)s + 8, &id, 4); mag::rd(slots + 0x40 * (uint64_t)s, q, 64); mk_log("INJ MOD2 slot %d: token %d '%s' raw %llx %llx %llx %llx %llx %llx %llx %llx", s, id, tok(sl, id).c_str(), (unsigned long long)q[0], (unsigned long long)q[1], (unsigned long long)q[2], (unsigned long long)q[3], (unsigned long long)q[4], (unsigned long long)q[5], (unsigned long long)q[6], (unsigned long long)q[7]); }
            for (int m = 0; m < nmod && m < 40 && mag::ptr_like(tab); m++) { int sid = 0; uint64_t mp = 0; mag::rd(tab + 16 * (uint64_t)m, &sid, 4); mag::rd(tab + 16 * (uint64_t)m + 8, &mp, 8); uint64_t q[8] = {0}; if (mag::ptr_like(mp)) mag::rd(mp, q, 64); int mid = 0; if (mag::ptr_like(mp)) mag::rd(mp + 8, &mid, 4);
                mk_log("INJ MOD2 module %d: slot token %d '%s' -> %p: +8 token %d '%s' raw %llx %llx %llx %llx %llx %llx %llx %llx", m, sid, tok(sl, sid).c_str(), (void *)mp, mid, tok(sl, mid).c_str(), (unsigned long long)q[0], (unsigned long long)q[1], (unsigned long long)q[2], (unsigned long long)q[3], (unsigned long long)q[4], (unsigned long long)q[5], (unsigned long long)q[6], (unsigned long long)q[7]); }
            return; } }
    mk_log("INJ MOD2 no variant named like '%s'", want);
}
