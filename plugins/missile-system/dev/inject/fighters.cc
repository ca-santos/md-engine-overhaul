// Read-only: distinct aircraft variants held by any country (flat pool list of every country tag 1..420): name, type, range (stat slot 43), weapon slots and module names (variant+0xa8 table, slot tokens), filtered by substrings in /private/tmp/nf_planes_arg (comma separated, empty = all).
#include <set>
#include <map>
#include <string.h>
#include "mk_magazine.h"
#include "nf_inject.h"
static std::string tok(uintptr_t sl, int id) { if (id <= 0) return ""; uintptr_t sp = ((uintptr_t (*)(int))(uintptr_t)(0x102c02710 + sl))(id); return mag::ptr_like(sp) ? mag::read_std_string(sp) : ""; }
extern "C" void nf_inject_main(const NfEnv *env) {
    uintptr_t sl = env->slide; std::vector<std::string> filt; if (FILE *f = fopen("/private/tmp/nf_planes_arg", "r")) { char b[512] = {0}; if (fgets(b, 511, f)) { char *p = strtok(b, ",\n"); while (p) { filt.push_back(p); p = strtok(nullptr, ",\n"); } } fclose(f); }
    std::set<uintptr_t> seen; int printed = 0;
    for (int tag = 1; tag < 420; tag++) { int t = tag; void *cp = ((mag::country_fn)(uintptr_t)(0x101277ac0 + sl))(&t); if (!cp) continue; void *cont = ((mag::container_fn)(uintptr_t)(0x1012553d0 + sl))(cp); if (!cont) continue;
        uint64_t parr = 0; int pn = 0; mag::rd((uintptr_t)cont + 0x58, &parr, 8); mag::rd((uintptr_t)cont + 0x64, &pn, 4); if (pn < 1 || pn > 5000 || !mag::ptr_like(parr)) continue;
        for (int i = 0; i < pn; i++) { uint64_t p = 0, wd = 0; int wn = 0; if (!mag::rd(parr + 8 * (uint64_t)i, &p, 8) || !mag::ptr_like(p) || !mag::rd(p + 0x28, &wd, 8) || !mag::rd(p + 0x34, &wn, 4) || wn < 1 || wn > 4000 || !mag::ptr_like(wd)) continue;
            for (int k = 0; k < wn; k++) { uint64_t w = 0; if (!mag::rd(wd + 8 * (uint64_t)k, &w, 8) || !mag::ptr_like(w)) continue; uint64_t ea = 0; int ec = 0; mag::rd(w + 0x1c8 + 0x20, &ea, 8); mag::rd(w + 0x1c8 + 0x2c, &ec, 4); if (!mag::ptr_like(ea) || ec < 1 || ec > 64) continue;
                for (int e = 0; e < ec; e++) { uint64_t v = 0; int64_t am = 0; mag::rd(ea + 16 * (uint64_t)e, &v, 8); mag::rd(ea + 16 * (uint64_t)e + 8, &am, 8); if (!mag::ptr_like(v) || am <= 0 || !seen.insert((uintptr_t)v).second) continue;
                    std::string nm = mag::variant_name((uintptr_t)v); bool ok = filt.empty(); for (auto &s : filt) if (nm.find(s) != std::string::npos) ok = true; if (!ok) continue;
                    uint64_t type = 0, slots = 0, tab = 0; int ns = 0, nmod = 0; int64_t rng = 0; mag::rd(v + 0x3e0, &type, 8); if (!mag::ptr_like(type)) continue; mag::rd(type + 0x60, &slots, 8); mag::rd(type + 0x6c, &ns, 4); mag::rd(v + 0xa8, &tab, 8); mag::rd(v + 0xb4, &nmod, 4); mag::rd(v + 0x108 + 8 * 43, &rng, 8);
                    std::string mods; int wslots = 0; for (int m = 0; m < nmod && m < 40 && mag::ptr_like(tab); m++) { int sid = 0; uint64_t mp = 0; mag::rd(tab + 16 * (uint64_t)m, &sid, 4); mag::rd(tab + 16 * (uint64_t)m + 8, &mp, 8); int mid = 0; if (mag::ptr_like(mp)) mag::rd(mp + 8, &mid, 4); std::string sn = tok(sl, sid), mn = tok(sl, mid);
                        if (sn.find("weapon") != std::string::npos || sn.find("gun") != std::string::npos) { mods += " " + sn + "=" + mn + ";"; wslots++; } }
                    int wdef = 0; for (int s = 0; s < ns && s < 40 && mag::ptr_like(slots); s++) { int id = 0; mag::rd(slots + 0x40 * (uint64_t)s + 8, &id, 4); std::string sn = tok(sl, id); if (sn.find("weapon") != std::string::npos) wdef++; }
                    mk_log("INJ FTR tag %d | %s | range %.0f | weapon slots of type %d | %s", tag, nm.c_str(), rng / 1e5, wdef, mods.c_str()); printed++; } } } }
    mk_log("INJ FTR done: %d variants", printed);
}
