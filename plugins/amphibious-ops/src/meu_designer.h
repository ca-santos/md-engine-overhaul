// meu_designer.h: Division Designer integration (Fase 3) for amphibious-ops.
// Evaluates live templates from CDivisionDesignerView / CCountry, manages amphib_role & amphib_role_secondary
// (persisted per-campaign in sidecar), drives the Designer UI widgets, and exposes mk_meu_eval diagnostics.
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace amph {
namespace designer {

struct RolePair {
    meu::Role primary = meu::Role::NONE;
    meu::Role secondary = meu::Role::NONE;
};

// Persistent role assignments per template (keyed by template_id, with country_tag:name fallback)
static std::map<uint64_t, RolePair> g_tpl_roles_by_id;
static std::map<std::string, RolePair> g_tpl_roles_by_name;
static int g_width_delta_override = 0;
// Defined in meu_designer_ui.inc (clears per-view designer state on game load)
static void des_clear_all();
static void des_poll();   // defined in meu_designer_ui.inc (idle poll)

inline std::string tpl_name_key(int owner_tag, const std::string &name) {
    return std::to_string(owner_tag) + ":" + name;
}

// Template id = the engine handle { uint type, uint id } of the template object (the same 8 bytes the update command keeps at cmd+0x258 and that 0x10280ef30 resolves
// back to the object). It is saved in the game file, so it survives save/load, and it does not change on a rename. The field offset inside the object is not known
// from the code, so it is found once at run time: the offset whose 8 bytes resolve back to the same object. Returns 0 when it cannot be found.
inline uint64_t template_object_id(uintptr_t obj) {
    static int off = -1;
    static int tries = 0;
    if (!ptr_like(obj)) return 0;
    typedef uintptr_t (*res_t)(const void *);
    res_t resolve = (res_t)(0x10280ef30ULL + mk_slide());
    auto rdw = [&](int o) { uint64_t w = 0; rd(obj + (uintptr_t)o, &w, 8); return w; };
    if (off >= 0) {   // field known (object+0x8 in the first run): a registered template resolves back to itself; the designer's working copy has no handle (0)
        uint64_t w = rdw(off);
        return (w && resolve(&w) == obj) ? w : 0;
    }
    if (tries >= 20) return 0;
    for (int o = 0; o < 0x300; o += 4) {
        uint64_t w = rdw(o);
        if (!w) continue;
        if (resolve(&w) == obj) { if (off != o) mk_log("[amph] template id field found at object+0x%x", o); off = o; return w; }
    }
    tries++;
    return 0;
}

// A division unit keeps the handle of its template at *(unit+0x3b0)+0x8 (Confirmed 2026-11-26: all 146 player divisions of the test save resolve through it, and the independent path
// *(unit+0x338)+0x50 gives the same template for every one). Returns 0 when the unit has no valid template handle.
inline uint64_t unit_template_id(uintptr_t unit) {
    if (!ptr_like(unit)) return 0;
    uintptr_t p = 0; uint64_t w = 0;
    if (!rd(unit + 0x3b0, &p, 8) || !ptr_like(p) || !rd(p + 0x8, &w, 8) || !w) return 0;
    typedef uintptr_t (*res_t)(const void *);
    uintptr_t obj = ((res_t)(0x10280ef30ULL + mk_slide()))(&w);
    uint64_t vp = 0;
    if (!ptr_like(obj) || !rd(obj + 0x18, &vp, 8) || vp != 0x1034fb688ULL + mk_slide()) return 0;   // the object must be a division template
    return w;
}

// The tag string of a country id: FUN_101278270(&id) returns the std::string (gamestate+800 array, stride 0x18). Confirmed: 133 -> "USA", 1 -> "ALB".
inline std::string country_tag_string(int id) {
    typedef uintptr_t (*ts_t)(const int *);
    uintptr_t sp = ((ts_t)(0x101278270ULL + mk_slide()))(&id);
    return ptr_like(sp) ? read_std_string(sp) : std::string();
}

// Roles are stored by template id only (names are shared by several templates). Id 0 = no registered template (for example a new, unsaved one): no roles.
inline RolePair get_template_roles(uint64_t tpl_id, int, const std::string &) {
    if (!tpl_id) return RolePair{};
    auto it = g_tpl_roles_by_id.find(tpl_id);
    return it != g_tpl_roles_by_id.end() ? it->second : RolePair{};
}

inline void set_template_roles(uint64_t tpl_id, int, const std::string &, RolePair rp) {
    if (tpl_id) g_tpl_roles_by_id[tpl_id] = rp;
}

// Read all occupied subunits from a CDivisionTemplateData*
inline bool read_template_slots(uintptr_t tpl_data, std::vector<meu::TemplateSlot> &out, std::string &name_out, uint64_t &id_out, int &owner_out, bool &is_hq_out, double &engine_cw_out) {
    if (!ptr_like(tpl_data)) return false;
    uint8_t hq = 0;
    if (!rd(tpl_data + 0x1a4, &hq, 1)) return false;
    is_hq_out = (hq != 0);
    name_out = read_std_string(tpl_data + 0x8);
    id_out = template_object_id(tpl_data - 0x18);   // engine handle of the template (0 when the field is not found: then the owner tag + name key is used)
    owner_out = 0;
    rd(tpl_data + 0x1c4, &owner_out, 4);
    engine_cw_out = 0.0;

    struct GridDesc { uintptr_t off; bool is_line; };
    GridDesc grids[3] = {
        {0x38, true},   // regiments_grid (line battalions)
        {0x58, false},  // support_grid (divisional support)
        {0x78, false},  // regiment_support_grid (regimental support)
    };
    out.clear();
    for (const GridDesc &gd : grids) {
        uintptr_t cells = 0;
        int32_t total = 0;
        if (!rd(tpl_data + gd.off + 0x8, &cells, 8) || !rd(tpl_data + gd.off + 0x14, &total, 4)) continue;
        if (!ptr_like(cells) || total < 1 || total > 64) continue;
        for (int i = 0; i < total; i++) {
            uintptr_t def = 0;
            if (!rd(cells + 8ULL * i, &def, 8) || !ptr_like(def)) continue;
            uint8_t valid = 0;
            if (!rd(def + 0xc, &valid, 1) || !valid) continue;
            meu::TemplateSlot slot;
            slot.id = read_std_string(def + 0x10);
            if (slot.id.empty()) continue;
            slot.is_line = gd.is_line;
            int64_t cw_raw = 0;
            rd(def + 0x48, &cw_raw, 8);
            slot.combat_width = (double)cw_raw / 100000.0;
            if (slot.combat_width < 0.0) slot.combat_width = 0.0;
            uint8_t cp = 0, mar = 0;
            rd(def + 0x57d, &cp, 1);
            rd(def + 0x582, &mar, 1);
            slot.engine_parachuted = (cp != 0);
            slot.engine_marines = (mar != 0);
            slot.count = 1;
            engine_cw_out += slot.combat_width;
            out.push_back(std::move(slot));
        }
    }
    return true;
}

// Compute player country's amphibious tech level (0..5) from researched CTechStates matching cfg.tech_to_level
inline int country_amphib_tech_level(const meu::Config &cfg, uintptr_t country_obj) {
    if (!ptr_like(country_obj)) return 0;
    uintptr_t tech_mgr = ((uintptr_t (*)(uintptr_t))(0x10122f6d0ULL + mk_slide()))(country_obj);
    if (!ptr_like(tech_mgr)) return 0;
    uintptr_t arr = 0;
    int cnt = 0;
    if (!rd(tech_mgr + 0x88, &arr, 8) || !rd(tech_mgr + 0x94, &cnt, 4)) return 0;
    if (!ptr_like(arr) || cnt < 1 || cnt > 4096) return 0;
    int best = 0;
    for (int i = 0; i < cnt; i++) {
        uintptr_t st = 0;
        if (!rd(arr + 8ULL * i, &st, 8) || !ptr_like(st)) continue;
        int status = 0;
        if (!rd(st + 0x170, &status, 4) || status != 4) continue;   // 4 = researched
        uintptr_t tmpl = 0;
        if (!rd(st + 0x160, &tmpl, 8) || !ptr_like(tmpl)) continue;
        std::string tid = read_std_string(tmpl + 0x8);
        auto it = cfg.tech_to_level.find(tid);
        if (it != cfg.tech_to_level.end() && it->second > best) {
            best = it->second;
        }
    }
    return best;
}

// Evaluate all division templates owned by country_obj (for diagnostics and downstream phases)
struct TemplateSnapshot {
    uint64_t tpl_id = 0;
    int owner_tag = 0;
    std::string name;
    bool is_hq = false;
    RolePair roles;
    meu::TemplateEval eval;
};

inline void collect_country_templates(const meu::Config &cfg, uintptr_t country_obj, std::vector<TemplateSnapshot> &out) {
    out.clear();
    if (!ptr_like(country_obj)) return;
    uintptr_t arr = 0;
    int cnt = 0;
    if (!rd(country_obj + 0x180, &arr, 8) || !rd(country_obj + 0x18c, &cnt, 4)) return;
    if (!ptr_like(arr) || cnt < 1 || cnt > 512) return;
    int tech_lvl = country_amphib_tech_level(cfg, country_obj);
    for (int i = 0; i < cnt; i++) {
        uintptr_t tpl = 0;
        if (!rd(arr + 8ULL * i, &tpl, 8) || !ptr_like(tpl)) continue;
        TemplateSnapshot ts;
        std::vector<meu::TemplateSlot> slots;
        double eng_cw = 0.0;
        if (!read_template_slots(tpl + 0x18, slots, ts.name, ts.tpl_id, ts.owner_tag, ts.is_hq, eng_cw)) continue;
        if (ts.is_hq) continue;
        ts.roles = get_template_roles(ts.tpl_id, ts.owner_tag, ts.name);
        ts.eval = meu::evaluate_template(cfg, slots, tech_lvl, g_width_delta_override);
        out.push_back(std::move(ts));
    }
}

}  // namespace designer
}  // namespace amph
