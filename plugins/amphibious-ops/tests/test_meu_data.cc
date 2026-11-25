// Offline unit test for meu_json.h and meu_data.h (Fase 2).
#include <cassert>
#include <cmath>
#include <cstdio>
#include "../src/meu_data.h"

using namespace amph::meu;

int main() {
    Config cfg;
    bool ok = load_config_from_file("plugins/amphibious-ops/data/meu_config.json", cfg);
    if (!ok) {
        fprintf(stderr, "load_config_from_file failed: %s\n", cfg.last_error.c_str());
        return 1;
    }
    assert(cfg.loaded);
    assert(cfg.roles.size() == 7);

    // 1. Light infantry only -> passes INFANTARIA, NEVER passes BLINDADOS, amphibious capable
    {
        std::vector<TemplateSlot> slots = {
            {"L_Inf_Bat", true, 3.0, 2, false, false},
        };
        TemplateEval ev = evaluate_template(cfg, slots, 3, 0);
        assert(ev.amphibious_capable);
        assert(ev.width_cap == 18);
        assert(ev.embarkable_assault);
        assert(ev.verdicts[Role::INFANTARIA].eligible);
        assert(!ev.verdicts[Role::BLINDADOS].eligible);
        assert(!ev.verdicts[Role::COMANDO].eligible);
    }

    // 2. Mech_Marine_Bat -> passes BOTH INFANTARIA and BLINDADOS
    {
        std::vector<TemplateSlot> slots = {
            {"Mech_Marine_Bat", true, 4.0, 1, true, false},
        };
        TemplateEval ev = evaluate_template(cfg, slots, 1, 0);
        assert(ev.amphibious_capable);
        assert(ev.verdicts[Role::INFANTARIA].eligible);
        assert(ev.verdicts[Role::BLINDADOS].eligible);
        assert(ev.embarkable_assault); // CW 4 <= cap 8
    }

    // 3. Mechanized standard (Mech_Inf_Bat) -> counts 50% in INFANTARIA (< 60%), fails amphibious_capable
    {
        std::vector<TemplateSlot> slots = {
            {"Mech_Inf_Bat", true, 4.0, 2, false, false},
        };
        TemplateEval ev = evaluate_template(cfg, slots, 4, 0);
        assert(!ev.amphibious_capable);
        assert(ev.offending_battalions.size() == 1 && ev.offending_battalions[0] == "Mech_Inf_Bat");
        assert(!ev.verdicts[Role::INFANTARIA].eligible);
        assert(ev.verdicts[Role::BLINDADOS].eligible);
    }

    // 4. Support units never break amphibious_capable
    {
        std::vector<TemplateSlot> slots = {
            {"L_Marine_Bat", true, 3.0, 2, true, false},
            {"combat_service_support_company", false, 1.0, 1, false, false},
            {"communications_company", false, 2.0, 1, false, false},
        };
        TemplateEval ev = evaluate_template(cfg, slots, 2, 0); // width = 9 <= cap 12
        assert(ev.amphibious_capable);
        assert(ev.offending_battalions.empty());
        assert(ev.verdicts[Role::INFANTARIA].eligible);
        assert(ev.verdicts[Role::LOGISTICA].eligible);
        assert(ev.verdicts[Role::COMANDO].eligible);
        assert(ev.embarkable_assault);
    }

    // 5. Tech level 0 and width cap overflow + national modifier
    {
        std::vector<TemplateSlot> slots = {
            {"L_Marine_Bat", true, 3.0, 3, true, false}, // CW 9
        };
        assert(!evaluate_template(cfg, slots, 0, 0).embarkable_assault);
        assert(!evaluate_template(cfg, slots, 1, 0).embarkable_assault); // 9 > 8
        assert(evaluate_template(cfg, slots, 1, +2).embarkable_assault); // 9 <= 10
        assert(!evaluate_template(cfg, slots, 2, -4).embarkable_assault); // 9 > 8
    }

    // 6. Recipes
    assert(find_recipe(cfg, "USA")->required.size() == 3);
    assert(find_recipe(cfg, "BRA")->required.size() == 3);
    assert(find_recipe(cfg, "XYZ")->id == "DEFAULT");

    // 7. Ship typed slots via modules only (LHA without well deck vs LHD/LPD with well deck)
    {
        // Flight 0 LHA (America/Tripoli): flight_deck + hangar + helipads, NO well_deck
        ShipSlots america = compute_ship_slots(cfg, "helicopter_operator_hull_3",
            {"module_light_flight_deck_3", "module_amphib_aviation_hangar_1", "module_helipads_2"});
        assert(america.aviation > 0);
        assert(america.troops > 0);
        assert(!america.has_well_deck);
        assert(america.heavy == 0); // cannot carry armor onto beach without well deck

        // San Antonio LPD / Wasp LHD with well deck
        ShipSlots lpd = compute_ship_slots(cfg, "helicopter_operator_hull_2",
            {"module_light_flight_deck_1", "module_amphib_well_deck_1", "module_helipads_2"});
        assert(lpd.has_well_deck && lpd.has_vehicle_deck);
        assert(lpd.heavy > 0);
    }

    puts("meu_data tests: ok");
    return 0;
}
