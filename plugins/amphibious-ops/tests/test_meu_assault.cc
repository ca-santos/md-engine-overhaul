// Offline unit tests for meu_assault.h (Phase 7).
#include <cassert>
#include <cstdio>
#include "../src/meu_assault.h"

using namespace amph::meu;

int main() {
    Config cfg;
    assert(load_config_from_file("plugins/amphibious-ops/data/meu_config.json", cfg));

    ShipCapacity lha{1, 0x5000, "helicopter_operator_hull_3",
        {"module_light_flight_deck_3"}, 22.0,
        compute_ship_slots(cfg, "helicopter_operator_hull_3", {"module_light_flight_deck_3"}), 0};
    ShipCapacity lsd{2, 0x5000, "helicopter_operator_hull_2",
        {"module_amphib_well_deck_1"}, 18.0,
        compute_ship_slots(cfg, "helicopter_operator_hull_2", {"module_amphib_well_deck_1"}), 0};

    GroupRegistry reg;
    uint64_t gid = create_group(reg, cfg, 133, "USA", "26th MEU");
    MeuGroup *grp = find_group(reg, gid);
    grp->members.push_back({101, 1, "BLT", Role::INFANTRY, Role::NONE, Role::INFANTRY, 12.0, 2.0, true, true, false, 1562});
    grp->members.push_back({102, 2, "Armor", Role::ARMOR, Role::NONE, Role::ARMOR, 6.0, 2.5, true, true, false, 1562});
    grp->members.push_back({103, 3, "Recon", Role::RAID, Role::NONE, Role::RAID, 4.0, 0.8, true, true, false, 1562});
    grp->members.push_back({104, 4, "ACE", Role::AVIATION, Role::NONE, Role::AVIATION, 4.0, 1.2, true, true, false, 1562});

    // 1. ADMIN mode cannot launch an amphibious assault
    grp->embark_mode = EmbarkMode::ADMIN;
    assert(!build_assault_plan(cfg, *grp, {lha, lsd}, 20.0, true).valid);

    // 2. COMBAT mode beyond 25 nm (and not adjacent) fails
    grp->embark_mode = EmbarkMode::COMBAT;
    assert(!build_assault_plan(cfg, *grp, {lha, lsd}, 45.0, false).valid);

    // 3. Valid COMBAT assault within 25 nm: slowest ship speed = 18.0 knots, 360h sustainment
    AssaultPlan p = build_assault_plan(cfg, *grp, {lha, lsd}, 20.0, true, true);
    assert(p.valid);
    assert(p.convoy_speed_knots == 18.0);
    assert(p.sustainment_hours == 360.0);
    assert(p.items.size() == 4);

    bool saw_w1_mv22 = false, saw_w2_aav = false, saw_w2_lcac = false, saw_ship_air = false;
    for (const auto &it : p.items) {
        if (it.role == Role::RAID && it.wave == 1 && it.connector == ConnectorType::MV22_VERTICAL) saw_w1_mv22 = true;
        if (it.role == Role::INFANTRY && it.wave == 2 && it.connector == ConnectorType::AAV_ACV_SURFACE) saw_w2_aav = true;
        if (it.role == Role::ARMOR && it.wave == 2 && it.connector == ConnectorType::LCAC_HEAVY) saw_w2_lcac = true;
        if (it.role == Role::AVIATION && it.wave == 0 && !it.lands_on_beach && it.connector == ConnectorType::SHIP_BASED_AIR) saw_ship_air = true;
    }
    assert(saw_w1_mv22 && saw_w2_aav && saw_w2_lcac && saw_ship_air);

    // 4. 15-day sea sustainment ticks down at sea and resets in friendly port
    SeaSustainmentState sust;
    tick_sea_sustainment(cfg, sust, 0.0, true);
    assert(sust.hours_remaining == 360.0);
    tick_sea_sustainment(cfg, sust, 120.0, false);
    assert(sust.hours_remaining == 240.0);
    tick_sea_sustainment(cfg, sust, 300.0, false);
    assert(sust.hours_remaining == 0.0);
    tick_sea_sustainment(cfg, sust, 1.0, true);
    assert(sust.hours_remaining == 360.0);

    puts("meu_assault tests: ok");
    return 0;
}
