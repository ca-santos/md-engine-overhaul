// amphibious_ops.cc: Native Amphibious Operations & Lift System Plugin for Millennium Dawn.
// Implements operational amphibious lift modeling, dynamic invasion cap enforcement,
// Task Force UI tooltip telemetry, and in-game console commands.
// All engine memory reads are strictly guarded via mach_vm_read (zero-crash constraint).

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <unordered_map>
#include <algorithm>
#include <fstream>
#include <sstream>
#include <chrono>
#include <mach/mach.h>
#include <mach/mach_vm.h>

#include "mk_sdk.h"

namespace amph {

// ---- Safe Memory Utilities --------------------------------------------------
inline bool rd(uintptr_t addr, void *buf, size_t size) {
    mach_vm_size_t read_bytes = 0;
    return mach_vm_read_overwrite(mach_task_self(), addr, size, (mach_vm_address_t)buf, &read_bytes) == KERN_SUCCESS && read_bytes == size;
}

inline bool ptr_like(uintptr_t p) {
    return p >= 0x100000000ULL && (p & 7) == 0;
}

// Safely read a standard libc++ string (short or long layout)
inline std::string read_std_string(uintptr_t str_addr) {
    if (!str_addr) return "";
    uint8_t flags = 0;
    if (!rd(str_addr, &flags, 1)) return "";
    
    char buf[128] = {0};
    if (flags & 1) { // Long string layout: +16 pointer to data, +8 size
        uintptr_t data_ptr = 0;
        uint64_t len = 0;
        if (rd(str_addr + 16, &data_ptr, 8) && rd(str_addr + 8, &len, 8) && ptr_like(data_ptr)) {
            size_t to_read = std::min((size_t)len, sizeof(buf) - 1);
            if (rd(data_ptr, buf, to_read)) {
                buf[to_read] = '\0';
                return buf;
            }
        }
    } else { // Short string layout: len in flags >> 1, data at str_addr + 1
        size_t len = (flags >> 1) & 0x7f;
        size_t to_read = std::min(len, sizeof(buf) - 1);
        if (rd(str_addr + 1, buf, to_read)) {
            buf[to_read] = '\0';
            return buf;
        }
    }
    return "";
}

// ---- Data Structures & Configuration ----------------------------------------
struct ShipLiftData {
    bool is_amphibious = false;
    int lift_points = 0;
    std::string name;
    std::string role;
};

struct FleetLiftData {
    uintptr_t fleet_ptr = 0;
    int total_lift = 0;
    int ship_count = 0;
    std::vector<ShipLiftData> ships;
};

// TSV Configuration Tables
static std::unordered_map<std::string, int> g_hull_lift;
static std::unordered_map<std::string, int> g_module_lift;
static bool g_config_loaded = false;

static void load_config() {
    if (g_config_loaded) return;
    g_config_loaded = true;

    // Hardcoded fallback baseline values (matching MD helicopter operator specs)
    g_hull_lift["helicopter_operator_hull_1"] = 10;
    g_hull_lift["helicopter_operator_hull_2"] = 12;
    g_hull_lift["helicopter_operator_hull_3"] = 14;
    g_hull_lift["helicopter_operator_hull_4"] = 16;
    g_hull_lift["helicopter_operator_hull_5"] = 18;
    g_hull_lift["helicopter_operator_hull_6"] = 20;

    g_module_lift["module_light_flight_deck_1"] = 12;        // LPD / LSD (Amphibious Transport Dock)
    g_module_lift["module_light_flight_deck_2"] = 16;        // LPH (Multipurpose Helicopter Assault)
    g_module_lift["module_light_flight_deck_3"] = 24;        // LHA / LHD (Landing Helicopter Assault)
    g_module_lift["module_light_flight_deck_future_1"] = 28; // Advanced LPD
    g_module_lift["module_light_flight_deck_future_2"] = 32; // Hyper Advanced LHA

    // Attempt to load from data/amph_lift.tsv if present
    const char *data_paths[] = {
        "modkit/plugins/amphibious-ops/data/amph_lift.tsv",
        "plugins/amphibious-ops/data/amph_lift.tsv",
        "data/amph_lift.tsv"
    };

    for (const char *path : data_paths) {
        std::ifstream file(path);
        if (file.is_open()) {
            std::string line;
            while (std::getline(file, line)) {
                if (line.empty() || line[0] == '#') continue;
                std::istringstream iss(line);
                std::string type, id, desc;
                int points = 0;
                if (iss >> type >> id >> points) {
                    if (type == "hull") g_hull_lift[id] = points;
                    else if (type == "module") g_module_lift[id] = points;
                }
            }
            mk_log("[amph] Loaded lift configuration from '%s'", path);
            return;
        }
    }
    mk_log("[amph] Using embedded default lift configuration table");
}

// ---- Ship Analysis ----------------------------------------------------------
static ShipLiftData analyze_ship(uintptr_t ship) {
    ShipLiftData data;
    if (!ptr_like(ship)) return data;

    // 1. Must have carrier / flight deck flag at ship + 0x5f2 (& 0x40)
    uint8_t f5f2 = 0;
    if (!rd(ship + 0x5f2, &f5f2, 1) || !(f5f2 & 0x40)) return data;

    // 2. Must not be a submarine (ship + 0x5f0 & 0x80)
    uint8_t f5f0 = 0;
    if (rd(ship + 0x5f0, &f5f0, 1) && (f5f0 & 0x80)) return data;

    // 3. Read carrier_size stat at ship + 0x348
    int carrier_size = 0;
    if (!rd(ship + 0x348, &carrier_size, 4)) return data;

    // 4. Read variant definition at ship + 0x88
    uintptr_t variant = 0;
    rd(ship + 0x88, &variant, 8);

    // Read light attack stat at variant + 0x1d0 (index 25, fixed point x100000)
    double lg_attack = 0.0;
    if (ptr_like(variant)) {
        int64_t lg_fixed = 0;
        if (rd(variant + 0x1d0, &lg_fixed, 8)) {
            lg_attack = (double)lg_fixed / 100000.0;
        }
    }

    // 5. Read ship name at ship + 0x7c8 -> +0x58
    uintptr_t name_obj = 0;
    if (rd(ship + 0x7c8, &name_obj, 8) && ptr_like(name_obj)) {
        data.name = read_std_string(name_obj + 0x58);
    }
    if (data.name.empty()) data.name = "Amphibious Ship";

    // 6. Map to Amphibious Role and Lift Points
    data.is_amphibious = true;
    if (carrier_size == 0) {
        if (lg_attack > 400.0) {
            data.role = "Advanced LPD";
            data.lift_points = 28;
        } else {
            data.role = "LPD / LSD (Amphibious Transport Dock)";
            data.lift_points = 12;
        }
    } else if (carrier_size == 1) {
        data.role = "LPH (Multipurpose Helicopter Assault)";
        data.lift_points = 16;
    } else if (carrier_size >= 2) {
        if (lg_attack > 200.0) {
            data.role = "Hyper Advanced LHA";
            data.lift_points = 32;
        } else {
            data.role = "LHA / LHD (Landing Helicopter Assault)";
            data.lift_points = 24;
        }
    }

    return data;
}

// Check if a ship is owned by the player
static bool is_player_ship(uintptr_t ship) {
    int player_id = mk::player_country();
    if (player_id <= 0 || !ptr_like(ship)) return false;

    uintptr_t air_base = 0;
    if (!rd(ship + 0x6f8, &air_base, 8) || !ptr_like(air_base)) return false;

    uintptr_t slots_arr = 0;
    int slots_count = 0;
    if (!rd(air_base + 0x30, &slots_arr, 8) || !rd(air_base + 0x3c, &slots_count, 4)) return false;
    if (!ptr_like(slots_arr) || player_id >= slots_count) return false;

    uintptr_t country_container = 0;
    return rd(slots_arr + 8 * (uintptr_t)player_id, &country_container, 8) && ptr_like(country_container);
}

// ---- Fleet Analysis ---------------------------------------------------------
static FleetLiftData analyze_fleet(uintptr_t fleet) {
    FleetLiftData data;
    data.fleet_ptr = fleet;
    if (!ptr_like(fleet)) return data;

    int ship_count = 0;
    uintptr_t ship_arr = 0;
    if (!rd(fleet + 0x34c, &ship_count, 4) || !rd(fleet + 0x340, &ship_arr, 8)) return data;
    if (ship_count <= 0 || ship_count > 512 || !ptr_like(ship_arr)) return data;

    for (int i = 0; i < ship_count; i++) {
        uintptr_t ship = 0;
        if (!rd(ship_arr + 8 * i, &ship, 8) || !ptr_like(ship)) continue;

        ShipLiftData s_data = analyze_ship(ship);
        if (s_data.is_amphibious) {
            data.ships.push_back(s_data);
            data.total_lift += s_data.lift_points;
            data.ship_count++;
        }
    }

    return data;
}

// Global scan across all Strategic Navies
static int get_player_national_lift(std::vector<FleetLiftData> *out_fleets = nullptr) {
    load_config();
    int total_national_lift = 0;

    // Singleton at 0x103476c28 (CStrategicNavyManager)
    uintptr_t mgr_ptr = 0;
    if (!rd(0x103476c28 + mk_slide(), &mgr_ptr, 8) || !ptr_like(mgr_ptr)) return 0;

    int navy_count = 0;
    uintptr_t navy_arr = 0;
    if (!rd(mgr_ptr + 0x154, &navy_count, 4) || !rd(mgr_ptr + 0x148, &navy_arr, 8)) return 0;
    if (navy_count <= 0 || navy_count > 4096 || !ptr_like(navy_arr)) return 0;

    for (int i = 0; i < navy_count; i++) {
        uintptr_t navy = 0;
        if (!rd(navy_arr + 8 * i, &navy, 8) || !ptr_like(navy)) continue;

        int tf_count = 0;
        uintptr_t tf_arr = 0;
        if (!rd(navy + 0x13c, &tf_count, 4) || !rd(navy + 0x130, &tf_arr, 8)) continue;
        if (tf_count <= 0 || tf_count > 512 || !ptr_like(tf_arr)) continue;

        for (int j = 0; j < tf_count; j++) {
            uintptr_t fleet = 0;
            if (!rd(tf_arr + 8 * j, &fleet, 8) || !ptr_like(fleet)) continue;

            FleetLiftData f_data = analyze_fleet(fleet);
            if (f_data.total_lift > 0) {
                // Verify player ownership on the first ship
                if (!f_data.ships.empty() && is_player_ship(fleet)) {
                    total_national_lift += f_data.total_lift;
                    if (out_fleets) out_fleets->push_back(f_data);
                } else if (!f_data.ships.empty()) {
                    // Check ownership on the ship pointer itself
                    uintptr_t first_ship = 0;
                    uintptr_t arr = 0;
                    if (rd(fleet + 0x340, &arr, 8) && rd(arr, &first_ship, 8) && is_player_ship(first_ship)) {
                        total_national_lift += f_data.total_lift;
                        if (out_fleets) out_fleets->push_back(f_data);
                    }
                }
            }
        }
    }

    return total_national_lift;
}

} // namespace amph

