// ao_awacs.h: stand-off AWACS orbit selection, radar range coverage, 6x bonus scaling, and combat isolation.
// All addresses are unslid macOS x86_64 offsets for build C9EFC934-BD4F-38E6-A3B7-366D79A1BD67 (add mk_slide()).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include "mk_sdk.h"
#include "nf_balance.h"

namespace ao {

static inline bool rd(uintptr_t a, void *b, size_t n) { return a && mk::safe_read(a, b, n); }
static inline bool ptr_like(uint64_t v) { return v > 0x10000ULL && v < 0x7fffffffffffULL && !(v & 7); }

static inline std::string read_std_string(uintptr_t a) {
    uint8_t b[24];
    if (!rd(a, b, 24)) return "";
    if (b[0] & 1) {
        uint64_t sz = 0, p = 0;
        std::memcpy(&sz, b + 8, 8);
        std::memcpy(&p, b + 16, 8);
        if (sz == 0 || sz > 200 || !ptr_like(p)) return "";
        std::string s(sz, 0);
        if (!rd(p, &s[0], sz)) return "";
        return s;
    }
    size_t n = b[0] >> 1;
    if (n > 22) return "";
    return std::string(reinterpret_cast<const char *>(b) + 1, n);
}

// ---- Balance configuration (plugins/air-overhaul/data/balance.json) ----------------------------------------------------
struct AwacsConfig {
    double radar_km[5] = {500.0, 750.0, 1000.0, 1250.0, 1500.0};
    double non_bba_radar_km[2] = {500.0, 750.0};
    double air_sup_mult = 6.0;
    double recon_mult = 6.0;
    double min_efficiency = 0.20;
    int64_t min_eff_raw = 20000;
    int radar_fog_intel = 200;
    double partial_coverage_floor = 0.25;
    double px_to_km = 7.114;
};

static AwacsConfig g_cfg;
static nf::DataFile g_df;
static bool g_cfg_ready = false;

static inline void refresh_config(bool force = false) {
    if (!g_cfg_ready) {
        g_cfg = AwacsConfig();
        g_cfg_ready = true;
    }
    if (nf::data_refresh(g_df, "air-overhaul", "balance.json", reinterpret_cast<void *>(&refresh_config), force)) {
        AwacsConfig c;
        if (g_df.loaded) {
            if (const nf::json::Value *aw = g_df.root.get("awacs")) {
                double r5[5];
                if (nf::read_numbers(aw->get("radar_range_km"), r5, 5)) {
                    for (int i = 0; i < 5; i++) c.radar_km[i] = std::max(50.0, r5[i]);
                }
                double r2[2];
                if (nf::read_numbers(aw->get("non_bba_radar_range_km"), r2, 2)) {
                    for (int i = 0; i < 2; i++) c.non_bba_radar_km[i] = std::max(50.0, r2[i]);
                }
                c.air_sup_mult = aw->get_double("air_superiority_multiplier", c.air_sup_mult);
                c.recon_mult = aw->get_double("recon_intel_multiplier", c.recon_mult);
                c.min_efficiency = aw->get_double("min_efficiency", c.min_efficiency);
                c.radar_fog_intel = aw->get_int("radar_fog_intel", c.radar_fog_intel);
                c.partial_coverage_floor = aw->get_double("partial_coverage_floor", c.partial_coverage_floor);
                c.px_to_km = aw->get_double("map_scale_pixel_to_km", c.px_to_km);
                if (c.air_sup_mult < 0.0) c.air_sup_mult = 0.0;
                if (c.recon_mult < 0.0) c.recon_mult = 0.0;
                if (c.min_efficiency < 0.01) c.min_efficiency = 0.01;
                if (c.min_efficiency > 1.0) c.min_efficiency = 1.0;
                c.min_eff_raw = static_cast<int64_t>(std::llround(c.min_efficiency * 100000.0));
                if (c.radar_fog_intel < 0) c.radar_fog_intel = 0;
                if (c.radar_fog_intel > 255) c.radar_fog_intel = 255;
                if (c.partial_coverage_floor < 0.0) c.partial_coverage_floor = 0.0;
                if (c.partial_coverage_floor > 1.0) c.partial_coverage_floor = 1.0;
                if (c.px_to_km <= 0.1) c.px_to_km = 7.114;
            }
            mk_log("AO balance.json loaded (%s): radar=[%.0f,%.0f,%.0f,%.0f,%.0f] km, sup=%.2fx, recon=%.2fx",
                   g_df.path.c_str(), c.radar_km[0], c.radar_km[1], c.radar_km[2], c.radar_km[3], c.radar_km[4],
                   c.air_sup_mult, c.recon_mult);
        } else {
            mk_log("AO balance.json fallback (%s): compiled defaults", g_df.error.c_str());
        }
        g_cfg = c;
    }
}

// ---- Engine addresses & helpers ----------------------------------------------------------------------------------------
namespace addr {
static const uintptr_t GS_PTR = 0x10372bf00ULL;
static const uintptr_t MAP_PTR = 0x10372c1e8ULL;
static const uintptr_t COUNTRY_BY_TAG = 0x101277ac0ULL;
static const uintptr_t TAG_SERIAL = 0x1012781e0ULL;
static const uintptr_t AT_WAR = 0x101230440ULL;
static const uintptr_t HAS_ACCESS = 0x101248ae0ULL;
static const uintptr_t TOKEN_STR = 0x102c02710ULL;
static const uintptr_t AIR_BASE_RESOLVE = 0x10004a8a0ULL;
static const uintptr_t BASE_PROVINCE = 0x1009e8030ULL;
static const uintptr_t RECOMPUTE_PATH = 0x1000270a0ULL;
static const uintptr_t LOC_FMT = 0x10281c840ULL;
static const uintptr_t FOG_ADD_PROV = 0x102568b30ULL;
}  // namespace addr

static inline std::string token_name(int id) {
    if (id <= 0) return "";
    uintptr_t sp = reinterpret_cast<uintptr_t (*)(int)>(addr::TOKEN_STR + mk_slide())(id);
    return ptr_like(sp) ? read_std_string(sp) : "";
}

static inline std::string loc_text(const char *key) {
    alignas(16) unsigned char buf[64] = {0};
    reinterpret_cast<void (*)(void *, const char *, uintptr_t, uintptr_t)>(addr::LOC_FMT + mk_slide())(buf, key, 0, 0);
    std::string s;
    if (buf[0] & 1) {
        uint64_t n = 0;
        const char *p = nullptr;
        std::memcpy(&n, buf + 8, 8);
        std::memcpy(&p, buf + 16, 8);
        if (p && n < 120) s.assign(p, n);
    } else {
        s.assign(reinterpret_cast<const char *>(buf) + 1, buf[0] >> 1);
    }
    return s;
}

static inline std::string region_name(uintptr_t reg) {
    int idx = -1;
    if (!reg || !rd(reg + 0x58, &idx, 4) || idx < 0 || idx > 10000) return "";
    char key[40];
    std::snprintf(key, sizeof key, "STRATEGICREGION_%d", idx);
    std::string n = loc_text(key);
    return (n.empty() || n == key) ? ("Region#" + std::to_string(idx)) : n;
}

// ---- Country diplomacy helpers (main thread only) ----------------------------------------------------------------------
struct TagPair {
    int32_t tag;
    int32_t serial;
};

static inline uintptr_t country_obj(int tag) {
    if (tag <= 0) return 0;
    return reinterpret_cast<uintptr_t (*)(const int *)>(addr::COUNTRY_BY_TAG + mk_slide())(&tag);
}

static inline TagPair make_tag_pair(int tag) {
    TagPair tp{tag, 0};
    if (tag > 0) tp.serial = reinterpret_cast<int32_t (*)(const int *)>(addr::TAG_SERIAL + mk_slide())(&tag);
    return tp;
}

static inline bool is_at_war(int tag_a, int tag_b) {
    if (tag_a <= 0 || tag_b <= 0 || tag_a == tag_b) return false;
    uintptr_t ca = country_obj(tag_a);
    if (!ca) return false;
    TagPair tb = make_tag_pair(tag_b);
    return reinterpret_cast<uint8_t (*)(uintptr_t, const TagPair *)>(addr::AT_WAR + mk_slide())(ca, &tb) != 0;
}

static inline bool has_access(int owner_tag, int actor_tag) {
    if (owner_tag <= 0 || actor_tag <= 0) return false;
    if (owner_tag == actor_tag) return true;
    uintptr_t co = country_obj(owner_tag);
    if (!co) return false;
    TagPair tb = make_tag_pair(actor_tag);
    return reinterpret_cast<uint8_t (*)(uintptr_t, const TagPair *, int, int)>(addr::HAS_ACCESS + mk_slide())(co, &tb, 1, 0) != 0;
}

// ---- AWACS equipment identification (variant cache) --------------------------------------------------------------------
struct AwacsSpec {
    bool is_awacs = false;
    bool non_bba = false;
    int level = 0;         // 1..5 (BBA) or 1..2 (non-BBA)
    double air_range_km = 2500.0;
};

static std::unordered_map<uintptr_t, AwacsSpec> g_var_cache;

static inline std::string type_name_of(uintptr_t v) {
    uint64_t T = 0, A = 0;
    if (!rd(v + 0x3e0, &T, 8) || !ptr_like(T)) return "";
    rd(T + 0x4f8, &A, 8);
    uintptr_t X = ptr_like(A) ? static_cast<uintptr_t>(A) : static_cast<uintptr_t>(T);
    uint8_t f[24];
    if (!rd(X + 0x10, f, 24)) return "";
    char buf[96] = {0};
    if (f[0] & 1) {
        uint64_t n = 0, d = 0;
        std::memcpy(&n, f + 8, 8);
        std::memcpy(&d, f + 16, 8);
        if (!ptr_like(d) || n > 90) return "";
        if (!rd(d, buf, static_cast<size_t>(n))) return "";
    } else {
        std::memcpy(buf, f + 1, 22);
    }
    for (char *q = buf; *q; ++q) {
        if (static_cast<unsigned char>(*q) < 32 || static_cast<unsigned char>(*q) > 126) return "";
    }
    return buf;
}

static inline uintptr_t wing_variant(uintptr_t wp) {
    if (!wp) return 0;
    uint64_t arr = 0;
    int32_t ec = 0;
    if (!rd(wp + 0x1c8 + 0x20, &arr, 8) || !rd(wp + 0x1c8 + 0x2c, &ec, 4) || !ptr_like(arr) || ec < 1 || ec > 64) {
        return 0;
    }
    uintptr_t fallback = 0;
    for (int i = 0; i < ec; i++) {
        uint64_t vp = 0;
        int64_t am = 0;
        if (!rd(arr + 16ULL * i, &vp, 8) || !rd(arr + 16ULL * i + 8, &am, 8) || !ptr_like(vp)) continue;
        if (!fallback) fallback = static_cast<uintptr_t>(vp);
        if (am > 0) return static_cast<uintptr_t>(vp);
    }
    return fallback;
}

static inline AwacsSpec inspect_variant(uintptr_t v) {
    AwacsSpec sp;
    if (!v) return sp;
    auto it = g_var_cache.find(v);
    if (it != g_var_cache.end()) return it->second;

    int64_t raw_range = 0;
    if (rd(v + 0x108 + 8 * 43, &raw_range, 8) && raw_range > 0) {
        sp.air_range_km = static_cast<double>(raw_range) / 100000.0;
    }

    // 1. BBA modules at variant+0xa8 (count +0xb4, 16-byte entries {int slot_tok, pad, module*})
    uint64_t tab = 0;
    int32_t nmod = 0;
    if (rd(v + 0xa8, &tab, 8) && rd(v + 0xb4, &nmod, 4) && ptr_like(tab) && nmod > 0 && nmod <= 64) {
        for (int m = 0; m < nmod; m++) {
            uint64_t mp = 0;
            if (!rd(tab + 16ULL * m + 8, &mp, 8) || !ptr_like(mp)) continue;
            int32_t mid = 0;
            if (!rd(mp + 8, &mid, 4) || mid <= 0) continue;
            std::string mn = token_name(mid);
            if (mn.compare(0, 16, "weap_buff_awacs_") == 0 && mn.size() >= 17 && std::isdigit(static_cast<unsigned char>(mn[16]))) {
                int lv = std::atoi(mn.c_str() + 16);
                if (lv >= 1 && lv <= 5) {
                    sp.is_awacs = true;
                    sp.non_bba = false;
                    sp.level = lv;
                    break;
                }
            }
        }
    }

    // 2. Non-BBA equipment fallback
    if (!sp.is_awacs) {
        std::string tn = type_name_of(v);
        if (tn == "awacs_equipment_1" || tn == "cv_awacs_equipment_1") {
            sp.is_awacs = true;
            sp.non_bba = true;
            sp.level = 1;
        } else if (tn == "awacs_equipment_2" || tn == "cv_awacs_equipment_2") {
            sp.is_awacs = true;
            sp.non_bba = true;
            sp.level = 2;
        }
    }

    if (g_var_cache.size() > 4096) g_var_cache.clear();
    g_var_cache[v] = sp;
    return sp;
}

static inline double radar_range_of(const AwacsSpec &sp) {
    if (!sp.is_awacs) return 0.0;
    if (sp.non_bba) {
        int idx = std::clamp(sp.level, 1, 2) - 1;
        return g_cfg.non_bba_radar_km[idx];
    }
    int idx = std::clamp(sp.level, 1, 5) - 1;
    return g_cfg.radar_km[idx];
}

// ---- Strategic region geometry cache (built once per session/game) -----------------------------------------------------
struct ProvSample {
    uintptr_t prov = 0;
    uint32_t x = 0, y = 0;
    bool is_land = false;
};

struct RegionGeom {
    uintptr_t ptr = 0;
    int32_t id = 0;
    double cx = 0.0, cy = 0.0;
    bool is_sea = false;
    std::vector<ProvSample> samples;
};

static int32_t g_map_width = 5632;
static std::vector<RegionGeom> g_regions;
static std::unordered_map<int32_t, size_t> g_reg_idx;
static uintptr_t g_cached_gs = 0;

static inline double dist_px(double x1, double y1, double x2, double y2) {
    double dx = std::fabs(x1 - x2);
    if (g_map_width > 0 && dx > g_map_width * 0.5) dx = g_map_width - dx;
    double dy = y1 - y2;
    return std::hypot(dx, dy);
}

static inline double dist_km(double x1, double y1, double x2, double y2) {
    return dist_px(x1, y1, x2, y2) * g_cfg.px_to_km;
}

static inline void ensure_region_cache() {
    uintptr_t gs = 0;
    if (!rd(addr::GS_PTR + mk_slide(), &gs, 8) || !ptr_like(gs)) return;

    uint64_t map_ptr = 0;
    int32_t mw = 0;
    if (rd(addr::MAP_PTR + mk_slide(), &map_ptr, 8) && ptr_like(map_ptr) && rd(map_ptr + 0x40, &mw, 4) && mw > 512 && mw < 65536) {
        g_map_width = mw;
    }

    uint64_t reg_arr = 0;
    int32_t nreg = 0;
    if (!rd(gs + 0x2a8, &reg_arr, 8) || !rd(gs + 0x2b4, &nreg, 4) || !ptr_like(reg_arr) || nreg < 2 || nreg > 4096) return;

    // Rebuild if gamestate changed or not built yet
    if (g_cached_gs == gs && !g_regions.empty()) return;
    g_cached_gs = gs;
    g_regions.clear();
    g_reg_idx.clear();

    for (int32_t rid = 1; rid < nreg; rid++) {
        uint64_t rp = 0;
        if (!rd(reg_arr + 8ULL * rid, &rp, 8) || !ptr_like(rp)) continue;
        int32_t check_id = -1;
        if (!rd(rp + 0x40, &check_id, 4) || check_id <= 0) continue;

        uint64_t parr = 0;
        int32_t np = 0;
        if (!rd(rp + 0x8, &parr, 8) || !rd(rp + 0x14, &np, 4) || !ptr_like(parr) || np < 1 || np > 8192) continue;

        RegionGeom rg;
        rg.ptr = static_cast<uintptr_t>(rp);
        rg.id = check_id;

        int land_cnt = 0;
        double sx = 0.0, sy = 0.0;
        int cnt = 0;
        int step = std::max(1, np / 28);
        for (int i = 0; i < np; i++) {
            uint64_t pv = 0;
            if (!rd(parr + 8ULL * i, &pv, 8) || !ptr_like(pv)) continue;
            uint64_t ps = 0;
            if (!rd(pv + 0xb8, &ps, 8) || !ptr_like(ps)) continue;
            uint32_t px = 0, py = 0;
            uint8_t flags = 0;
            if (!rd(ps + 0xb0, &px, 4) || !rd(ps + 0xb4, &py, 4)) continue;
            rd(ps + 0xca, &flags, 1);
            bool land = (flags & 1) != 0;
            if (land) land_cnt++;
            sx += px;
            sy += py;
            cnt++;
            if (i % step == 0 || i == np - 1) {
                rg.samples.push_back({static_cast<uintptr_t>(pv), px, py, land});
            }
        }
        if (cnt == 0 || rg.samples.empty()) continue;
        rg.cx = sx / cnt;
        rg.cy = sy / cnt;
        rg.is_sea = (land_cnt == 0);
        g_reg_idx[rg.id] = g_regions.size();
        g_regions.push_back(std::move(rg));
    }
    mk_log("AO region geometry cached: %zu strategic regions (map width %d px)", g_regions.size(), g_map_width);
}

// ---- Per-hour AWACS orbit state ----------------------------------------------------------------------------------------
struct OrbitPlan {
    uintptr_t mission = 0;
    uintptr_t wing = 0;
    int owner_tag = 0;
    uintptr_t target_region = 0;
    int32_t target_rid = 0;
    uintptr_t orbit_region = 0;
    int32_t orbit_rid = 0;
    int awacs_level = 0;
    bool non_bba = false;
    double radar_km = 0.0;
    double coverage = 1.0;        // 0.25..1.0 based on radar reach to target region center
    double orbit_dist_km = 0.0;   // distance from orbit point to target region center
    bool enemy_in_orbit = false;
    bool swapped = false;
};

static std::unordered_map<uintptr_t, OrbitPlan> g_orbits;   // CAirMission* -> OrbitPlan (written on main thread before parallel pass)
static bool g_combat_swapped = false;
static bool g_in_hourly = false;

static inline const OrbitPlan *find_orbit(uintptr_t mission) {
    auto it = g_orbits.find(mission);
    return (it == g_orbits.end()) ? nullptr : &it->second;
}

// Evaluates safety + stand-off orbit region for one AWACS mission.
static inline OrbitPlan plan_orbit_for_mission(
    uintptr_t mission, uintptr_t wp, int owner_tag, const AwacsSpec &sp,
    const std::unordered_map<int32_t, std::vector<int>> &active_by_region) {
    OrbitPlan plan;
    plan.mission = mission;
    plan.wing = wp;
    plan.owner_tag = owner_tag;
    plan.awacs_level = sp.level;
    plan.non_bba = sp.non_bba;
    plan.radar_km = radar_range_of(sp);

    uint64_t target_reg = 0;
    if (!rd(mission + 0x30, &target_reg, 8) || !ptr_like(target_reg)) return plan;
    plan.target_region = static_cast<uintptr_t>(target_reg);
    rd(plan.target_region + 0x40, &plan.target_rid, 4);
    plan.orbit_region = plan.target_region;
    plan.orbit_rid = plan.target_rid;

    auto t_it = g_reg_idx.find(plan.target_rid);
    if (t_it == g_reg_idx.end()) return plan;
    const RegionGeom &trg = g_regions[t_it->second];

    // Base province & base region
    uint64_t base_ref = 0;
    if (!rd(wp + 0x30, &base_ref, 8)) return plan;
    uintptr_t base = reinterpret_cast<uintptr_t (*)(uint64_t)>(addr::AIR_BASE_RESOLVE + mk_slide())(base_ref);
    if (!ptr_like(base)) return plan;
    uintptr_t base_prov = reinterpret_cast<uintptr_t (*)(uintptr_t)>(addr::BASE_PROVINCE + mk_slide())(base);
    if (!ptr_like(base_prov)) return plan;

    uint64_t bps = 0;
    if (!rd(base_prov + 0xb8, &bps, 8) || !ptr_like(bps)) return plan;
    uint32_t bx = 0, by = 0;
    if (!rd(bps + 0xb0, &bx, 4) || !rd(bps + 0xb4, &by, 4)) return plan;
    uint64_t base_reg = 0;
    rd(base_prov + 0xc8, &base_reg, 8);
    int32_t base_rid = 0;
    if (ptr_like(base_reg)) rd(base_reg + 0x40, &base_rid, 4);

    // Helper: does region rid have any active enemy air mission against owner_tag?
    auto region_has_enemy_air = [&](int32_t rid) -> bool {
        auto it = active_by_region.find(rid);
        if (it == active_by_region.end()) return false;
        for (int etag : it->second) {
            if (is_at_war(owner_tag, etag)) return true;
        }
        return false;
    };

    // Helper: land airspace friendliness (3 = own territory, 2 = allied/access, 1 = sea/mixed, 0 = hostile territory)
    auto region_land_score = [&](const RegionGeom &rg) -> int {
        if (rg.is_sea) return 1;
        bool any_own = false, any_ally = false, any_enemy = false;
        for (const auto &ps : rg.samples) {
            if (!ps.is_land) continue;
            int32_t ow = 0;
            if (!rd(ps.prov + 0x188, &ow, 4) || ow <= 0) continue;
            if (is_at_war(owner_tag, ow)) {
                any_enemy = true;
            } else if (ow == owner_tag) {
                any_own = true;
            } else if (has_access(ow, owner_tag)) {
                any_ally = true;
            }
        }
        if (any_own && !any_enemy) return 3;
        if (any_ally && !any_enemy) return 2;
        if (any_enemy && !any_own && !any_ally) return 0;
        return 1;
    };

    struct Cand {
        const RegionGeom *rg = nullptr;
        bool enemy_air = false;
        int land_score = 1;
        double cov = 1.0;
        double best_orbit_dist = 0.0;
        bool is_base_reg = false;
    };
    std::vector<Cand> cands;

    for (const RegionGeom &rg : g_regions) {
        // Quick bounding reject on region centers (safe margin: air_range + radar + 4000 km for large regions)
        double fly_min_km = 1e9;
        double best_safe_center_d = -1.0;   // furthest reachable point in rg that still hits target border within radar_km
        double min_border_at_reach = 1e9;
        double min_center_at_reach = 1e9;

        for (const auto &spv : rg.samples) {
            double d_fly = (spv.prov == base_prov) ? 0.0 : dist_km(bx, by, spv.x, spv.y);
            if (d_fly < fly_min_km) fly_min_km = d_fly;
            if (d_fly > sp.air_range_km + 1.0) continue;

            // Min distance from this sample province to any sample province in target region
            double d_border = (rg.id == trg.id) ? 0.0 : 1e9;
            if (rg.id != trg.id) {
                for (const auto &tpv : trg.samples) {
                    double db = dist_km(spv.x, spv.y, tpv.x, tpv.y);
                    if (db < d_border) d_border = db;
                }
            }
            if (d_border > plan.radar_km + 1.0) continue;

            double dc = dist_km(spv.x, spv.y, trg.cx, trg.cy);
            if (d_border < min_border_at_reach) min_border_at_reach = d_border;
            if (dc < min_center_at_reach) min_center_at_reach = dc;
            if (dc > best_safe_center_d) best_safe_center_d = dc;
        }

        if (best_safe_center_d < 0.0) continue;   // no reachable point in rg reaches target region within radar_km

        double cov = 1.0;
        if (min_center_at_reach > plan.radar_km) {
            double span = std::max(1.0, min_center_at_reach - min_border_at_reach);
            cov = (plan.radar_km - min_border_at_reach) / span;
            if (cov < g_cfg.partial_coverage_floor) cov = g_cfg.partial_coverage_floor;
            if (cov > 1.0) cov = 1.0;
        }

        Cand cd;
        cd.rg = &rg;
        cd.enemy_air = region_has_enemy_air(rg.id);
        cd.land_score = region_land_score(rg);
        cd.cov = cov;
        cd.best_orbit_dist = best_safe_center_d;
        cd.is_base_reg = (rg.id == base_rid);
        cands.push_back(cd);
    }

    if (cands.empty()) {
        // Fallback: stay in target region
        plan.enemy_in_orbit = region_has_enemy_air(plan.target_rid);
        plan.coverage = 1.0;
        return plan;
    }

    // Sort: safest first (!enemy_air), friendliest airspace, full coverage over partial, furthest stand-off distance, prefer base region on tie.
    std::sort(cands.begin(), cands.end(), [](const Cand &a, const Cand &b) {
        if (a.enemy_air != b.enemy_air) return !a.enemy_air;
        if (a.land_score != b.land_score) return a.land_score > b.land_score;
        bool af = a.cov >= 0.999, bf = b.cov >= 0.999;
        if (af != bf) return af;
        int da = static_cast<int>(a.best_orbit_dist / 25.0);
        int db = static_cast<int>(b.best_orbit_dist / 25.0);
        if (da != db) return da > db;
        if (a.is_base_reg != b.is_base_reg) return a.is_base_reg;
        return a.rg->id < b.rg->id;
    });

    const Cand &best = cands.front();
    plan.orbit_region = best.rg->ptr;
    plan.orbit_rid = best.rg->id;
    plan.coverage = best.cov;
    plan.orbit_dist_km = best.best_orbit_dist;
    plan.enemy_in_orbit = best.enemy_air;
    return plan;
}

static inline void begin_hourly_orbits(uintptr_t active_countries) {
    refresh_config(false);
    ensure_region_cache();
    g_orbits.clear();
    g_combat_swapped = false;

    if (!active_countries) return;
    uint64_t arr = 0;
    int32_t nc = 0;
    if (!rd(active_countries, &arr, 8) || !rd(active_countries + 0xc, &nc, 4) || !ptr_like(arr) || nc < 1 || nc > 2048) {
        return;
    }

    // 1. Collect all active non-training air missions per region & find AWACS recon/patrol missions
    std::unordered_map<int32_t, std::vector<int>> active_by_region;
    struct AwacsCand {
        uintptr_t mission;
        uintptr_t wing;
        int owner_tag;
        AwacsSpec spec;
    };
    std::vector<AwacsCand> found;

    for (int i = 0; i < nc; i++) {
        uint64_t cad = 0;
        if (!rd(arr + 8ULL * i, &cad, 8) || !ptr_like(cad)) continue;
        int32_t ctag = 0;
        if (!rd(cad + 0x90, &ctag, 4) || ctag <= 0) continue;

        uint64_t marr = 0;
        int32_t nm = 0;
        if (!rd(cad + 0xb0, &marr, 8) || !rd(cad + 0xbc, &nm, 4) || !ptr_like(marr) || nm < 1 || nm > 8192) continue;

        std::unordered_set<int32_t> seen_regs;
        for (int j = 0; j < nm; j++) {
            uint64_t m = 0;
            if (!rd(marr + 8ULL * j, &m, 8) || !ptr_like(m)) continue;
            uint32_t sel = 0;
            if (!rd(m + 0x10, &sel, 4) || (sel & 0x1f7ffU) == 0) continue;   // skip idle or training-only (includes AIR_SUPERIORITY 0x1 and INTERCEPTION 0x4)
            uint64_t wp = 0;
            if (!rd(m + 0x28, &wp, 8) || !ptr_like(wp)) continue;
            int32_t cnt = 0;
            if (!rd(wp + 0x74, &cnt, 4) || cnt <= 0) continue;
            uint64_t reg = 0;
            int32_t rid = 0;
            if (!rd(m + 0x30, &reg, 8) || !ptr_like(reg) || !rd(reg + 0x40, &rid, 4) || rid <= 0) continue;

            uintptr_t var = wing_variant(static_cast<uintptr_t>(wp));
            AwacsSpec sp = inspect_variant(var);
            if (sp.is_awacs && (sel & 0xc000U) != 0) {
                // Only count as AWACS stand-off mission when flying recon (0x4000) or naval_patrol (0x8000)
                found.push_back({static_cast<uintptr_t>(m), static_cast<uintptr_t>(wp), ctag, sp});
            } else {
                if (seen_regs.insert(rid).second) active_by_region[rid].push_back(ctag);
            }
        }
    }

    for (const auto &c : found) {
        OrbitPlan op = plan_orbit_for_mission(c.mission, c.wing, c.owner_tag, c.spec, active_by_region);
        g_orbits[c.mission] = op;
    }
}

static inline bool valid_air_mission(uintptr_t mission) {
    if (!ptr_like(mission)) return false;
    uint64_t vt = 0;
    return rd(mission, &vt, 8) && vt == (0x1034abcf8ULL + mk_slide());
}

static inline void swap_orbits_for_combat() {
    if (g_combat_swapped || g_orbits.empty()) return;
    g_combat_swapped = true;
    auto recompute = reinterpret_cast<void (*)(uintptr_t)>(addr::RECOMPUTE_PATH + mk_slide());
    for (auto &kv : g_orbits) {
        OrbitPlan &op = kv.second;
        if (op.orbit_region && op.orbit_region != op.target_region && valid_air_mission(op.mission)) {
            *(uintptr_t *)(op.mission + 0x30) = op.orbit_region;
            recompute(op.mission);
            op.swapped = true;
        }
    }
}

static inline void restore_orbits_after_combat() {
    if (!g_combat_swapped) return;
    g_combat_swapped = false;
    auto recompute = reinterpret_cast<void (*)(uintptr_t)>(addr::RECOMPUTE_PATH + mk_slide());
    for (auto &kv : g_orbits) {
        OrbitPlan &op = kv.second;
        if (op.swapped && op.target_region) {
            if (valid_air_mission(op.mission)) {
                *(uintptr_t *)(op.mission + 0x30) = op.target_region;
                recompute(op.mission);
            }
            op.swapped = false;
        }
    }
}

// Removes AWACS missions whose stand-off orbit_region != region from a CPdxArray of 24-byte combat entries.
static inline void filter_combat_list(uintptr_t arr, uintptr_t current_region) {
    if (!arr || !current_region) return;
    uint64_t data = 0;
    int32_t cnt = 0;
    if (!rd(arr, &data, 8) || !rd(arr + 0xc, &cnt, 4) || !ptr_like(data) || cnt < 1 || cnt > 8192) return;
    int32_t write = 0;
    for (int32_t i = 0; i < cnt; i++) {
        uintptr_t entry = static_cast<uintptr_t>(data) + 24ULL * i;
        uintptr_t m = 0;
        rd(entry, &m, 8);
        const OrbitPlan *op = m ? find_orbit(m) : nullptr;
        if (op && op->orbit_region != current_region) {
            continue;   // AWACS is orbiting in another region -> excluded from combat here
        }
        if (write != i) {
            std::memmove(reinterpret_cast<void *>(static_cast<uintptr_t>(data) + 24ULL * write),
                         reinterpret_cast<const void *>(entry), 24);
        }
        write++;
    }
    if (write != cnt) {
        *(int32_t *)(arr + 0xc) = write;
    }
}

// Projects airborne radar fog-of-war visibility onto target_region provinces covered by active AWACS wings of country (or allies).
static inline void apply_awacs_fog(uintptr_t fog_map, uintptr_t country_obj_ptr, bool include_allies) {
    if (!fog_map || !country_obj_ptr || g_cfg.radar_fog_intel <= 0 || g_orbits.empty()) return;
    int32_t ctag = 0;
    if (!rd(country_obj_ptr + 0x8, &ctag, 4) || ctag <= 0) return;

    ensure_region_cache();
    auto fog_add = reinterpret_cast<void (*)(uintptr_t, int32_t, int32_t)>(addr::FOG_ADD_PROV + mk_slide());

    for (const auto &kv : g_orbits) {
        const OrbitPlan &op = kv.second;
        if (!op.target_region) continue;
        if (op.owner_tag != ctag) {
            if (!include_allies || is_at_war(ctag, op.owner_tag) || !has_access(op.owner_tag, ctag)) continue;
        }
        int32_t active = 0;
        if (!rd(op.mission + 0xe0, &active, 4) || active <= 0) continue;

        uint64_t parr = 0;
        int32_t np = 0;
        if (!rd(op.target_region + 0x8, &parr, 8) || !rd(op.target_region + 0x14, &np, 4) || !ptr_like(parr) || np < 1 || np > 8192) {
            continue;
        }

        const RegionGeom *orb_geom = nullptr;
        if (op.coverage < 0.999) {
            auto oit = g_reg_idx.find(op.orbit_rid);
            if (oit != g_reg_idx.end()) orb_geom = &g_regions[oit->second];
        }

        for (int32_t i = 0; i < np; i++) {
            uint64_t pv = 0;
            if (!rd(parr + 8ULL * i, &pv, 8) || !ptr_like(pv)) continue;
            int32_t pid = 0;
            if (!rd(pv + 0x9c, &pid, 4) || pid <= 0) continue;

            if (orb_geom) {
                uint64_t ps = 0;
                if (!rd(pv + 0xb8, &ps, 8) || !ptr_like(ps)) continue;
                uint32_t px = 0, py = 0;
                if (!rd(ps + 0xb0, &px, 4) || !rd(ps + 0xb4, &py, 4)) continue;
                double dmin = 1e9;
                for (const auto &spv : orb_geom->samples) {
                    double d = dist_km(px, py, spv.x, spv.y);
                    if (d < dmin) dmin = d;
                }
                if (dmin > op.radar_km + 1.0) continue;
            }
            fog_add(fog_map, pid, g_cfg.radar_fog_intel);
        }
    }
}

}  // namespace ao
