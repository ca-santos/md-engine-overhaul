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
#include <unordered_set>
#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>
#include <chrono>
#include <mach/mach.h>
#include <mach/mach_vm.h>

#include "mk_sdk.h"

namespace amph {

// ---- Engine VTable Constants ------------------------------------------------
static const uint64_t VT_FLEET = 0x1034fc698ULL; // CFleet vtable #0 (16 slots)
static const uint64_t VT_SHIP  = 0x10351a380ULL; // CShip vtable #0

// ---- Safe Memory Utilities --------------------------------------------------
inline bool rd(uintptr_t addr, void *buf, size_t size) {
    mach_vm_size_t read_bytes = 0;
    return mach_vm_read_overwrite(mach_task_self(), addr, size, (mach_vm_address_t)buf, &read_bytes) == KERN_SUCCESS && read_bytes == size;
}

inline bool ptr_like(uintptr_t p) {
    return p >= 0x100000000ULL && p < 0x7fffffffffffULL && (p & 7) == 0;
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

static bool str_contains_icase(const std::string &haystack, const std::string &needle) {
    if (needle.empty() || haystack.empty()) return false;
    auto it = std::search(
        haystack.begin(), haystack.end(),
        needle.begin(), needle.end(),
        [](char a, char b) { return std::tolower((unsigned char)a) == std::tolower((unsigned char)b); }
    );
    return it != haystack.end();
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
    std::string fleet_name;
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

// ---- Memory Scanner for VTables ---------------------------------------------
static void scan_vtables(uint64_t t1, uint64_t t2, std::vector<uint64_t> &a, std::vector<uint64_t> &b, size_t cap) {
    const size_t CH = 4u << 20; // 4MB chunks
    uint8_t *buf = (uint8_t *)malloc(CH + 16);
    if (!buf) return;

    mach_vm_address_t addr = 0;
    natural_t depth = 0;
    for (;;) {
        mach_vm_size_t size = 0;
        vm_region_submap_info_data_64_t info;
        mach_msg_type_number_t cnt = VM_REGION_SUBMAP_INFO_COUNT_64;
        if (mach_vm_region_recurse(mach_task_self(), &addr, &size, &depth, (vm_region_recurse_info_t)&info, &cnt) != KERN_SUCCESS) break;
        if (info.is_submap) { depth++; continue; }

        bool ok = (info.protection & VM_PROT_READ) && (info.protection & VM_PROT_WRITE) &&
                  (info.share_mode == SM_PRIVATE || info.share_mode == SM_COW || info.share_mode == SM_PRIVATE_ALIASED);
        if (ok) {
            for (mach_vm_address_t p = addr; p < addr + size; p += CH) {
                mach_vm_size_t want = addr + size - p < CH ? addr + size - p : CH, got = 0;
                if (mach_vm_read_overwrite(mach_task_self(), p, want, (mach_vm_address_t)buf, &got) != KERN_SUCCESS || got != want) continue;
                for (size_t o = 0; o + 8 <= want; o += 8) {
                    uint64_t v;
                    memcpy(&v, buf + o, 8);
                    if (v == t1) {
                        if (a.size() < cap) a.push_back(p + o);
                    } else if (t2 && v == t2) {
                        if (b.size() < cap) b.push_back(p + o);
                    }
                }
            }
        }
        addr += size;
    }
    free(buf);
}

// ---- Fleet Name Resolution --------------------------------------------------
static std::string resolve_fleet_name(uintptr_t fleet) {
    if (!ptr_like(fleet)) return "";
    uintptr_t offsets[] = {0x28, 0x58, 0x60, 0x68, 0x78, 0x248, 0x250};
    for (uintptr_t off : offsets) {
        std::string s = read_std_string(fleet + off);
        if (!s.empty() && s.length() >= 3 && s.length() <= 64) {
            bool printable = true;
            int alpha_count = 0;
            for (char c : s) {
                if ((unsigned char)c < 32 || (unsigned char)c > 126) { printable = false; break; }
                if (std::isalpha((unsigned char)c)) alpha_count++;
            }
            if (printable && alpha_count >= 3) return s;
        }
    }
    return "";
}

// ---- Fleet Ownership Check --------------------------------------------------
static bool is_player_fleet(uintptr_t fleet) {
    int player_id = mk::player_country();
    if (player_id <= 0 || !ptr_like(fleet)) return false;

    // Check 1: Primary engine fleet owner country tag (+0x1dc if > 0, else +0x1d8)
    int c_dc = 0, c_d8 = 0;
    rd(fleet + 0x1dc, &c_dc, 4);
    rd(fleet + 0x1d8, &c_d8, 4);
    int owner = (c_dc > 0) ? c_dc : c_d8;
    if (owner == player_id) return true;

    // Check 2: Inspect ships in the fleet for airbase containers or nation naming prefixes
    int ship_count = 0;
    uintptr_t ship_arr = 0;
    if (rd(fleet + 0x34c, &ship_count, 4) && rd(fleet + 0x340, &ship_arr, 8) &&
        ship_count > 0 && ship_count <= 512 && ptr_like(ship_arr)) {
        for (int i = 0; i < std::min(ship_count, 4); i++) {
            uintptr_t ship = 0;
            if (!rd(ship_arr + 8 * i, &ship, 8) || !ptr_like(ship)) continue;

            // Airbase ownership slot check
            uintptr_t air_base = 0;
            if (rd(ship + 0x6f8, &air_base, 8) && ptr_like(air_base)) {
                uintptr_t slots_arr = 0;
                int slots_count = 0;
                if (rd(air_base + 0x30, &slots_arr, 8) && rd(air_base + 0x3c, &slots_count, 4) &&
                    ptr_like(slots_arr) && player_id < slots_count) {
                    uintptr_t country_container = 0;
                    if (rd(slots_arr + 8 * (uintptr_t)player_id, &country_container, 8) && ptr_like(country_container)) {
                        return true;
                    }
                }
            }

            // Ship name prefix match for USA (Tag 133)
            if (player_id == 133) {
                uintptr_t name_obj = 0;
                if (rd(ship + 0x7c8, &name_obj, 8) && ptr_like(name_obj)) {
                    std::string sname = read_std_string(name_obj + 0x58);
                    if (sname.rfind("USS ", 0) == 0) return true;
                }
            }
        }
    }

    return false;
}

// ---- Ship Analysis ----------------------------------------------------------
static ShipLiftData analyze_ship(uintptr_t ship) {
    ShipLiftData data;
    if (!ptr_like(ship)) return data;

    // 1. Must not be a submarine (ship + 0x5f0 & 0x80)
    uint8_t f5f0 = 0;
    if (rd(ship + 0x5f0, &f5f0, 1) && (f5f0 & 0x80)) return data;

    // 2. Read carrier_size stat at ship + 0x348
    int carrier_size = 0;
    rd(ship + 0x348, &carrier_size, 4);

    // 3. Read variant definition at ship + 0x88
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

    // 4. Read ship name at ship + 0x7c8 -> +0x58
    uintptr_t name_obj = 0;
    if (rd(ship + 0x7c8, &name_obj, 8) && ptr_like(name_obj)) {
        data.name = read_std_string(name_obj + 0x58);
    }

    // 5. Read variant class name at variant + 0x28
    std::string variant_name;
    if (ptr_like(variant)) {
        variant_name = read_std_string(variant + 0x28);
    }

    if (data.name.empty()) {
        data.name = !variant_name.empty() ? variant_name : "Amphibious Ship";
    }

    // Warship exclusion: destroyers, cruisers, frigates, corvettes, full carriers, submarines
    bool is_combatant = str_contains_icase(variant_name, "Destroyer") || str_contains_icase(data.name, "DDG") ||
                        str_contains_icase(variant_name, "Cruiser") || str_contains_icase(data.name, "CG-") ||
                        str_contains_icase(variant_name, "Frigate") || str_contains_icase(data.name, "FFG") ||
                        str_contains_icase(variant_name, "Corvette") || str_contains_icase(data.name, "FS-") ||
                        str_contains_icase(variant_name, "Supercarrier") || str_contains_icase(variant_name, "Aircraft Carrier") ||
                        str_contains_icase(data.name, "CVN");
    if (is_combatant) return data;

    // Keyword detection
    bool kw_lpd = str_contains_icase(variant_name, "San Antonio") || str_contains_icase(data.name, "San Antonio") ||
                  str_contains_icase(variant_name, "Austin Class") || (str_contains_icase(data.name, "Austin") && str_contains_icase(data.name, "LPD")) ||
                  str_contains_icase(variant_name, "Whidbey") || str_contains_icase(data.name, "Whidbey") ||
                  str_contains_icase(variant_name, "Harpers Ferry") || str_contains_icase(data.name, "Harpers Ferry") ||
                  str_contains_icase(variant_name, "LPD") || str_contains_icase(data.name, "LPD") ||
                  str_contains_icase(variant_name, "LSD") || str_contains_icase(data.name, "LSD") ||
                  str_contains_icase(variant_name, "Transport Dock");

    bool kw_lph = str_contains_icase(variant_name, "LPH") || str_contains_icase(data.name, "LPH") ||
                  str_contains_icase(variant_name, "Iwo Jima") || str_contains_icase(data.name, "Iwo Jima") ||
                  str_contains_icase(variant_name, "Helicopter Assault");

    bool kw_lha = str_contains_icase(variant_name, "Wasp") || str_contains_icase(data.name, "Wasp") ||
                  str_contains_icase(variant_name, "America") || str_contains_icase(data.name, "America") ||
                  str_contains_icase(variant_name, "Tarawa") || str_contains_icase(data.name, "Tarawa") ||
                  str_contains_icase(variant_name, "LHA") || str_contains_icase(data.name, "LHA") ||
                  str_contains_icase(variant_name, "LHD") || str_contains_icase(data.name, "LHD") ||
                  str_contains_icase(variant_name, "Dokdo") || str_contains_icase(variant_name, "Mistral") ||
                  str_contains_icase(data.name, "Dokdo") || str_contains_icase(data.name, "Mistral");

    // 6. Map to Amphibious Role and Lift Points
    // Tier 1: Amphibious Transport Dock (LPD/LSD) - 320.0 cannon attack in MD
    if ((lg_attack >= 280.0 && lg_attack <= 360.0) || kw_lpd) {
        data.is_amphibious = true;
        data.role = "LPD / LSD (Amphibious Transport Dock)";
        data.lift_points = 12;
    }
    // Tier 2: Advanced LPD - 460.0 cannon attack in MD
    else if (lg_attack >= 420.0 && lg_attack <= 500.0) {
        data.is_amphibious = true;
        data.role = "Advanced LPD";
        data.lift_points = 28;
    }
    // Tier 3: Multipurpose Helicopter Assault (LPH) - 180.0 cannon attack, carrier_size 1 in MD
    else if (kw_lph || (carrier_size == 1 && lg_attack >= 140.0 && lg_attack <= 220.0)) {
        data.is_amphibious = true;
        data.role = "LPH (Multipurpose Helicopter Assault)";
        data.lift_points = 16;
    }
    // Tier 5: Hyper Advanced LHA - 240.0 cannon attack, carrier_size 2 in MD
    else if (carrier_size >= 2 && lg_attack >= 210.0 && lg_attack <= 270.0) {
        data.is_amphibious = true;
        data.role = "Hyper Advanced LHA";
        data.lift_points = 32;
    }
    // Tier 4: Landing Helicopter Assault (LHA/LHD) - 40.0 cannon attack, carrier_size 2 in MD
    else if (kw_lha || (carrier_size >= 2 && lg_attack >= 20.0 && lg_attack <= 80.0)) {
        data.is_amphibious = true;
        data.role = "LHA / LHD (Landing Helicopter Assault)";
        data.lift_points = 24;
    }

    return data;
}

// ---- Fleet Analysis ---------------------------------------------------------
static FleetLiftData analyze_fleet(uintptr_t fleet) {
    FleetLiftData data;
    data.fleet_ptr = fleet;
    if (!ptr_like(fleet)) return data;

    data.fleet_name = resolve_fleet_name(fleet);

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

// Global scan across all live fleets in memory (with caching)
static int g_cached_total_lift = 0;
static std::vector<FleetLiftData> g_cached_fleets;
static std::chrono::steady_clock::time_point g_last_scan_time;
static std::unordered_set<uintptr_t> g_ui_observed_fleets;

static int get_player_national_lift(std::vector<FleetLiftData> *out_fleets = nullptr) {
    load_config();

    auto now = std::chrono::steady_clock::now();
    auto elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(now - g_last_scan_time).count();

    // Use cached data for fast hook execution (TTL = 2500ms) unless a full report is requested
    if (out_fleets == nullptr && elapsed_ms < 2500 && g_last_scan_time.time_since_epoch().count() > 0) {
        return g_cached_total_lift;
    }

    uintptr_t slide = mk_slide();
    std::vector<uint64_t> fleets_found, ships_found;
    scan_vtables(VT_FLEET + slide, VT_SHIP + slide, fleets_found, ships_found, 10000);

    int player_id = mk::player_country();
    std::unordered_map<uintptr_t, std::vector<ShipLiftData>> fleet_groups;
    std::unordered_set<uintptr_t> processed_ships;
    size_t amph_count = 0;

    // Primary Discovery: Iterate over all live ships directly from memory
    for (uint64_t s_addr : ships_found) {
        uintptr_t ship = (uintptr_t)s_addr;
        ShipLiftData s_data = analyze_ship(ship);
        if (!s_data.is_amphibious) continue;

        uintptr_t fleet = 0;
        rd(ship + 0x6f0, &fleet, 8);

        bool is_player = false;
        if (fleet && is_player_fleet(fleet)) {
            is_player = true;
        } else if (player_id == 133 && s_data.name.rfind("USS ", 0) == 0) {
            is_player = true;
        } else if (!fleet) {
            is_player = true; // In reserve/port
        }

        if (is_player) {
            fleet_groups[fleet].push_back(s_data);
            processed_ships.insert(ship);
            amph_count++;
        }
    }

    // Secondary Discovery: Also check any fleets found via VT_FLEET or UI hooks
    std::vector<uintptr_t> all_candidate_fleets;
    for (uint64_t fa : fleets_found) all_candidate_fleets.push_back((uintptr_t)fa);
    for (uintptr_t uf : g_ui_observed_fleets) {
        if (std::find(all_candidate_fleets.begin(), all_candidate_fleets.end(), uf) == all_candidate_fleets.end()) {
            all_candidate_fleets.push_back(uf);
        }
    }

    for (uintptr_t fleet : all_candidate_fleets) {
        if (!is_player_fleet(fleet)) continue;
        int ship_count = 0;
        uintptr_t ship_arr = 0;
        if (!rd(fleet + 0x34c, &ship_count, 4) || !rd(fleet + 0x340, &ship_arr, 8)) continue;
        if (ship_count <= 0 || ship_count > 512 || !ptr_like(ship_arr)) continue;

        for (int i = 0; i < ship_count; i++) {
            uintptr_t ship = 0;
            if (!rd(ship_arr + 8 * i, &ship, 8) || !ptr_like(ship)) continue;
            if (processed_ships.count(ship)) continue; // already processed

            ShipLiftData s_data = analyze_ship(ship);
            if (s_data.is_amphibious) {
                fleet_groups[fleet].push_back(s_data);
                processed_ships.insert(ship);
                amph_count++;
            }
        }
    }

    int total_lift = 0;
    std::vector<FleetLiftData> active_amph_fleets;

    for (auto &pair : fleet_groups) {
        uintptr_t fleet = pair.first;
        auto &ships = pair.second;
        if (ships.empty()) continue;

        FleetLiftData f_data;
        f_data.fleet_ptr = fleet;
        f_data.ships = ships;
        f_data.ship_count = (int)ships.size();
        for (const auto &s : ships) {
            f_data.total_lift += s.lift_points;
        }

        if (fleet) {
            f_data.fleet_name = resolve_fleet_name(fleet);
            if (f_data.fleet_name.empty()) {
                f_data.fleet_name = "Task Force (" + std::to_string(f_data.ship_count) + " assault vessels)";
            }
        } else {
            f_data.fleet_name = "Naval Reserve / Docked in Port";
        }

        total_lift += f_data.total_lift;
        active_amph_fleets.push_back(f_data);
    }

    mk_log("[amph] Memory scan: %zu ships scanned -> %zu amph ships across %zu task forces (National Lift: %d pts)",
           ships_found.size(), amph_count, active_amph_fleets.size(), total_lift);

    // Update cache
    g_cached_total_lift = total_lift;
    g_cached_fleets = active_amph_fleets;
    g_last_scan_time = now;

    if (out_fleets) {
        *out_fleets = active_amph_fleets;
    }

    return total_lift;
}

} // namespace amph

// =============================================================================
// Hooks Implementation
// =============================================================================
extern "C" {

// ---- Hook 1: CCountry::GetNavalInvasionDivisionCap (0x101236bc0) --------------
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
        return engine_cap;
    }

    int lift = amph::get_player_national_lift();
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
MK_ORIG(order_invasion_ready, char, (uintptr_t order, uintptr_t tooltip_str));
MK_HOOK(order_invasion_ready, char, (uintptr_t order, uintptr_t tooltip_str)) {
    char ready = mkhook_orig_order_invasion_ready(order, tooltip_str);

    const char *env_off = getenv("MK_AMPH");
    if (env_off && !strcmp(env_off, "off")) return ready;

    if (!amph::ptr_like(order)) return ready;

    int order_type = 0;
    if (!amph::rd(order + 0x30, &order_type, 4) || order_type != 3) return ready;

    int div_count = 0;
    if (!amph::rd(order + 0x1ec, &div_count, 4) || div_count <= 0) return ready;

    int required_lift = div_count * 12; // 12 pts per division
    int national_lift = amph::get_player_national_lift();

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

        ((std::string *)tooltip_str)->append(msg);
    }

    const char *strict_env = getenv("MK_AMPH_STRICT");
    if (strict_env && !strcmp(strict_env, "1") && national_lift < required_lift) {
        return 0; // Not ready
    }

    return ready;
}

// ---- Hook 3: CTaskForceViewEntry::TooltipHandler (0x101e15430) ---------------
MK_ORIG(ui_tf_tooltip, uintptr_t, (uintptr_t entry, uintptr_t hovered, uintptr_t tooltip_obj));
MK_HOOK(ui_tf_tooltip, uintptr_t, (uintptr_t entry, uintptr_t hovered, uintptr_t tooltip_obj)) {
    uintptr_t res = mkhook_orig_ui_tf_tooltip(entry, hovered, tooltip_obj);

    const char *env_off = getenv("MK_AMPH");
    if (env_off && !strcmp(env_off, "off")) return res;

    if (!amph::ptr_like(entry) || !amph::ptr_like(tooltip_obj)) return res;

    typedef void *(*lookup_fn)(const void *key);
    uint32_t fleet_key[2] = {0, 0};
    if (!amph::rd(entry + 0x18, fleet_key, 8) || (!fleet_key[0] && !fleet_key[1])) return res;

    void *raw_fleet = ((lookup_fn)(0x10280ef30 + mk_slide()))(fleet_key);
    if (!raw_fleet) return res;

    uintptr_t fleet = (uintptr_t)raw_fleet - 0x10;
    if (amph::ptr_like(fleet)) {
        amph::g_ui_observed_fleets.insert(fleet);
    }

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

        std::string *s = (std::string *)tooltip_obj;
        if (s) {
            if (s->empty()) {
                *s = extra;
            } else {
                s->append(extra);
            }
            mk_log("[amph] Displayed Task Force tooltip for '%s': Lift %d pts (%d ships)",
                   f_data.fleet_name.c_str(), f_data.total_lift, f_data.ship_count);
            return 1;
        }
    }

    return res;
}

// ---- Exported Hook Helper: Ship Row Amphibious Telemetry ---------------------
void mk_amph_append_ship_tooltip(uintptr_t ship, void *tooltip_str) {
    if (!amph::ptr_like(ship) || !tooltip_str) return;
    amph::ShipLiftData s_data = amph::analyze_ship(ship);
    if (!s_data.is_amphibious || s_data.lift_points <= 0) return;

    char badge[256];
    int battalions = s_data.lift_points / 4;
    snprintf(badge, sizeof(badge),
             "\n--------------------\n"
             "§YAmphibious Assault Vessel§!\n"
             "  Role: §W%s§!\n"
             "  Amphibious Lift: §G+%d pts§! (~%d Marine Battalions)",
             s_data.role.c_str(), s_data.lift_points, battalions);

    std::string *s = (std::string *)tooltip_str;
    s->append(badge);
    mk_log("[amph] Appended ship tooltip for '%s': +%d pts", s_data.name.c_str(), s_data.lift_points);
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
        std::string fname = !f.fleet_name.empty() ? f.fleet_name : ("Task Force #" + std::to_string(idx));
        snprintf(f_buf, sizeof(f_buf), "\n[%s] Lift: %d pts (%d ship%s)\n",
                 fname.c_str(), f.total_lift, f.ship_count, f.ship_count > 1 ? "s" : "");
        out.append(f_buf);
        idx++;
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