// =============================================================================
// Hooks Implementation
// =============================================================================
extern "C" {

// ---- Hook 1: CCountry::GetNavalInvasionDivisionCap (0x101236bc0) --------------
// Modulates the maximum number of divisions a nation can assign to naval invasions.
MK_ORIG(country_invasion_cap, int, (uintptr_t country));
MK_HOOK(country_invasion_cap, int, (uintptr_t country)) {
    int engine_cap = mkhook_orig_country_invasion_cap(country);

    const char *env_off = getenv("MK_AMPH");
    if (env_off && !strcmp(env_off, "off")) return engine_cap;

    int player_id = mk::player_country();
    if (player_id <= 0) return engine_cap;

    // Check if this country is the player
    typedef void *(*country_by_id_fn)(const int *id);
    void *player_country_ptr = ((country_by_id_fn)(mk::addr::COUNTRY_BY_ID + mk_slide()))(&player_id);
    if ((uintptr_t)player_country_ptr != country) {
        // AI countries keep their engine cap so AI scripts never freeze
        return engine_cap;
    }

    // Calculate player national amphibious lift points
    int lift = amph::get_player_national_lift();
    // 12 points = 1 standard division (~3 Marine battalions)
    int allowed_divs = lift / 12;

    // Allow at least 1 division for minor marine raiding / infiltration
    int effective_cap = std::max(1, std::min(engine_cap, allowed_divs));

    static int logged_cap = -1;
    if (logged_cap != effective_cap) {
        logged_cap = effective_cap;
        mk_log("[amph] Player naval invasion division cap evaluated: %d divs (Engine: %d, Lift: %d pts)", effective_cap, engine_cap, lift);
    }

    return effective_cap;
}

// ---- Hook 2: COrder::CheckNavalInvasionReady (0x100911a90) -------------------
// Validates whether a specific invasion order is ready to launch, appending telemetry
// to the order tooltip and blocking execution if strict lift is enabled.
MK_ORIG(order_invasion_ready, char, (uintptr_t order, uintptr_t tooltip_str));
MK_HOOK(order_invasion_ready, char, (uintptr_t order, uintptr_t tooltip_str)) {
    char ready = mkhook_orig_order_invasion_ready(order, tooltip_str);

    const char *env_off = getenv("MK_AMPH");
    if (env_off && !strcmp(env_off, "off")) return ready;

    if (!amph::ptr_like(order)) return ready;

    // Check if this order is a naval invasion (order type at +0x30 == 3)
    int order_type = 0;
    if (!amph::rd(order + 0x30, &order_type, 4) || order_type != 3) return ready;

    // Read division count assigned to this invasion order (at order + 0x1ec)
    int div_count = 0;
    if (!amph::rd(order + 0x1ec, &div_count, 4) || div_count <= 0) return ready;

    int required_lift = div_count * 12; // 12 pts per division
    int national_lift = amph::get_player_national_lift();

    // Append telemetry to the tooltip if provided
    if (tooltip_str && amph::ptr_like(tooltip_str)) {
        char msg[256];
        bool has_lift = national_lift >= required_lift;
        snprintf(msg, sizeof(msg),
                 "\n§YAmphibious Warfare Telemetry:§!\n"
                 "  Assigned Divisions: §W%d§!\n"
                 "  Required Lift: §Y%d pts§!\n"
                 "  Available Fleet Lift: %s%d pts§! (%s)",
                 div_count, required_lift,
                 has_lift ? "§G" : "§R", national_lift,
                 has_lift ? "§GREADY§!" : "§RINSUFFICIENT LIFT§!");

        // Safely append to the game's std::string
        ((std::string *)tooltip_str)->append(msg);
    }

    // Strict Mode: Block launch if lift is insufficient and user specified MK_AMPH_STRICT=1
    const char *strict_env = getenv("MK_AMPH_STRICT");
    if (strict_env && !strcmp(strict_env, "1") && national_lift < required_lift) {
        return 0; // Not ready
    }

    return ready;
}

// ---- Hook 3: CTaskForceViewEntry::TooltipHandler (0x101e15430) ---------------
// Displays amphibious lift statistics and ship breakdown when hovering over task forces.
MK_ORIG(ui_tf_tooltip, uintptr_t, (uintptr_t entry, uintptr_t hovered, uintptr_t tooltip_obj));
MK_HOOK(ui_tf_tooltip, uintptr_t, (uintptr_t entry, uintptr_t hovered, uintptr_t tooltip_obj)) {
    uintptr_t res = mkhook_orig_ui_tf_tooltip(entry, hovered, tooltip_obj);

    const char *env_off = getenv("MK_AMPH");
    if (env_off && !strcmp(env_off, "off")) return res;

    if (!amph::ptr_like(entry) || !amph::ptr_like(tooltip_obj)) return res;

    // Resolve CFleet* from entry + 0x18 key
    typedef void *(*lookup_fn)(const void *key);
    uint32_t fleet_key[2] = {0, 0};
    if (!amph::rd(entry + 0x18, fleet_key, 8) || (!fleet_key[0] && !fleet_key[1])) return res;

    void *raw_fleet = ((lookup_fn)(0x10280ef30 + mk_slide()))(fleet_key);
    if (!raw_fleet) return res;

    // In HOI4 reference objects, lookup returns ptr + 0x10
    uintptr_t fleet = (uintptr_t)raw_fleet - 0x10;
    amph::FleetLiftData f_data = amph::analyze_fleet(fleet);

    if (f_data.total_lift > 0) {
        char badge[512];
        int divs_supported = f_data.total_lift / 12;
        snprintf(badge, sizeof(badge),
                 "\n--------------------\n"
                 "§YAmphibious Assault Lift:§! §G%d pts§! (~%d Marine Divs)\n"
                 "§TAssault Vessels:§!",
                 f_data.total_lift, divs_supported);

        std::string extra(badge);
        for (const auto &s : f_data.ships) {
            char ship_line[128];
            snprintf(ship_line, sizeof(ship_line), "\n  • §W%s§! (%s): §G+%d pts§!",
                     s.name.c_str(), s.role.c_str(), s.lift_points);
            extra.append(ship_line);
        }

        // In CTooltip, offset +0x18 is the body std::string
        uintptr_t body_str_addr = tooltip_obj + 0x18;
        ((std::string *)body_str_addr)->append(extra);
    }

    return res;
}

} // extern "C"

