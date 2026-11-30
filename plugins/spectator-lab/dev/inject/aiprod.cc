// Read-only. Production lines of every country (layout found in re-lab/out/prod*.txt, 2026-11-26): country+0xd10 = equipment manager E; lines = array of pointers at E+0x58, count at E+0x64;
// line: variant* at +0x88, requested factories (int) at +0xe8, +0x28 / +0x38 int64 fields set by the line constructor (cost base / progress, meaning not confirmed).
// Prints, per country that has a missile line (guided, hypersonic, ballistic, nuclear, sam), its lines (variant, requested factories, raw fields) and the number of lines and factories in total.
#include <stdio.h>
#include <map>
#include <string>
#include "mk_magazine.h"
#include "mk_strike.h"
#include "nf_inject.h"
static uint64_t rq(uintptr_t a) { uint64_t v = 0; mag::rd(a, &v, 8); return v; }
static int ri(uintptr_t a) { int v = -1; mag::rd(a, &v, 4); return v; }
static bool is_mclass(const std::string &k) { return k.compare(0, 11, "sam_missile") == 0 || k.compare(0, 6, "guided") == 0 || k.compare(0, 10, "hypersonic") == 0 || k.compare(0, 9, "ballistic") == 0 || k.compare(0, 7, "nuclear") == 0; }
extern "C" void nf_inject_main(const NfEnv *env) {
    uintptr_t sl = env->slide; int player = mk::player_country(); int ctry = 0, with_lines = 0, with_missile = 0, mlines = 0; std::map<std::string, int> per_class;
    for (int tag = 1; tag < 400; tag++) {
        int t = tag; void *cp = ((mag::country_fn)(uintptr_t)(0x101277ac0 + sl))(&t); if (!cp) continue; uint64_t E = rq((uintptr_t)cp + 0xd10); if (!mag::ptr_like(E)) continue; ctry++;
        int n = ri(E + 0x64); uint64_t arr = rq(E + 0x58); if (n <= 0 || n > 2000 || !mag::ptr_like(arr)) continue; with_lines++; int fact_all = 0, fact_m = 0, nm = 0; std::string txt;
        for (int i = 0; i < n; i++) { uint64_t ln = rq(arr + 8 * (uint64_t)i); if (!mag::ptr_like(ln)) continue; uint64_t v = rq(ln + 0x88); int rf = ri(ln + 0xe8); if (rf > 0 && rf < 100000) fact_all += rf; if (!mag::ptr_like(v)) continue;
            std::string k = strike::vkey(v); if (!is_mclass(k)) continue; nm++; mlines++; fact_m += rf > 0 ? rf : 0; std::string cls = k.substr(0, k.find("_equipment")); per_class[cls]++;
            if (txt.size() < 500) { char b[200]; snprintf(b, sizeof b, "[%s fact=%d f28=%lld f38=%lld] ", mag::variant_name(v).c_str(), rf, (long long)rq(ln + 0x28), (long long)rq(ln + 0x38)); txt += b; } }
        if (nm > 0) { with_missile++; mk_log("INJ PROD tag %d%s: lines %d (requested factories %d), missile lines %d (factories %d): %s", tag, tag == player ? " (PLAYER)" : "", n, fact_all, nm, fact_m, txt.c_str()); }
    }
    std::string pc; for (auto &kv : per_class) pc += kv.first + "=" + std::to_string(kv.second) + " ";
    mk_log("INJ PROD summary: %d countries with a manager, %d with lines, %d with a missile line, %d missile lines in total: %s", ctry, with_lines, with_missile, mlines, pc.c_str());
}
