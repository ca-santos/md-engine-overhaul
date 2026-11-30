// Read-only probe: inspect BRA AWACS mission+0x58 (path), +0x64 (path count), +0xb0 (damage), +0x30,
// and VEN F-5 mission+0xe0 (active planes) and mission+0xd8 (eff) in region 163.
#include "mk_sdk.h"
struct NfEnv { uintptr_t slide; uintptr_t mgr; void *pending; void *salvo; void *committed; void *snapshot; };
extern "C" void nf_inject_main(const NfEnv *env);

static bool rd(uintptr_t a, void *b, size_t n) { return a && mk::safe_read(a, b, n); }
static bool pl(uint64_t v) { return v > 0x10000ULL && v < 0x7fffffffffffULL && !(v & 7); }
static uint64_t rq(uintptr_t a) { uint64_t v = 0; rd(a, &v, 8); return v; }

extern "C" void nf_inject_main(const NfEnv *env) {
    uintptr_t sl = env->slide;
    auto *cf = reinterpret_cast<void *(*)(const int *)>(0x101277ac0ULL + sl);
    auto *contf = reinterpret_cast<void *(*)(void *)>(0x1012553d0ULL + sl);

    int tags[2] = {152, 168};
    for (int t : tags) {
        void *cp = cf(&t);
        void *cont = cp ? contf(cp) : nullptr;
        if (!cont) continue;
        uint64_t parr = rq(reinterpret_cast<uintptr_t>(cont) + 0x58);
        int32_t np = 0;
        rd(reinterpret_cast<uintptr_t>(cont) + 0x64, &np, 4);
        for (int i = 0; i < np && i < 2000 && pl(parr); i++) {
            uint64_t pool = rq(parr + 8ULL * i);
            if (!pl(pool)) continue;
            uint64_t wd = rq(pool + 0x28);
            int32_t wn = 0;
            rd(pool + 0x34, &wn, 4);
            for (int k = 0; k < wn && k < 500 && pl(wd); k++) {
                uint64_t wp = rq(wd + 8ULL * k);
                if (!pl(wp)) continue;
                uint64_t m = wp + 0x88;
                uint32_t sel = 0, exec = 0;
                rd(m + 0x10, &sel, 4);
                rd(m + 0x14, &exec, 4);
                if (sel == 0) continue;
                int32_t cnt = 0, act = 0, pcnt = 0;
                int64_t dmg_b0 = 0, eff = 0;
                rd(wp + 0x74, &cnt, 4);
                rd(m + 0xe0, &act, 4);
                rd(m + 0x64, &pcnt, 4);
                rd(m + 0xb0, &dmg_b0, 8);
                rd(m + 0xd8, &eff, 8);
                uint64_t reg = rq(m + 0x30);
                int32_t rid = 0;
                if (pl(reg)) rd(reg + 0x40, &rid, 4);
                uint64_t parr2 = rq(m + 0x58);
                char pbuf[128] = {0};
                int pos = 0;
                for (int p = 0; p < pcnt && p < 8 && pl(parr2); p++) {
                    int32_t prid = 0, pdist = 0;
                    rd(parr2 + 8ULL * p, &prid, 4);
                    rd(parr2 + 8ULL * p + 4, &pdist, 4);
                    pos += std::snprintf(pbuf + pos, sizeof(pbuf) - pos, "%s%d(%d)", p ? "," : "", prid, pdist);
                }
                mk_log("INJ CMB_DBG tag=%d wp=%p cnt=%d sel=0x%x exec=0x%x rid=%d act=%d eff=%.2f b0=%lld path=[%s]",
                       t, reinterpret_cast<void *>(wp), cnt, sel, exec, rid, act,
                       static_cast<double>(eff) / 1e5, (long long)dmg_b0, pbuf);
            }
        }
    }
}
