// Read-only: check BRA_AWACS bytes +0x10..+0x1f, path before/after simulated RECOMPUTE_PATH,
// and whether BRA_AWACS is in BRA's cad+0x98[124], cad+0x140[124], cad+0xb0.
#include "mk_sdk.h"
struct NfEnv { uintptr_t slide; uintptr_t mgr; void *pending; void *salvo; void *committed; void *snapshot; };
extern "C" void nf_inject_main(const NfEnv *env);

static bool rd(uintptr_t a, void *b, size_t n) { return a && mk::safe_read(a, b, n); }
static bool pl(uint64_t v) { return v > 0x10000ULL && v < 0x7fffffffffffULL && !(v & 7); }
static uint64_t rq(uintptr_t a) { uint64_t v = 0; rd(a, &v, 8); return v; }

extern "C" void nf_inject_main(const NfEnv *env) {
    uintptr_t sl = env->slide;
    int bra = mk::player_country();
    auto *cf = reinterpret_cast<void *(*)(const int *)>(0x101277ac0ULL + sl);
    auto *contf = reinterpret_cast<void *(*)(void *)>(0x1012553d0ULL + sl);
    void *cp = cf(&bra);
    void *cont = cp ? contf(cp) : nullptr;
    if (!cont) return;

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
            uint32_t sel = 0;
            rd(m + 0x10, &sel, 4);
            if (sel != 0x4000) continue;

            uint8_t b10[16] = {0};
            rd(m + 0x10, b10, 16);
            uint64_t pool_p = rq(wp + 0x30);
            uint64_t cad = pl(pool_p) ? rq(pool_p + 0x40) : 0;

            auto in_list = [&](uint64_t arr_ptr) -> int {
                uint64_t d = rq(arr_ptr);
                int32_t c = 0;
                rd(arr_ptr + 0xc, &c, 4);
                if (!pl(d) || c <= 0 || c > 8192) return 0;
                int hits = 0;
                for (int x = 0; x < c; x++) {
                    if (rq(d + 8ULL * x) == m) hits++;
                }
                return hits;
            };

            int in_b0 = cad ? in_list(cad + 0xb0) : -1;
            uint64_t a98 = cad ? rq(cad + 0x98) : 0;
            uint64_t a140 = cad ? rq(cad + 0x140) : 0;
            int in_98_124 = pl(a98) ? in_list(a98 + 124ULL * 0x18) : -1;
            int in_98_163 = pl(a98) ? in_list(a98 + 163ULL * 0x18) : -1;
            int in_140_124 = pl(a140) ? in_list(a140 + 124ULL * 0x18) : -1;
            int in_140_163 = pl(a140) ? in_list(a140 + 163ULL * 0x18) : -1;

            mk_log("INJ DBG2 m=%p b10=[%02x %02x %02x %02x | %02x %02x %02x %02x] in_b0=%d 98_124=%d 98_163=%d 140_124=%d 140_163=%d",
                   reinterpret_cast<void *>(m),
                   b10[0], b10[1], b10[2], b10[3], b10[4], b10[5], b10[6], b10[7],
                   in_b0, in_98_124, in_98_163, in_140_124, in_140_163);
        }
    }
}
