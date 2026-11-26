// Offline unit tests for meu_effects.h.
#include <cassert>
#include <cstdio>
#include "../src/meu_effects.h"

using namespace amph::meu;

static GroupMember mk(uint64_t k, Role p, Role s = Role::NONE) { GroupMember m; m.unit_key = k; m.primary_role = p; m.secondary_role = s; return m; }

int main() {
    Config cfg;
    assert(load_config_from_file("plugins/amphibious-ops/data/meu_config.json", cfg));
    const EffectsCfg &E = cfg.effects;
    assert(E.roles.size() == 7 && !E.support.empty() && E.stats.count("attack") && E.stats.at("supply_use").good_up == false);

    GroupRegistry reg;
    uint64_t gid = create_group(reg, cfg, 133, "CUSTOM");
    MeuGroup *g = find_group(reg, gid);
    g->members = {mk(1, Role::INFANTRY), mk(2, Role::ARMOR), mk(3, Role::LOGISTICS)};
    g->cohesion = 100.0;

    auto P = [&](Role r, const char *st) { return cfg.effects.roles.at(r).present.at(st); };   // values come from the config, so tuning the numbers does not break the test
    // 1. present effects add up and carry the right sign
    GroupEffects fx = compute_group_effects(cfg, *g, {});
    assert(std::fabs(fx.value("defense") - (P(Role::INFANTRY, "defense") + P(Role::ARMOR, "defense"))) < 1e-9);        // infantry up, armor down
    assert(std::fabs(fx.value("soft_attack") - (P(Role::INFANTRY, "soft_attack") + P(Role::ARMOR, "soft_attack") + P(Role::LOGISTICS, "soft_attack"))) < 1e-9 && std::fabs(fx.value("hard_attack") - (P(Role::INFANTRY, "hard_attack") + P(Role::ARMOR, "hard_attack") + P(Role::LOGISTICS, "hard_attack"))) < 1e-9);   // the two sides of the coin
    assert(std::fabs(fx.value("sustain_days") - P(Role::LOGISTICS, "sustain_days")) < 1e-9);             // logistics
    assert(std::fabs(fx.value("supply_use") - (P(Role::ARMOR, "supply_use") + P(Role::LOGISTICS, "supply_use"))) < 1e-9);     // armor drawback + logistics benefit
    assert(std::fabs(fx.value("prep_time") - P(Role::ARMOR, "prep_time")) < 1e-9);               // armor slows the preparation, nobody speeds it up

    // 2. cohesion scales benefits AND drawbacks of the roles (owner decision 2026-11-26)
    g->cohesion = 50.0;
    GroupEffects half = compute_group_effects(cfg, *g, {});
    assert(std::fabs(half.value("soft_attack") - 0.5 * fx.value("soft_attack")) < 1e-9);   // benefits and drawbacks halved
    assert(std::fabs(half.value("prep_time") - 0.5 * P(Role::ARMOR, "prep_time")) < 1e-9);
    g->cohesion = 100.0;

    // 3. a missing role of the recipe is penalised; CUSTOM has no required roles
    uint64_t gid2 = create_group(reg, cfg, 133, "USA");
    MeuGroup *u = find_group(reg, gid2); u->members = {mk(10, Role::INFANTRY)};
    GroupEffects miss = compute_group_effects(cfg, *u, {});
    bool saw_missing = false; for (const auto &l : miss.lines) if (l.source.rfind("missing:", 0) == 0) saw_missing = true;
    assert(saw_missing);
    GroupEffects none = compute_group_effects(cfg, *g, {});
    for (const auto &l : none.lines) assert(l.source.rfind("missing:", 0) != 0);

    // 4. a secondary role counts half; a second division of the same role adds extra_unit_factor
    g->members = {mk(1, Role::INFANTRY, Role::ARMOR)};
    GroupEffects sec = compute_group_effects(cfg, *g, {});
    assert(std::fabs(sec.value("hard_attack") - (P(Role::INFANTRY, "hard_attack") + P(Role::ARMOR, "hard_attack") * 0.5)) < 1e-9);
    g->members = {mk(1, Role::ARMOR), mk(2, Role::ARMOR)};
    GroupEffects two = compute_group_effects(cfg, *g, {});
    assert(std::fabs(two.value("hard_attack") - P(Role::ARMOR, "hard_attack") * 1.35) < 1e-9);

    // 5. a weak division (below the present strength threshold) does not count
    g->members = {mk(1, Role::ARMOR)};
    std::map<uint64_t, double> weak = {{1, 0.2}};
    assert(compute_group_effects(cfg, *g, {}, &weak).value("hard_attack") == 0.0);

    // 6. support ships: tier scaling, cap, and the half effect without a LOGISTICS division
    g->members = {mk(1, Role::INFANTRY)};
    GroupEffects s0 = compute_group_effects(cfg, *g, {"support_ship_1", "support_ship_2", "repair_ship_1"});
    assert(std::fabs(s0.value("sustain_days") - 1.5 * (1.0 + 1.5) * 0.5) < 1e-9);   // tiers 1 and 2 (1.0 + 1.5) at half effect
    assert(std::fabs(s0.value("embarked_recovery") - 0.04 * 0.5) < 1e-9);
    g->members = {mk(1, Role::INFANTRY), mk(2, Role::LOGISTICS)};
    GroupEffects s1 = compute_group_effects(cfg, *g, {"floating_harbor_equipment_1"});
    assert(std::fabs(s1.value("landing_org") - (P(Role::LOGISTICS, "landing_org") + 0.08)) < 1e-9 && std::fabs(s1.value("prep_time") + 0.05) < 1e-9);

    // 7. combat bonus: the landing windows
    g->members = {mk(1, Role::INFANTRY), mk(2, Role::FIRES)};
    GroupEffects cb = compute_group_effects(cfg, *g, {});
    double a = 0, d = 0;
    combat_bonus(cfg, cb, -1.0, a, d); assert(std::fabs(a) < 1e-9 && std::fabs(d - cb.value("defense")) < 1e-9);          // never landed: no window, only the generic defence
    combat_bonus(cfg, cb, 10.0, a, d); assert(std::fabs(a - cb.value("landing_attack")) < 1e-9 && std::fabs(d - (cb.value("defense") + cb.value("beachhead_defense"))) < 1e-9);          // inside both windows
    combat_bonus(cfg, cb, 60.0, a, d); assert(std::fabs(a) < 1e-9 && std::fabs(d - (cb.value("defense") + cb.value("beachhead_defense"))) < 1e-9);                 // landing window (48 h) over, beachhead (72 h) still on
    combat_bonus(cfg, cb, 100.0, a, d); assert(std::fabs(a) < 1e-9 && std::fabs(d - cb.value("defense")) < 1e-9);

    // 8. formatting
    assert(format_effect(E, "attack", 0.08) == "+8%" && format_effect(E, "sustain_days", -7.0) == "-7 d" && format_effect(E, "supply_use", -0.12) == "-12%");

    // 8. balance guard (owner request): a complete group at full cohesion has a positive net of the four combat stats, for every recipe, with and without a LOGISTICS secondary role
    for (const auto &kv : cfg.recipes) { const Recipe &rc = kv.second;
        for (int sec = 0; sec < 2; sec++) {
            g->members.clear(); g->cohesion = 100.0; uint64_t k = 100; std::vector<Role> all = rc.required; for (Role r : rc.optional) all.push_back(r);
            for (Role r : all) g->members.push_back(mk(k++, r, sec && r != Role::LOGISTICS ? Role::LOGISTICS : Role::NONE));
            g->recipe_id = rc.id; GroupEffects ge = compute_group_effects(cfg, *g, {});
            double net = ge.value("soft_attack") + ge.value("hard_attack") + ge.value("defense") + ge.value("breakthrough");
            if (net <= 0.0) { fprintf(stderr, "recipe %s (secondary %d): combat net %+.3f is not positive\n", rc.id.c_str(), sec, net); return 1; }
        }
    }
    puts("meu_effects tests: ok");
    return 0;
}
