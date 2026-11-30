// Read-only batched probe for air-overhaul AWACS mechanics:
// 1. Calls mk_ao_dump() in air_overhaul.dylib (balance.json, region cache, active stand-off orbits).
// 2. Inspects all AWACS air wings across active countries (plane count per wing, variant IC cost, range, air_superiority, mission, target/orbit).
#include <dlfcn.h>
#include "mk_sdk.h"
struct NfEnv { uintptr_t slide; uintptr_t mgr; void *pending; void *salvo; void *committed; void *snapshot; };
extern "C" void nf_inject_main(const NfEnv *env);

static bool rd(uintptr_t a, void *b, size_t n) { return a && mk::safe_read(a, b, n); }
static bool pl(uint64_t v) { return v > 0x10000ULL && v < 0x7fffffffffffULL && !(v & 7); }
static uint64_t rq(uintptr_t a) { uint64_t v = 0; rd(a, &v, 8); return v; }

extern "C" void nf_inject_main(const NfEnv *env) {
    mk_log("INJ AO_PROBE start (date %s, player=%d)", mk::format_date(mk::hours()).c_str(), mk::player_country());
    void *h = dlopen("modkit/plugins/air-overhaul/air_overhaul.dylib", RTLD_LAZY | RTLD_NOLOAD);
    if (!h) h = dlopen("/Volumes/Secundario/Games/steamapps/common/Hearts of Iron IV - Native MD/hoi4-new-features/build/game/modkit/plugins/air-overhaul/air_overhaul.dylib", RTLD_LAZY | RTLD_NOLOAD);
    if (auto *dump = h ? reinterpret_cast<void (*)()>(dlsym(h, "mk_ao_dump")) : nullptr) {
        dump();
    } else {
        mk_log("INJ AO_PROBE mk_ao_dump not found (h=%p)", h);
    }

    // Inspect player's air wings & variants via CCountry -> container -> pools
    int tags[5] = {mk::player_country(), 0, 0, 0, 0};
    auto *cf = reinterpret_cast<void *(*)(const int *)>(0x101277ac0ULL + env->slide);
    auto *contf = reinterpret_cast<void *(*)(void *)>(0x1012553d0ULL + env->slide);
    auto *nmf = reinterpret_cast<uintptr_t (*)(uintptr_t, uintptr_t)>(0x1011f0600ULL + env->slide);
    auto *wsf = reinterpret_cast<int (*)(void *, uintptr_t, int)>(0x1009f7570ULL + env->slide);

    for (int t = 0; t < 1; t++) {
        int tag = tags[t];
        if (tag <= 0) continue;
        void *cp = cf(&tag);
        void *cont = cp ? contf(cp) : nullptr;
        if (!cont) continue;
        uint64_t parr = rq(reinterpret_cast<uintptr_t>(cont) + 0x58);
        int32_t np = 0;
        rd(reinterpret_cast<uintptr_t>(cont) + 0x64, &np, 4);
        int wings_checked = 0, awacs_wings = 0;
        for (int i = 0; i < np && i < 2000 && pl(parr); i++) {
            uint64_t pool = rq(parr + 8ULL * i);
            if (!pl(pool)) continue;
            uint64_t wd = rq(pool + 0x28);
            int32_t wn = 0;
            rd(pool + 0x34, &wn, 4);
            for (int k = 0; k < wn && k < 500 && pl(wd); k++) {
                uint64_t wp = rq(wd + 8ULL * k);
                if (!pl(wp)) continue;
                wings_checked++;
                int32_t cnt = 0;
                rd(wp + 0x74, &cnt, 4);
                uint64_t ea = rq(wp + 0x1c8 + 0x20);
                int32_t ec = 0;
                rd(wp + 0x1c8 + 0x2c, &ec, 4);
                if (!pl(ea) || ec < 1) continue;
                uint64_t var = rq(ea);
                if (!pl(var)) continue;
                // Check if scout_plane type or awacs module
                uint64_t tab = rq(var + 0xa8);
                int32_t nm = 0;
                rd(var + 0xb4, &nm, 4);
                bool has_awacs = false;
                if (pl(tab) && nm > 0 && nm <= 64) {
                    auto *tokf = reinterpret_cast<uintptr_t (*)(int)>(0x102c02710ULL + env->slide);
                    for (int m = 0; m < nm; m++) {
                        uint64_t mp = rq(tab + 16ULL * m + 8);
                        int32_t mid = 0;
                        if (pl(mp) && rd(mp + 8, &mid, 4) && mid > 0) {
                            uintptr_t sp = tokf(mid);
                            if (pl(sp)) {
                                uint8_t b[32] = {0};
                                rd(sp, b, 32);
                                const char *s = (b[0] & 1) ? nullptr : reinterpret_cast<const char *>(b + 1);
                                char heap[64] = {0};
                                if (!s) {
                                    uint64_t dp = 0;
                                    std::memcpy(&dp, b + 16, 8);
                                    if (pl(dp)) { rd(dp, heap, 63); s = heap; }
                                }
                                if (s && std::strncmp(s, "weap_buff_awacs_", 16) == 0) {
                                    has_awacs = true;
                                    break;
                                }
                            }
                        }
                    }
                }
                if (!has_awacs) continue;
                awacs_wings++;
                std::string vname;
                nmf(reinterpret_cast<uintptr_t>(&vname), static_cast<uintptr_t>(var));
                int64_t r_raw = 0, ic_raw = 0;
                rd(var + 0x108 + 8 * 43, &r_raw, 8);
                rd(var + 0x108 + 8 * 74, &ic_raw, 8);
                int ws_land = wsf(cont, static_cast<uintptr_t>(var), 0);
                int ws_cv = wsf(cont, static_cast<uintptr_t>(var), 3);
                uint32_t m_sel = 0, m_exec = 0;
                int32_t m_planes = 0;
                int64_t m_sup = 0;
                rd(wp + 0x88 + 0x10, &m_sel, 4);
                rd(wp + 0x88 + 0x14, &m_exec, 4);
                rd(wp + 0x88 + 0xe0, &m_planes, 4);
                rd(wp + 0x88 + 0xe8, &m_sup, 8);
                uint8_t m20 = 0; int64_t m50 = 0; uint64_t m30 = rq(wp + 0x88 + 0x30); rd(wp + 0x88 + 0x20, &m20, 1); rd(wp + 0x88 + 0x50, &m50, 8);
                uint64_t pool_p = rq(wp + 0x30); uint64_t cad_p = pl(pool_p) ? rq(pool_p + 0x40) : 0; int32_t cad_nm = -1; if (pl(cad_p)) rd(cad_p + 0xbc, &cad_nm, 4);
                mk_log("INJ AO_WING %p '%s' count=%d ws_land=%d ic=%.1f range=%.0fkm sel=0x%x exec=0x%x m20=%u m50=%lld reg30=%p cad_nm=%d active=%d sup=%.1f",
                       reinterpret_cast<void *>(wp), vname.c_str(), cnt, ws_land,
                       static_cast<double>(ic_raw) / 1e5, static_cast<double>(r_raw) / 1e5,
                       m_sel, m_exec, m20, (long long)m50, reinterpret_cast<void *>(m30), cad_nm, m_planes, static_cast<double>(m_sup) / 1e5);
            }
        }
        mk_log("INJ AO_PROBE country=%d checked_wings=%d awacs_wings=%d", tag, wings_checked, awacs_wings);
    }
    mk_log("INJ AO_PROBE done");
}
