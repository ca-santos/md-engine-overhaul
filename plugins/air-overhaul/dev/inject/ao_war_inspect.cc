// Read-only inspection before Phase 2 war test:
// - Finds VEN country tag, air wings, bases, and mission states
// - Inspects strategic regions near 124 (Venezuela) and 163 (Amazonas)
// - Checks WarGoalTypeDatabase pointer at 0x103476c18
#include "mk_sdk.h"
struct NfEnv { uintptr_t slide; uintptr_t mgr; void *pending; void *salvo; void *committed; void *snapshot; };
extern "C" void nf_inject_main(const NfEnv *env);

static bool rd(uintptr_t a, void *b, size_t n) { return a && mk::safe_read(a, b, n); }
static bool pl(uint64_t v) { return v > 0x10000ULL && v < 0x7fffffffffffULL && !(v & 7); }
static uint64_t rq(uintptr_t a) { uint64_t v = 0; rd(a, &v, 8); return v; }

static std::string rd_str(uintptr_t a) {
    uint8_t b[24] = {0};
    if (!rd(a, b, 24)) return "";
    if (b[0] & 1) {
        uint64_t sz = 0, p = 0;
        std::memcpy(&sz, b + 8, 8);
        std::memcpy(&p, b + 16, 8);
        if (sz == 0 || sz > 120 || !pl(p)) return "";
        std::string s(sz, 0);
        if (!rd(p, &s[0], sz)) return "";
        return s;
    }
    size_t n = b[0] >> 1;
    if (n > 22) return "";
    return std::string(reinterpret_cast<const char *>(b) + 1, n);
}

extern "C" void nf_inject_main(const NfEnv *env) {
    uintptr_t sl = env->slide;
    auto *cf = reinterpret_cast<void *(*)(const int *)>(0x101277ac0ULL + sl);
    auto *contf = reinterpret_cast<void *(*)(void *)>(0x1012553d0ULL + sl);
    auto *nmf = reinterpret_cast<uintptr_t (*)(uintptr_t, uintptr_t)>(0x1011f0600ULL + sl);
    int ven_tag = 0;
    uint64_t gs = rq(0x10372bf00ULL + sl);
    uint64_t rarr = gs ? rq(gs + 0x2a8) : 0;
    int32_t nr = 0;
    if (gs) rd(gs + 0x2b4, &nr, 4);
    if (pl(rarr) && nr > 124) {
        uint64_t r124 = rq(rarr + 8ULL * 124);
        uint64_t parr = pl(r124) ? rq(r124 + 0x8) : 0;
        int32_t np = 0;
        if (pl(r124)) rd(r124 + 0x14, &np, 4);
        for (int i = 0; i < np && pl(parr); i++) {
            uint64_t pv = rq(parr + 8ULL * i);
            int32_t ow = 0;
            if (pl(pv) && rd(pv + 0x188, &ow, 4) && ow > 0) {
                ven_tag = ow;
                break;
            }
        }
    }
    uint64_t p_wg = rq(0x103476c18ULL + sl);
    uint64_t wg_inst = pl(p_wg) ? rq(p_wg) : 0;
    uint8_t allow_diplo = 0, ai_on = 0;
    rd(0x103718b5fULL + sl, &allow_diplo, 1);
    rd(0x103718b84ULL + sl, &ai_on, 1);
    mk_log("INJ WAR_INSP ven_tag=%d p_wg=%p wg_inst=%p allowdiplo=%u ai_on=%u",
           ven_tag, reinterpret_cast<void *>(p_wg), reinterpret_cast<void *>(wg_inst), allow_diplo, ai_on);

    if (ven_tag > 0) {
        void *cp = cf(&ven_tag);
        void *cont = cp ? contf(cp) : nullptr;
        if (cont) {
            uint64_t parr = rq(reinterpret_cast<uintptr_t>(cont) + 0x58);
            int32_t np = 0;
            rd(reinterpret_cast<uintptr_t>(cont) + 0x64, &np, 4);
            int wn_total = 0;
            for (int i = 0; i < np && i < 2000 && pl(parr); i++) {
                uint64_t pool = rq(parr + 8ULL * i);
                if (!pl(pool)) continue;
                uint64_t wd = rq(pool + 0x28);
                int32_t wn = 0;
                rd(pool + 0x34, &wn, 4);
                for (int k = 0; k < wn && k < 500 && pl(wd); k++) {
                    uint64_t wp = rq(wd + 8ULL * k);
                    if (!pl(wp)) continue;
                    wn_total++;
                    int32_t cnt = 0;
                    rd(wp + 0x74, &cnt, 4);
                    uint32_t sel = 0, exec = 0;
                    rd(wp + 0x88 + 0x10, &sel, 4);
                    rd(wp + 0x88 + 0x14, &exec, 4);
                    uint64_t reg = rq(wp + 0x88 + 0x30);
                    int32_t rid = 0;
                    if (pl(reg)) rd(reg + 0x40, &rid, 4);
                    uint64_t ea = rq(wp + 0x1c8 + 0x20);
                    int32_t ec = 0;
                    rd(wp + 0x1c8 + 0x2c, &ec, 4);
                    std::string vname = "?";
                    if (pl(ea) && ec > 0) {
                        uint64_t var = rq(ea);
                        if (pl(var)) {
                            std::string s;
                            nmf(reinterpret_cast<uintptr_t>(&s), static_cast<uintptr_t>(var));
                            vname = s;
                        }
                    }
                    int64_t rng = 0;
                    if (pl(ea) && ec > 0) {
                        uint64_t var = rq(ea);
                        if (pl(var)) rd(var + 0x108 + 8 * 43, &rng, 8);
                    }
                    mk_log("INJ VEN_WING %p '%s' count=%d range=%.0fkm sel=0x%x exec=0x%x rid=%d",
                           reinterpret_cast<void *>(wp), vname.c_str(), cnt, static_cast<double>(rng) / 1e5,
                           sel, exec, rid);
                }
            }
            mk_log("INJ WAR_INSP ven_wings=%d", wn_total);
        }
    }
}
