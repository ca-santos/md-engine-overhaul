// Template registry probe (read-only): walks the engine object registry used by 0x10280ef30 and lists the entries whose object looks like a division template (data vptr at object+0x18).
// Output lines start with "INJ TPLREG". View address from /private/tmp/nf_des_view (to compare with the designer's working copy).
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <string>
#include "mk_magazine.h"
#include "nf_inject.h"
static uint64_t rq(uint64_t a) { uint64_t v = 0; if (a > 0x10000) memcpy(&v, (void *)a, 8); return v; }
static std::string nm(uintptr_t o) { char t[40] = {0}; uint64_t a = rq(o + 0x20), c = rq(o + 0x28); if (!(a & 1)) { memcpy(t, (char *)&a + 1, 7); memcpy(t + 7, &c, 8); } else { uintptr_t p = rq(o + 0x30); if (p > 0x10000) strncpy(t, (char *)p, 30); } return std::string(t); }
extern "C" void nf_inject_main(const NfEnv *env) {
    uint64_t sl = env->slide;
    char b[64] = ""; uintptr_t copy = 0; FILE *f = fopen("/private/tmp/nf_des_view", "r"); if (f && fgets(b, sizeof b, f)) { uintptr_t view = strtoull(b, nullptr, 16); copy = rq(rq(view + 0x2410) + 8) - 0x18; } if (f) fclose(f);
    uint64_t tvt = rq(copy + 0x18);
    mk_log("INJ TPLREG copy %lx name '%s' data vptr %llx", copy, nm(copy).c_str(), (unsigned long long)tvt);
    int found = 0, tables = 0;
    auto walk = [&](uint64_t tbl, int tag) {
        if (tbl < 0x10000) return; tables++;
        uint64_t base = rq(tbl); uint32_t mask = 0; memcpy(&mask, (void *)(tbl + 0xc), 4); uint8_t probe = 0; memcpy(&probe, (void *)(tbl + 0x10), 1);
        if (base < 0x10000 || mask > 0x1000000) return;
        for (uint64_t i = 0; i <= (uint64_t)mask + probe + 1; i++) {
            uint64_t e = base + i * 0x18; uint8_t occ = 0; memcpy(&occ, (void *)(e + 4), 1); if (!occ) continue;
            uint32_t t0 = 0, t1 = 0; memcpy(&t0, (void *)(e + 8), 4); memcpy(&t1, (void *)(e + 0xc), 4); uint64_t obj = rq(e + 0x10);
            if (obj < 0x10000) continue;
            if (rq(obj + 0x18) != tvt) continue;
            std::string n = nm(obj);
            if (n.empty() || n[0] < 32) continue;
            if (found < 60) mk_log("INJ TPLREG table %d entry: first=%u second=%u obj %lx '%s'%s", tag, t0, t1, (unsigned long)obj, n.c_str(), obj == copy ? " (= the working copy)" : "");
            found++;
        }
    };
    for (int t = 0; t < 100; t++) walk(rq(0x1037eb128ULL + sl + 8 * t), t);
    walk(rq(0x1037eb120ULL + sl), 1000); walk(rq(0x1037eb118ULL + sl), 2000);
    mk_log("INJ TPLREG tables %d, template-like entries %d", tables, found);
}