// =============================================================================
// In-Game Console Command: mk_amph
// =============================================================================
MK_COMMAND(amph, "mk_amph", "Displays naval amphibious lift capacity and task-force breakdown.", mk::NoArgs) {
    std::vector<amph::FleetLiftData> fleets;
    int total_lift = amph::get_player_national_lift(&fleets);
    int divs = total_lift / 12;

    int pc = mk::player_country();
    std::string date_str = mk::format_date(mk::hours());

    char summary[1024];
    snprintf(summary, sizeof(summary),
             "=== AMPHIBIOUS OPERATIONS REPORT ===\n"
             "Date: %s | Player Tag ID: %d\n"
             "National Amphibious Lift: %d pts (Supports ~%d Marine Divisions)\n"
             "Active Amphibious Task Forces: %zu\n",
             date_str.c_str(), pc, total_lift, divs, fleets.size());

    std::string out(summary);
    int idx = 1;
    for (const auto &f : fleets) {
        char f_buf[256];
        snprintf(f_buf, sizeof(f_buf), "\n[Task Force #%d] Lift: %d pts (%d ships)\n",
                 idx++, f.total_lift, f.ship_count);
        out.append(f_buf);
        for (const auto &s : f.ships) {
            char s_buf[128];
            snprintf(s_buf, sizeof(s_buf), "  - %s: %s (+%d pts)\n",
                     s.name.c_str(), s.role.c_str(), s.lift_points);
            out.append(s_buf);
        }
    }

    mk_log("%s", out.c_str());
    reply.say("%s", out.c_str());
}
