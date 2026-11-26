// Offline unit tests for meu_cohesion.h (Phase 6).
#include <cassert>
#include <cstdio>
#include "../src/meu_cohesion.h"

using namespace amph::meu;

int main() {
    Config cfg;
    assert(load_config_from_file("plugins/amphibious-ops/data/meu_config.json", cfg));

    GroupRegistry reg;
    uint64_t gid = create_group(reg, cfg, 133, "USA", "MEU Cohesion Test");
    MeuGroup *grp = find_group(reg, gid);

    // Add required members for a ready recipe
    grp->members.push_back({0x201, 1, "Inf", Role::INFANTRY, Role::NONE, Role::INFANTRY, 10.0, 2.0, true, true, false, 1562});
    grp->members.push_back({0x202, 2, "Arm", Role::ARMOR, Role::NONE, Role::ARMOR, 4.0, 1.5, true, true, false, 1562});
    grp->members.push_back({0x203, 3, "Avn", Role::AVIATION, Role::NONE, Role::AVIATION, 2.0, 1.0, true, true, false, 1562});
    grp->members.push_back({0x204, 4, "Cmd", Role::COMMAND, Role::NONE, Role::COMMAND, 2.0, 0.5, true, true, false, 1562});

    // 1. Near anchor (<= 50 km) gains cohesion
    grp->cohesion = 80.0;
    CohesionTickResult r1 = update_cohesion_tick(cfg, *grp, 30.0, 1.0, true);
    assert(r1.new_cohesion > 80.0);

    // 2. Mid distance (50-150 km) is stable
    double c_stable = grp->cohesion;
    update_cohesion_tick(cfg, *grp, 100.0, 1.0, true);
    assert(std::abs(grp->cohesion - c_stable) < 1e-5);

    // 3. Far distance (> 150 km) respects 3-day grace period, then decays
    grp->cohesion = 90.0;
    grp->away_hours = 0.0;
    // Day 1 (24h) -> in grace
    CohesionTickResult r_grace = update_cohesion_tick(cfg, *grp, 200.0, 1.0, true);
    assert(r_grace.in_grace_period);
    assert(std::abs(grp->cohesion - 90.0) < 1e-5);

    // Advance away_hours past 72h (3 days)
    grp->away_hours = 80.0;
    CohesionTickResult r_decay = update_cohesion_tick(cfg, *grp, 200.0, 1.0, true);
    assert(!r_decay.in_grace_period);
    assert(grp->cohesion < 90.0);

    // 4. Joint-MEU synergy bonuses
    SynergyBonus syn = compute_joint_meu_synergy(cfg, *grp);
    assert(syn.attack_factor > 1.0);
    assert(syn.defense_factor > 1.0);
    assert(syn.speed_factor > 1.0);

    // 5. Zeroed shell loss shock and reinforcement recovery
    GroupMember test_m{0x301, 1, "Loss Unit", Role::INFANTRY, Role::NONE, Role::INFANTRY, 10.0, 2.0, true, true, false, 1562};
    LossShockResult l1 = process_division_loss_state(cfg, test_m, 0.0);
    assert(l1.converted_to_shell);
    assert(test_m.is_zeroed_shell);

    // While zeroed shell, reinforcements below 50% keep it in shell state
    LossShockResult l2 = process_division_loss_state(cfg, test_m, 0.30);
    assert(!l2.ready_to_reembark);
    assert(test_m.is_zeroed_shell);

    // When reinforced >= 50%, ready to re-embark
    LossShockResult l3 = process_division_loss_state(cfg, test_m, 0.55);
    assert(l3.ready_to_reembark);
    assert(!test_m.is_zeroed_shell);

    // multipliers (cohesion_gain / cohesion_decay effects)
    {
        grp->cohesion = 50.0; grp->away_hours = 0.0;
        update_cohesion_tick(cfg, *grp, 10.0, 1.0, true, 1.5, 1.0);
        assert(std::abs(grp->cohesion - (50.0 + cfg.gain_per_day * 1.5)) < 1e-6);
        grp->cohesion = 50.0; grp->away_hours = 0.0;
        update_cohesion_tick(cfg, *grp, 10.0, 1.0, false, 1.0, 1.5);   // no anchor: full decay, scaled
        assert(std::abs(grp->cohesion - (50.0 - cfg.decay_per_day * 1.5)) < 1e-6);
    }
    puts("meu_cohesion tests: ok");
    return 0;
}
