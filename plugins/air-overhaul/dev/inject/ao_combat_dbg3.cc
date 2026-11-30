// Read-only check: inspect VEN's cad+0xc8 regions, cad+0x140[163], BRA_AWACS air_defence & F-16A air_attack,
// and what path RECOMPUTE_PATH produces when mission+0x30 == r163 (without leaving it mutated).
#include "mk_sdk.h"
struct NfEnv { uintptr_t slide; uintptr_t mgr; void *pending; void *salvo; void *committed; void *snapshot; };
extern "C" void nf_inject_main(const NfEnv *env);

static bool rd(uintptr_t a, void *b, size_t n) { return a && mk::safe_read(a, b, n); }
static bool pl(uint64_t v) { return v > 0x10000ULL && v < 0x7fffffffffffULL && !(v & 7); }
static uint64_t rq(uintptr_t a) { uint64_t v = 0; rd(a, &v, 8); return v; }

extern "C" void nf_inject_main(const NfEnv *env) {
    uintptr_t sl = env->slide;
    int bra = mk::player_country(), ven = 168;
    auto *cf = reinterpret_cast<void *(*)(const int *)>(0x101277ac0ULL + sl);
    auto *contf = reinterpret_cast<void *(*)(void *)>(0x1012553d0ULL + sl);
    void *vcp = cf(&ven);
    void *vcont = vcp ? contf(vcp) : nullptr;
    if (vcont) {
        uint64_t parr = rq(reinterpret_cast<uintptr_t>(vcont) + 0x58);
        int32_t np = 0;
        rd(reinterpret_cast<uintptr_t>(vcont) + 0x64, &np, 4);
        uint64_t vcad = 0;
        for (int i = 0; i < np && i < 2000 && pl(parr); i++) {
            uint64_t pool = rq(parr + 8ULL * i);
            if (!pl(pool)) continue;
            vcad = rq(pool + 0x40);
            uint64_t wd = rq(pool + 0x28);
            int32_t wn = 0;
            rd(pool + 0x34, &wn, 4);
            for (int k = 0; k < wn && k < 500 && pl(wd); k++) {
                uint64_t wp = rq(wd + 8ULL * k);
                if (!pl(wp)) continue;
                uint64_t ea = rq(wp + 0x1c8 + 0x20);
                int32_t ec = 0;
                rd(wp + 0x1c8 + 0x2c, &ec, 4);
                if (pl(ea) && ec > 0) {
                    uint64_t var = rq(ea);
                    int64_t att = 0, def = 0, spd = 0;
                    rd(var + 0x108 + 8 * 45, &att, 8);
                    rd(var + 0x108 + 8 * 44, &def, 8);
                    rd(var + 0x108 + 8 * 59, &spd, 8);
                    uint32_t sel = 0, exec = 0;
                    rd(wp + 0x88 + 0x10, &sel, 4);
                    rd(wp + 0x88 + 0x14, &exec, 4);
                    if (k < 3) mk_log("INJ STAT VEN wp=%p att=%.1f def=%.1f spd=%.0f sel=0x%x exec=0x%x",
                                      reinterpret_cast<void *>(wp), att / 1e5, def / 1e5, spd / 1e5, sel, exec);
                }
            }
        }
        if (pl(vcad)) {
            uint64_t c8 = rq(vcad + 0xc8);
            int32_t d4 = 0;
            rd(vcad + 0xd4, &d4, 4);
            char buf[128] = {0};
            int pos = 0;
            for (int i = 0; i < d4 && i < 20 && pl(c8); i++) {
                int32_t r = 0;
                rd(c8 + 4ULL * i, &r, 4);
                pos += std::snprintf(buf + pos, sizeof(buf) - pos, "%s%d", i ? "," : "", r);
            }
            uint64_t a140 = rq(vcad + 0x140);
            int32_t c140_163 = 0;
            if (pl(a140)) rd(a140 + 163ULL * 0x18 + 0xc, &c140_163, 4);
            mk_log("INJ VCAD %p c8=[%s] (d4=%d) a140_163=%d", reinterpret_cast<void *>(vcad), buf, d4, c140_163);
        }
    }

    // BRA AWACS stats
    void *bcp = cf(&bra);
    void *bcont = bcp ? contf(bcp) : nullptr;
    if (bcont) {
        uint64_t parr = rq(reinterpret_cast<uintptr_t>(bcont) + 0x58);
        int32_t np = 0;
        rd(reinterpret_cast<uintptr_t>(bcont) + 0x64, &np, 4);
        for (int i = 0; i < np && i < 2000 && pl(parr); i++) {
            uint64_t pool = rq(parr + 8ULL * i);
            if (!pl(pool)) continue;
            uint64_t wd = rq(pool + 0x28);
            int32_t wn = 0;
            rd(pool + 0x34, &wn, 4);
            for (int k = 0; k < wn && k < 500 && pl(wd); k++) {
                uint64_t wp = rq(wd + 8ULL * k);
                if (!pl(wp)) continue;
                uint32_t sel = 0;
                rd(wp + 0x88 + 0x10, &sel, 4);
                if (sel != 0x4000) continue;
                uint64_t ea = rq(wp + 0x1c8 + 0x20);
                int32_t ec = 0;
                rd(wp + 0x1c8 + 0x2c, &ec, 4);
                if (pl(ea) && ec > 0) {
                    uint64_t var = rq(ea);
                    int64_t att = 0, def = 0, spd = 0;
                    rd(var + 0x108 + 8 * 45, &att, 8);
                    rd(var + 0x108 + 8 * 44, &def, 8);
                    rd(var + 0x108 + 8 * 59, &spd, 8);
                    mk_log("INJ STAT BRA AWACS wp=%p att=%.1f def=%.1f spd=%.0f",
                           reinterpret_cast<void *>(wp), att / 1e5, def / 1e5, spd / 1e5);
                }
            }
        }
    }
}
