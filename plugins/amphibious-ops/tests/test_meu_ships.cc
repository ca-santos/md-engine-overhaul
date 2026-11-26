// Offline unit tests for meu_ships.h (Phase 5).
#include <cassert>
#include <cstdio>
#include "../src/meu_ships.h"

using namespace amph::meu;

int main() {
    Config cfg;
    assert(load_config_from_file("plugins/amphibious-ops/data/meu_config.json", cfg));

    auto make_ship = [&](uint64_t key, const std::string &hull, const std::vector<std::string> &mods) {
        ShipCapacity s;
        s.ship_key = key;
        s.task_force_key = 0x5000;
        s.hull_id = hull;
        s.module_ids = mods;
        s.slots = compute_ship_slots(cfg, hull, mods);
        return s;
    };

    // LHA without well deck vs LPD with well deck
    ShipCapacity lha = make_ship(1, "helicopter_operator_hull_3",
        {"module_light_flight_deck_3", "module_amphib_aviation_hangar_1", "module_helipads_2"});
    ShipCapacity lpd = make_ship(2, "helicopter_operator_hull_2",
        {"module_light_flight_deck_1", "module_amphib_well_deck_1", "module_helipads_2"});

    DivisionDemand inf{101, Role::INFANTRY, 10.0, 2.0, true, true};
    DivisionDemand arm{102, Role::ARMOR, 6.0, 2.5, true, true};
    DivisionDemand avn{103, Role::AVIATION, 4.0, 1.5, true, true};

    ArgReservationMap res;

    // 1. LHA alone cannot carry ARMOR (no well deck)
    {
        EmbarkSolution sol = solve_embark(cfg, 1, EmbarkMode::COMBAT, {inf, arm, avn}, {lha}, res);
        assert(!sol.ok);
    }

    // Small LPD: hull_1 (no heavy bonus) + well_deck_1 (heavy 6): COMBAT heavy = 6*0.75 = 4.5 < 6 (fails), ADMIN = 6.0 (fits)
    ShipCapacity lpd_small = make_ship(4, "helicopter_operator_hull_1", {"module_amphib_well_deck_1"});

    // 2. LHA + small LPD in COMBAT mode (75%): armor needs 6.0 heavy, only 4.5 available -> fails
    {
        EmbarkSolution sol = solve_embark(cfg, 1, EmbarkMode::COMBAT, {inf, arm, avn}, {lha, lpd_small}, res);
        assert(!sol.ok);
    }

    // 3. In ADMIN mode (100%): small LPD heavy = 6.0 >= 6.0 -> succeeds
    {
        EmbarkSolution sol = solve_embark(cfg, 1, EmbarkMode::ADMIN, {inf, arm, avn}, {lha, lpd_small}, res);
        assert(sol.ok);
        assert(sol.assignments.size() == 3);
    }

    // 4. A well_deck_2 LPD (heavy 15*0.75) -> COMBAT mode succeeds
    ShipCapacity lpd2 = make_ship(3, "helicopter_operator_hull_2",
        {"module_light_flight_deck_1", "module_amphib_well_deck_2"});
    {
        EmbarkSolution sol = solve_embark(cfg, 1, EmbarkMode::COMBAT, {inf, arm, avn}, {lha, lpd2}, res);
        assert(sol.ok);
        assert(sol.assignments.size() == 3);
    }

    // 5. ARG reservation blocks another MEU from using reserved ships
    assert(reserve_ship(res, lha.ship_key, 1));
    assert(reserve_ship(res, lpd2.ship_key, 1));
    assert(!reserve_ship(res, lha.ship_key, 2));
    {
        EmbarkSolution sol = solve_embark(cfg, 2, EmbarkMode::COMBAT, {inf}, {lha, lpd2}, res);
        assert(!sol.ok);
    }
    release_meu_reservations(res, 1);
    {
        EmbarkSolution sol = solve_embark(cfg, 2, EmbarkMode::COMBAT, {inf}, {lha, lpd2}, res);
        assert(sol.ok);
    }

    // 6. Combat mode rejects non-amphibious or over-width divisions, Admin allows over-width
    DivisionDemand over_cap{104, Role::INFANTRY, 10.0, 2.0, true, false};
    assert(!solve_embark(cfg, 2, EmbarkMode::COMBAT, {over_cap}, {lha, lpd2}, res).ok);
    assert(solve_embark(cfg, 2, EmbarkMode::ADMIN, {over_cap}, {lha, lpd2}, res).ok);

    puts("meu_ships tests: ok");
    return 0;
}
