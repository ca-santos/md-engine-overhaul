// Template id probe (read-only). View address from /private/tmp/nf_des_view. Looks for the object offset whose 8 bytes resolve (0x10280ef30) back to the template object.
// Output lines start with "INJ TPLID".
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <string>
#include "mk_magazine.h"
#include "nf_inject.h"
static uint64_t rq(uint64_t a) { uint64_t v = 0; if (a > 0x10000) memcpy(&v, (void *)a, 8); return v; }
extern "C" void nf_inject_main(const NfEnv *env) {
    char b[64] = ""; FILE *f = fopen("/private/tmp/nf_des_view", "r"); if (!f || !fgets(b, sizeof b, f)) { mk_log("INJ TPLID no view"); return; } fclose(f);
    uintptr_t view = strtoull(b, nullptr, 16);
    uintptr_t wrap = rq(view + 0x2410), data = rq(wrap + 8), obj = data - 0x18;
    mk_log("INJ TPLID view %lx wrap %lx data %lx obj %lx slide %lx", view, wrap, data, obj, (unsigned long)env->slide);
    typedef uintptr_t (*res_t)(const void *);
    res_t resolve = (res_t)(0x10280ef30ULL + env->slide);
    int hits = 0;
    for (int o = 0; o < 0x400; o += 4) {
        uint64_t w = 0; memcpy(&w, (void *)(obj + o), 8); if (!w) continue;
        uintptr_t r = resolve(&w);
        if (r == obj) { mk_log("INJ TPLID HIT offset 0x%x value %016llx (type %u id %u)", o, (unsigned long long)w, (unsigned)(w & 0xffffffff), (unsigned)(w >> 32)); hits++; }
        else if (r) mk_log("INJ TPLID other object %lx at offset 0x%x value %016llx", (unsigned long)r, o, (unsigned long long)w);
    }
    mk_log("INJ TPLID done, %d hit(s)", hits);
    // the wrapper (view+0x2410) and the view area around it: any 8 bytes that resolve to a template object (name at object+0x20)
    auto nm = [&](uintptr_t o) { char t[40] = {0}; uint64_t a = rq(o + 0x20), c = rq(o + 0x28); if (!(a & 1)) { memcpy(t, (char *)&a + 1, 7); memcpy(t + 7, &c, 8); } else { uintptr_t p = rq(o + 0x30); if (p > 0x10000) strncpy(t, (char *)p, 30); } return std::string(t); };
    // the whole view object (it is ~0x3c00 bytes) and the wrapper's neighbours
    for (int o = 0; o < 0x4000; o += 4) {
        uint64_t w = 0; memcpy(&w, (void *)(view + o), 8); if (!w) continue;
        if ((uint32_t)w == 0 || (w >> 32) == 0) continue;
        uintptr_t r = resolve(&w);
        if (r) mk_log("INJ TPLID view+0x%x = %016llx resolves to %lx '%s'%s", o, (unsigned long long)w, (unsigned long)r, nm(r).c_str(), r == obj ? " (SAME as the copy)" : "");
    }
    for (int pass = 0; pass < 2; pass++) {
        uintptr_t base = pass == 0 ? wrap : view + 0x2400; int span = pass == 0 ? 0x200 : 0x60;
        for (int o = 0; o < span; o += 4) {
            uint64_t w = 0; memcpy(&w, (void *)(base + o), 8); if (!w) continue;
            uintptr_t r = resolve(&w);
            if (r) mk_log("INJ TPLID %s+0x%x = %016llx resolves to %lx '%s'%s", pass == 0 ? "wrapper" : "view+0x2400", o, (unsigned long long)w, (unsigned long)r, nm(r).c_str(), r == obj ? " (SAME as the copy)" : "");
        }
    }
    // dump the first 0x80 bytes of the object
    for (int o = 0; o < 0x80; o += 16) { uint64_t a = rq(obj + o), c = rq(obj + o + 8); mk_log("INJ TPLID obj+0x%02x: %016llx %016llx", o, (unsigned long long)a, (unsigned long long)c); }
}
