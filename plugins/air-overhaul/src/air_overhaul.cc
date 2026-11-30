// Plugin air-overhaul: air combat, mission, and stand-off AWACS overhaul for Millennium Dawn.
// Balance parameters live in ../data/balance.json (loaded via nf_balance.h).
// Diagnostics and probes live in ../dev/.
#include "ao_awacs.h"
#include "../dev/ao_dev.inc"

extern "C" {

MK_ORIG(ao_hourly_update, void, (uintptr_t, uintptr_t));
MK_HOOK(ao_hourly_update, void, (uintptr_t mgr, uintptr_t active_countries)) {
    ao::g_in_hourly = true;
    ao::g_orbits.clear();
    ao::g_combat_swapped = false;
    mkhook_orig_ao_hourly_update(mgr, active_countries);
    ao::restore_orbits_after_combat();
    ao_dev::log_hourly_summary(mk::hours());
    ao::g_in_hourly = false;
}

MK_ORIG(ao_air_threads, void, (uintptr_t, uintptr_t));
MK_HOOK(ao_air_threads, void, (uintptr_t mgr, uintptr_t cad_array)) {
    if (ao::g_in_hourly) ao::begin_hourly_orbits(cad_array);
    mkhook_orig_ao_air_threads(mgr, cad_array);
}

MK_ORIG(ao_active_planes, int32_t, (uintptr_t, uintptr_t, int64_t));
MK_HOOK(ao_active_planes, int32_t, (uintptr_t mission, uintptr_t airbase, int64_t eff)) {
    int32_t r = mkhook_orig_ao_active_planes(mission, airbase, eff);
    if (r == 0 && ao::g_in_hourly && eff >= ao::g_cfg.min_eff_raw && ao::find_orbit(mission)) {
        uint64_t wp = 0;
        int32_t cnt = 0;
        if (ao::rd(mission + 0x28, &wp, 8) && ao::ptr_like(wp) && ao::rd(wp + 0x74, &cnt, 4) && cnt > 0) {
            return 1;
        }
    }
    return r;
}

MK_ORIG(ao_air_sup, void, (uintptr_t, uint32_t));
MK_HOOK(ao_air_sup, void, (uintptr_t mission, uint32_t mission_type)) {
    mkhook_orig_ao_air_sup(mission, mission_type);
    if (!ao::g_in_hourly) return;
    if ((mission_type & 0xc000U) == 0) return;   // RECON (0x4000) or NAVAL_PATROL (0x8000)
    const ao::OrbitPlan *op = ao::find_orbit(mission);
    if (!op) return;
    int64_t cur = 0;
    if (!ao::rd(mission + 0xe8, &cur, 8) || cur <= 0) return;
    int64_t eff = 100000;
    ao::rd(mission + 0xd8, &eff, 8);
    double eff_scale = std::clamp(static_cast<double>(eff) / 100000.0, 0.0, 1.0);
    double factor = ao::g_cfg.air_sup_mult * op->coverage * eff_scale;
    *(int64_t *)(mission + 0xe8) = static_cast<int64_t>(std::llround(static_cast<double>(cur) * factor));
}

MK_ORIG(ao_recon_tick, void, (uintptr_t, int32_t));
MK_HOOK(ao_recon_tick, void, (uintptr_t mission, int32_t plane_count)) {
    int32_t n = plane_count;
    if (ao::g_in_hourly && n > 0) {
        const ao::OrbitPlan *op = ao::find_orbit(mission);
        if (op) {
            int64_t eff = 100000;
            ao::rd(mission + 0xd8, &eff, 8);
            double eff_scale = std::clamp(static_cast<double>(eff) / 100000.0, 0.0, 1.0);
            int32_t scaled = static_cast<int32_t>(std::llround(static_cast<double>(n) * ao::g_cfg.recon_mult * op->coverage * eff_scale));
            if (scaled < 1) scaled = 1;
            n = scaled;
        }
    }
    mkhook_orig_ao_recon_tick(mission, n);
}

MK_ORIG(ao_combat_country, void, (uintptr_t, uintptr_t));
MK_HOOK(ao_combat_country, void, (uintptr_t country_air_data, uintptr_t active_countries)) {
    if (ao::g_in_hourly) ao::swap_orbits_for_combat();
    mkhook_orig_ao_combat_country(country_air_data, active_countries);
}

MK_ORIG(ao_combat_resolve, void, (uintptr_t, uint32_t, uintptr_t, uintptr_t, uintptr_t));
MK_HOOK(ao_combat_resolve, void, (uintptr_t region, uint32_t prov_id, uintptr_t country_tag_ptr,
                                  uintptr_t attackers, uintptr_t defenders)) {
    if (ao::g_in_hourly && !ao::g_orbits.empty()) {
        ao::filter_combat_list(attackers, region);
        ao::filter_combat_list(defenders, region);
    }
    mkhook_orig_ao_combat_resolve(region, prov_id, country_tag_ptr, attackers, defenders);
}

MK_ORIG(ao_mission_exec, void, (uintptr_t));
MK_HOOK(ao_mission_exec, void, (uintptr_t mission)) {
    if (ao::g_in_hourly) ao::restore_orbits_after_combat();
    mkhook_orig_ao_mission_exec(mission);
}

MK_ORIG(ao_fog_update, void, (uintptr_t, uintptr_t, uintptr_t, uint8_t));
MK_HOOK(ao_fog_update, void, (uintptr_t fog_map, uintptr_t country, uintptr_t gs, uint8_t include_allies)) {
    mkhook_orig_ao_fog_update(fog_map, country, gs, include_allies);
    ao::apply_awacs_fog(fog_map, country, include_allies != 0);
}

}  // extern "C"

MK_COMMAND(status, "mk_air_overhaul", "Show air-overhaul plugin status, balance.json, and active AWACS orbits.", mk::NoArgs) {
    ao::refresh_config(true);
    mk_ao_dump();
    reply.say("air-overhaul active; date %s; balance=%s; regions=%zu; active_awacs=%zu; radar=[%.0f,%.0f,%.0f,%.0f,%.0f]km sup=%.1fx recon=%.1fx",
              mk::format_date(mk::hours()).c_str(),
              ao::g_df.loaded ? "loaded" : "fallback",
              ao::g_regions.size(),
              ao::g_orbits.size(),
              ao::g_cfg.radar_km[0], ao::g_cfg.radar_km[1], ao::g_cfg.radar_km[2],
              ao::g_cfg.radar_km[3], ao::g_cfg.radar_km[4],
              ao::g_cfg.air_sup_mult, ao::g_cfg.recon_mult);
}

extern "C" __attribute__((visibility("default"))) int nf_selftest(char *msg, size_t cap) {
    const uintptr_t s = mk_slide();
    const uintptr_t lo = 0x100000000ULL + s;
    const uintptr_t hi = 0x104000000ULL + s;
    struct V { const char *n; uintptr_t a; } vt[] = {
        {"CAirMission", 0x1034abcf8},
        {"CAirRegionCombatData", 0x1034ac358},
        {"CAirWing", 0x1034ac5f8},
        {"CEquipmentVariant", 0x10357de88}
    };
    for (auto &v : vt) {
        uint64_t w = 0;
        if (!ao::rd(v.a + s, &w, 8) || w < lo || w >= hi) {
            std::snprintf(msg, cap, "vtable %s at 0x%lx does not point into the executable (got 0x%llx)",
                          v.n, static_cast<unsigned long>(v.a), static_cast<unsigned long long>(w));
            return 1;
        }
    }
    std::snprintf(msg, cap, "4 vtables inside the executable, 6 AWACS hooks ready");
    return 0;
}
