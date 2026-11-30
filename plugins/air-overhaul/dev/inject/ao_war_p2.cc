// Phase 2D: move VEN F-16As (range 1170km) into 163 'Amazonas', keep 163/195/53/59/124 contested,
// and stop BRA's 0x400 logistics wings in 163 so VEN F-16As focus directly on BRA's AWACS in 163.
#include "mk_sdk.h"
struct NfEnv { uintptr_t slide; uintptr_t mgr; void *pending; void *salvo; void *committed; void *snapshot; };
extern "C" void nf_inject_main(const NfEnv *env);

static bool rd(uintptr_t a, void *b, size_t n) { return a && mk::safe_read(a, b, n); }
static bool pl(uint64_t v) { return v > 0x10000ULL && v < 0x7fffffffffffULL && !(v & 7); }
static uint64_t rq(uintptr_t a) { uint64_t v = 0; rd(a, &v, 8); return v; }

extern "C" void nf_inject_main(const NfEnv *env) {
    uintptr_t sl = env->slide;
    int bra = mk::player_country();
    int ven = 168;
    auto *cf = reinterpret_cast<void *(*)(const int *)>(0x101277ac0ULL + sl);
    auto *contf = reinterpret_cast<void *(*)(void *)>(0x1012553d0ULL + sl);
    auto *set_reg = reinterpret_cast<void (*)(uintptr_t, uintptr_t, uint8_t)>(0x100026770ULL + sl);
    auto *set_mis = reinterpret_cast<void (*)(uintptr_t, uint32_t, uint8_t, uint32_t, char *)>(0x100026c00ULL + sl);

    *reinterpret_cast<uint8_t *>(0x103718b84ULL + sl) = 0;

    uint64_t gs = rq(0x10372bf00ULL + sl);
    uint64_t rarr = gs ? rq(gs + 0x2a8) : 0;
    int32_t nr = 0;
    if (gs) rd(gs + 0x2b4, &nr, 4);
    auto reg_ptr = [&](int rid) -> uintptr_t {
        return (pl(rarr) && rid > 0 && rid < nr) ? static_cast<uintptr_t>(rq(rarr + 8ULL * rid)) : 0;
    };

    // Put F-5(23)->59, F-16A(24)->163, F-16A(13)->163, Tucano(24)->195, G.222(12)->53,
    // C212(1)->59, C212(12)->124, DHC8(12)->53, Bronco(15)->59, Tucano(20)->124
    const int target_rids[10] = {59, 163, 163, 195, 53, 59, 124, 53, 59, 124};
    void *ven_cp = cf(&ven);
    void *vcont = ven_cp ? contf(ven_cp) : nullptr;
    if (vcont) {
        uint64_t parr = rq(reinterpret_cast<uintptr_t>(vcont) + 0x58);
        int32_t np = 0;
        rd(reinterpret_cast<uintptr_t>(vcont) + 0x64, &np, 4);
        int assigned = 0;
        for (int i = 0; i < np && i < 2000 && pl(parr); i++) {
            uint64_t pool = rq(parr + 8ULL * i);
            if (!pl(pool)) continue;
            uint64_t wd = rq(pool + 0x28);
            int32_t wn = 0;
            rd(pool + 0x34, &wn, 4);
            for (int k = 0; k < wn && k < 500 && pl(wd); k++) {
                uint64_t wp = rq(wd + 8ULL * k);
                if (!pl(wp)) continue;
                int32_t cnt = 0;
                rd(wp + 0x74, &cnt, 4);
                if (cnt <= 0) continue;
                if (assigned < 10) {
                    int trid = target_rids[assigned];
                    uintptr_t tr = reg_ptr(trid);
                    if (tr) {
                        set_reg(static_cast<uintptr_t>(wp + 0x88), tr, 1);
                        char flag[2] = {0, 0};
                        set_mis(static_cast<uintptr_t>(wp + 0x88), 0x1, 1, 1, flag);
                    }
                    assigned++;
                }
            }
        }
    }

    // Clear 0x400 missions on BRA wings in 163 so VEN F-16As only engage BRA AWACS
    void *bra_cp = cf(&bra);
    void *bcont = bra_cp ? contf(bra_cp) : nullptr;
    if (bcont) {
        uint64_t parr = rq(reinterpret_cast<uintptr_t>(bcont) + 0x58);
        int32_t np = 0;
        rd(reinterpret_cast<uintptr_t>(bcont) + 0x64, &np, 4);
        int cleared = 0;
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
                if (sel == 0x400) {
                    char flag[2] = {0, 0};
                    set_mis(static_cast<uintptr_t>(wp + 0x88), 0x400, 0, 1, flag);
                    cleared++;
                }
            }
        }
        mk_log("INJ WAR_P2D cleared %d BRA 0x400 wings, put 37 VEN F-16As in rid=163", cleared);
    }
}
