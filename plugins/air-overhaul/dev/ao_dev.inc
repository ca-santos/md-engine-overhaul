// ao_dev.inc: diagnostic entry points for air-overhaul (included inside air_overhaul.cc).
// Switch: ao_diag_log (exported volatile int) or env NF_AO_DIAG=1 enables verbose per-tick AWACS orbit logging.

extern "C" __attribute__((visibility("default"))) volatile int ao_diag_log = 0;

namespace ao_dev {

static inline bool diag_enabled() {
    if (ao_diag_log) return true;
    static int env_on = -1;
    if (env_on < 0) {
        const char *e = std::getenv("NF_AO_DIAG");
        env_on = (e && *e && std::strcmp(e, "0") != 0) ? 1 : 0;
    }
    return env_on != 0;
}

static inline void log_hourly_summary(int hour) {
    static const bool prod = std::getenv("NF_PROD") && std::strcmp(std::getenv("NF_PROD"), "1") == 0;
    if (prod) return;
    static int budget = 24;
    if (!diag_enabled() && budget <= 0) return;
    if (ao::g_orbits.empty()) return;
    if (!diag_enabled()) budget--;
    mk_log("AO hour %d: %zu active AWACS stand-off mission(s) (sup=%.2fx, recon=%.2fx)",
           hour, ao::g_orbits.size(), ao::g_cfg.air_sup_mult, ao::g_cfg.recon_mult);
    int n = 0;
    for (const auto &kv : ao::g_orbits) {
        if (n++ >= 16) break;
        const ao::OrbitPlan &op = kv.second;
        int64_t raw_sup = 0;
        ao::rd(op.mission + 0xe8, &raw_sup, 8);
        mk_log("  AWACS mission=%p tag=%d lv=%d%s radar=%.0fkm | target=%d '%s' -> orbit=%d '%s' (standoff=%.0fkm cov=%.2f enemy_in_orbit=%d) sup=%.1f",
               reinterpret_cast<void *>(op.mission), op.owner_tag, op.awacs_level,
               op.non_bba ? "(nonBBA)" : "", op.radar_km,
               op.target_rid, ao::region_name(op.target_region).c_str(),
               op.orbit_rid, ao::region_name(op.orbit_region).c_str(),
               op.orbit_dist_km, op.coverage, op.enemy_in_orbit ? 1 : 0,
               static_cast<double>(raw_sup) / 100000.0);
    }
}

}  // namespace ao_dev

extern "C" __attribute__((visibility("default"))) void mk_ao_dump() {
    ao::refresh_config(true);
    ao::ensure_region_cache();
    mk_log("AO DUMP: regions=%zu orbits=%zu radar=[%.0f,%.0f,%.0f,%.0f,%.0f]km sup=%.2fx recon=%.2fx",
           ao::g_regions.size(), ao::g_orbits.size(),
           ao::g_cfg.radar_km[0], ao::g_cfg.radar_km[1], ao::g_cfg.radar_km[2],
           ao::g_cfg.radar_km[3], ao::g_cfg.radar_km[4],
           ao::g_cfg.air_sup_mult, ao::g_cfg.recon_mult);
    for (const auto &kv : ao::g_orbits) {
        const ao::OrbitPlan &op = kv.second;
        int64_t raw_sup = 0;
        int32_t planes = 0;
        ao::rd(op.mission + 0xe8, &raw_sup, 8);
        ao::rd(op.mission + 0xe0, &planes, 4);
        mk_log("  mission=%p tag=%d planes=%d lv=%d radar=%.0fkm target=%d '%s' orbit=%d '%s' cov=%.2f enemy_in_orbit=%d sup=%.1f",
               reinterpret_cast<void *>(op.mission), op.owner_tag, planes, op.awacs_level, op.radar_km,
               op.target_rid, ao::region_name(op.target_region).c_str(),
               op.orbit_rid, ao::region_name(op.orbit_region).c_str(),
               op.coverage, op.enemy_in_orbit ? 1 : 0,
               static_cast<double>(raw_sup) / 100000.0);
    }
}
