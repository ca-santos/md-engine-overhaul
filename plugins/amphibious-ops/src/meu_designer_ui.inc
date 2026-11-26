// meu_designer_ui.inc: Division Designer hooks and UI controller (Fase 3), included by amphibious_ops.cc.
// Hooks: amph_des_setup (0x101cbe740), amph_des_refresh (0x101cb3cc0), amph_des_tooltip (0x101caf7d0),
//        amph_des_select (0x101cbe370).

namespace amph {
namespace designer {

__attribute__((visibility("default"))) volatile int mk_amph_designer_on = 1;
__attribute__((visibility("default"))) volatile int mk_amph_width_delta = 0;   // national modifier / lab override (adds/subtracts combat width cap)

static const meu::Role ROLE7[7] = {meu::Role::COMMAND, meu::Role::INFANTRY, meu::Role::ARMOR, meu::Role::FIRES, meu::Role::AVIATION, meu::Role::LOGISTICS, meu::Role::RAID};   // order of the sprites amph_role_000..006 and of the composition strip

static const meu::Role ROLE_DISP[7] = {meu::Role::INFANTRY, meu::Role::ARMOR, meu::Role::RAID, meu::Role::COMMAND, meu::Role::FIRES, meu::Role::AVIATION, meu::Role::LOGISTICS};   // composition strip order: share roles first, then unit-count roles

struct DesState {
    uintptr_t non_hq = 0;
    uintptr_t cap_yes = 0, cap_no = 0;          // icons meu_1 / meu_0: one of them is shown
    uintptr_t w_cw_text = 0;
    uintptr_t w_role_btn = 0, w_sec_btn = 0;
    uintptr_t pri_ico[7] = {0}, sec_ico[7] = {0};   // one icon per role stacked on each role button: the one of the current role is shown
    uintptr_t comp_ico[7] = {0}, comp_txt[7] = {0}; // composition strip: icon + value per role (ROLE7 order)
    uintptr_t pri_none = 0, sec_none = 0;       // "..." texts shown while the role is empty
    uintptr_t dd[3] = {0, 0, 0};      // the two role dropdowns (index 1 = primary, 2 = secondary): real dropDownBoxType, so the engine opens/closes them (also on a click outside)
    uintptr_t w_exp[3] = {0, 0, 0};   // their expanded windows (dd+0x948), holding the role cards
    uintptr_t w_rpick[3][8] = {{0}};      // card buttons
    uintptr_t w_rpick_t[3][8] = {{0}};    // card name
    uintptr_t w_rpick_r[3][8] = {{0}};    // card requirement line
    uintptr_t w_rpick_i[3][8] = {{0}};    // card role icon
    uintptr_t pri_prio = 0, sec_prio = 0;        // static "I" / "II" markers (tinted when the button is greyed)
    int strip_shown = -1;           // composition strip visibility last applied (-1 unknown)
    uintptr_t w_equip = 0;          // division_equipment_btn (made transparent: its picture is mk_amph_equip_icon)
    bool roles_dirty = false;       // unused since roles are saved at once again (kept so the template-save hooks stay valid)
    std::string draft_key;          // owner:name of the template shown last
    uint64_t tpl_id = 0;
    uintptr_t vt = 0;       // vtable of the view when it was bound (a freed view is dropped by the poll)
    std::string sig;        // content signature of the template last shown (poll refreshes when it changes)
    int owner_tag = 0;
    std::string tpl_name;
    bool is_hq = false;
    int tech_level = 0;
    std::string tag;                // country tag of the player (USA...), for the doctrine roles
    RolePair roles;
    meu::TemplateEval eval;
};

static std::map<uintptr_t, DesState> g_des;
static std::set<uintptr_t> g_tip;     // widgets registered as tooltip sources (owner = view+0x38, see des_reg_tip)
static std::set<uintptr_t> g_bound;   // buttons that already carry our click listener (never bind twice: a second listener makes a click run twice)
static void des_clear_all() { g_des.clear(); g_bound.clear(); g_tip.clear(); }

static std::string loc_or(const char *key, const char *fallback) {
    std::string s = chip_loc(key);
    return s.empty() ? std::string(fallback) : s;
}

static std::string role_label(meu::Role r) {
    return loc_or(meu::role_loc_key(r), meu::role_key(r));
}

static uintptr_t des_active_tpl_data(uintptr_t view, uint64_t *saved_id_out = nullptr) {
    if (!ptr_like(view)) return 0;
    uintptr_t wrap = rq(view + 0x2410);
    if (!ptr_like(wrap)) return 0;
    (void)saved_id_out;   // the template id is not known (+0x160 reads 0); roles are keyed by owner + name
    // Same accessor as the game's own refresh (0x1005e7b50(wrapper) = *(wrapper+8)). view+0x2738 is a pointer to the selected/hovered item, NOT a dirty flag
    // (an earlier version returned wrapper+0x10 whenever it was non-zero, which is not a template and froze the readout).
    return rq(wrap + 8);
}

static void des_refresh_ui(uintptr_t view);

// The designer edits a working copy of the template, which has no engine handle. The registered template of the player (country+0x180) with the same owner and name is the one
// being edited: its handle is the template id. Several templates may share a name: the previous id wins when it is still one of them, then a content match, else none.
static uint64_t des_registered_id(uintptr_t data, const std::string &name, int owner, const std::vector<meu::TemplateSlot> &slots, uint64_t prev) {
    if (!ptr_like(data)) return 0;
    uintptr_t c = player_country_obj();
    uintptr_t arr = 0; int cnt = 0;
    if (!ptr_like(c) || !rd(c + 0x180, &arr, 8) || !rd(c + 0x18c, &cnt, 4) || !ptr_like(arr) || cnt < 1 || cnt > 512) return 0;
    std::vector<std::pair<uint64_t, uintptr_t>> cand;   // id, template object
    for (int i = 0; i < cnt; i++) {
        uintptr_t tpl = 0;
        if (!rd(arr + 8ULL * i, &tpl, 8) || !ptr_like(tpl)) continue;
        if (tpl + 0x18 == data) { uint64_t id = template_object_id(tpl); if (id) return id; }
        int ow = 0; rd(tpl + 0x18 + 0x1c4, &ow, 4);
        if (ow != owner || read_std_string(tpl + 0x18 + 0x8) != name) continue;
        uint64_t id = template_object_id(tpl);
        if (id) cand.push_back({id, tpl});
    }
    if (cand.empty()) return 0;
    if (cand.size() == 1) return cand[0].first;
    for (auto &x : cand) if (x.first == prev) return prev;
    for (auto &x : cand) {
        std::vector<meu::TemplateSlot> s2; std::string n2; uint64_t i2 = 0; int o2 = 0; bool hq2 = false; double cw2 = 0.0;
        if (!read_template_slots(x.second + 0x18, s2, n2, i2, o2, hq2, cw2) || s2.size() != slots.size()) continue;
        bool same = true;
        for (size_t k = 0; k < s2.size() && same; k++) same = s2[k].id == slots[k].id;
        if (same) return x.first;
    }
    return 0;
}

static bool des_role_selectable(const DesState &st, meu::Role r, int mode) {   // mode 1 = primary list, 2 = secondary list
    if (r == meu::Role::NONE) return true;
    if (!meu::role_unlocked(meu_cfg(), r, st.tech_level, st.tag)) return false;   // not unlocked by the landing craft tech or the country's doctrine
    auto vit = st.eval.verdicts.find(r);
    if (vit == st.eval.verdicts.end() || !vit->second.eligible) return false;
    if (mode == 2 && r == st.roles.primary) return false;
    return true;
}
// The dropdown has a "locked" byte (dd+0x95b): Toggle (0x10291b9a0) does nothing while it is set (decompiled). Disabling the expand button alone did not stop the list from opening.
static void des_lock_dd(DesState &st, int mode, bool locked) {
    uintptr_t dd = st.dd[mode];
    if (!dd) return;
    uint8_t fl = 0;
    if (rd(dd + 0x95b, &fl, 1) && fl != (locked ? 1 : 0)) *(volatile uint8_t *)(dd + 0x95b) = locked ? 1 : 0;
}
static void des_close_dd(DesState &st, int mode) {   // close a role list (the same call the designer makes after a selection: Toggle when the expanded flag is set)
    uintptr_t dd = st.dd[mode];
    uint8_t fl = 0;
    if (dd && rd(dd + 0x958, &fl, 1) && fl) ((void (*)(uintptr_t))(0x10291b9a0ULL + mk_slide()))(dd);
}
static void des_pick_role(uintptr_t view, int idx, int mode) {
    auto it = g_des.find(view);
    if (it == g_des.end()) return;
    DesState &st = it->second;
    static const meu::Role MAP[8] = {
        meu::Role::NONE, meu::Role::COMMAND, meu::Role::INFANTRY, meu::Role::ARMOR,
        meu::Role::FIRES, meu::Role::AVIATION, meu::Role::LOGISTICS, meu::Role::RAID
    };
    if (idx < 0 || idx > 7) return;
    meu::Role chosen = MAP[idx];
    if (!st.tpl_id || !des_role_selectable(st, chosen, mode)) return;   // greyed cards do nothing
    if (mode == 1) {
        st.roles.primary = chosen;
        if (st.roles.secondary == chosen && chosen != meu::Role::NONE) st.roles.secondary = meu::Role::NONE;
    } else if (mode == 2) {
        if (chosen == st.roles.primary && chosen != meu::Role::NONE) {
            // keep distinct; secondary cannot duplicate primary
        } else {
            st.roles.secondary = chosen;
        }
    }
    set_template_roles(st.tpl_id, st.owner_tag, st.tpl_name, st.roles);   // saved at once (owner decision 2026-11-26: keep this behaviour)
    amph_roles_save();
    st.roles_dirty = false;
    des_close_dd(st, mode);
    mk_log("[amph] designer role set: template '%s' (id %llx) primary=%s secondary=%s",
        st.tpl_name.c_str(), (unsigned long long)st.tpl_id,
        meu::role_key(st.roles.primary), meu::role_key(st.roles.secondary));
    des_refresh_ui(view);
}

#define DES_PICK(m, i) static void des_pick_##m##_##i(uintptr_t v) { des_pick_role(v, i, m); }
DES_PICK(1, 0) DES_PICK(1, 1) DES_PICK(1, 2) DES_PICK(1, 3) DES_PICK(1, 4) DES_PICK(1, 5) DES_PICK(1, 6) DES_PICK(1, 7)
DES_PICK(2, 0) DES_PICK(2, 1) DES_PICK(2, 2) DES_PICK(2, 3) DES_PICK(2, 4) DES_PICK(2, 5) DES_PICK(2, 6) DES_PICK(2, 7)
static const uintptr_t PICK_FNS[3][8] = {
    {0, 0, 0, 0, 0, 0, 0, 0},
    {(uintptr_t)des_pick_1_0, (uintptr_t)des_pick_1_1, (uintptr_t)des_pick_1_2, (uintptr_t)des_pick_1_3, (uintptr_t)des_pick_1_4, (uintptr_t)des_pick_1_5, (uintptr_t)des_pick_1_6, (uintptr_t)des_pick_1_7},
    {(uintptr_t)des_pick_2_0, (uintptr_t)des_pick_2_1, (uintptr_t)des_pick_2_2, (uintptr_t)des_pick_2_3, (uintptr_t)des_pick_2_4, (uintptr_t)des_pick_2_5, (uintptr_t)des_pick_2_6, (uintptr_t)des_pick_2_7},
};

static int des_dbg_mode() { static int m = [] { const char *e = getenv("NF_MEU_DBG"); return e ? atoi(e) : 0; }(); return m; }
static uintptr_t des_bind(uintptr_t cont, uintptr_t view, const char *name, uintptr_t fn) {   // click listener only (the tooltip is registered separately by des_reg_tip). Dev switch NF_MEU_DBG: 1 = find only
    if (des_dbg_mode() == 1) return find_real(cont, 0x88, name);
    uintptr_t w = nf::shared::find_in(cont, 0x88, name, 1);
    if (w && g_bound.count(w)) return w;
    uintptr_t b = nf::shared::bind_button(cont, view, name, fn, false);
    if (b) g_bound.insert(b);
    return b;
}
// Dynamic tooltip: the game registers the tooltip handler of the designer as the interface at view+0x38 (setup 0x101cbe740: root->vfn 0x248(view+0x38); the thunk
// 0x101cb3cb0 of that interface calls the tooltip function 0x101caf7d0 with this-0x38). Registering the view pointer itself (the first attempt) made the engine call
// another vfn of the view and crashed the template select (docs/troubleshooting.md). Works on any widget (button, icon, text box): vfn 0x240 is a CGuiObject method.
static void des_reg_tip(uintptr_t view, uintptr_t w) {
    if (!w || des_dbg_mode() == 1 || g_tip.count(w)) return;
    uintptr_t own = vf(w, 0x240);
    if (!own) return;
    ((void (*)(uintptr_t, uintptr_t))own)(w, view + 0x38);
    g_tip.insert(w);
}
// Button enable/disable: the designer itself calls vfn 0x2a0 (enable) / 0x2a8 (disable) on its buttons in the refresh (0x101cb3cc0: duplicate_button, reset_button, save_button).
static void des_set_enabled(uintptr_t btn, bool on) {
    if (!btn) return;
    uintptr_t f = vf(btn, on ? 0x2a0 : 0x2a8);
    if (f) ((void (*)(uintptr_t))f)(btn);
}
static void des_clear_color(uintptr_t b) { if (b) set_widget_color(b, 1.0f, 1.0f, 1.0f, 0.02f); }   // transparent but still clickable (alpha 0 is avoided on purpose)
static void des_set_strip(DesState &st, bool show) {   // the composition strip belongs to the non-HQ layout only (it lives at the root of the window, below the dropdowns)
    if (st.strip_shown == (show ? 1 : 0)) return;
    st.strip_shown = show ? 1 : 0;
    for (int i = 0; i < 7; i++) { if (st.comp_ico[i]) nf::shared::show_widget(st.comp_ico[i], show); if (st.comp_txt[i]) nf::shared::show_widget(st.comp_txt[i], show); }
}
// The equipment picture is a clickable icon on top of the original button. Its click runs the same handler the game binds to the button
// (closure RefreshActiveViewCache $_14, 0x101cc9080: toggles the equipment view object at view+0x3a58; its object is {vptr, view}; confirmed by running it: the view opens).
static void des_equip_icon_click(uintptr_t view) {
    static int n = 0; if (n++ < 40) mk_log("[amph] designer: equipment picture clicked");
    if (!ptr_like(view) || !ptr_like(rq(view + 0x3a58))) return;
    alignas(16) uint64_t fake[2] = {0, (uint64_t)view};
    ((void (*)(void *))(0x101cc9080ULL + mk_slide()))(fake);
}
static void des_equip_click_log(uintptr_t) { static int n = 0; if (n++ < 40) mk_log("[amph] designer: division_equipment_btn click reached the button (the game's own handler opens the equipment view)"); }
static void des_bind_widgets(uintptr_t view) {
    if (!ptr_like(view)) return;
    uintptr_t root = rq(view + 0x68);
    if (!ptr_like(root)) return;
    uintptr_t nhq = find_real(root, 0x1f8, "non_hq_view");
    if (!nhq) return;
    DesState &st = g_des[view];
    st.vt = rq(view);
    st.sig.clear();
    st.non_hq = nhq;
    char nm[48];
    st.cap_yes = find_real(nhq, 0xa8, "mk_amph_cap_yes");
    st.cap_no = find_real(nhq, 0xa8, "mk_amph_cap_no");
    st.w_cw_text = find_real(nhq, 0x98, "mk_amph_cw_text");
    for (int i = 0; i < 7; i++) {
        snprintf(nm, sizeof nm, "mk_amph_pri_ico_%d", i); st.pri_ico[i] = find_real(nhq, 0xa8, nm);
        snprintf(nm, sizeof nm, "mk_amph_sec_ico_%d", i); st.sec_ico[i] = find_real(nhq, 0xa8, nm);
        snprintf(nm, sizeof nm, "mk_amph_comp_ico_%d", i); st.comp_ico[i] = find_real(root, 0xa8, nm);   // the strip is a child of the window root (below the dropdowns), not of non_hq_view
        snprintf(nm, sizeof nm, "mk_amph_comp_txt_%d", i); st.comp_txt[i] = find_real(root, 0x98, nm);
    }
    st.w_equip = des_bind(nhq, view, "division_equipment_btn", (uintptr_t)des_equip_click_log);   // an extra listener that only logs: tells whether a mouse click reaches the button (the game's own handler opens the equipment view)
    st.strip_shown = -1;
    st.pri_prio = find_real(nhq, 0xa8, "mk_amph_pri_prio_icon");
    st.sec_prio = find_real(nhq, 0xa8, "mk_amph_sec_prio_icon");
    st.pri_none = find_real(nhq, 0x98, "mk_amph_pri_none");
    st.sec_none = find_real(nhq, 0x98, "mk_amph_sec_none");
    // Role lists: two real dropDownBoxType (the engine opens and closes them, closes one when the other opens, and closes on a click elsewhere).
    // The expand button of the dropdown is the role button; the expanded window holds one static card per role (button + icon + name + requirement).
    static const char *DD_NAMES[3] = {"", "mk_amph_role_dd", "mk_amph_sec_role_dd"};
    static const char *PFX[3] = {"", "mk_amph_rpick", "mk_amph_spick"};
    for (int m = 1; m <= 2; m++) {
        uintptr_t dd = find_real(nhq, 0xc0, DD_NAMES[m]);
        if (!dd) continue;
        st.dd[m] = dd;
        st.w_exp[m] = rq(dd + 0x948);
        uintptr_t eb = rq(dd + 0x940);   // expand button (FUN_10291c2d0)
        if (!ptr_like(eb)) eb = 0;
        (m == 1 ? st.w_role_btn : st.w_sec_btn) = eb;
        uintptr_t exp = st.w_exp[m];
        if (!ptr_like(exp)) continue;
        for (int i = 0; i < 8; i++) {
            char nb[48];
            snprintf(nb, sizeof nb, "%s_%d", PFX[m], i);
            st.w_rpick[m][i] = des_bind(exp, view, nb, PICK_FNS[m][i]);
            snprintf(nb, sizeof nb, "%s_t_%d", PFX[m], i); st.w_rpick_t[m][i] = find_real(exp, 0x98, nb);
            snprintf(nb, sizeof nb, "%s_r_%d", PFX[m], i); st.w_rpick_r[m][i] = find_real(exp, 0x98, nb);
            snprintf(nb, sizeof nb, "%s_ico_%d", PFX[m], i); st.w_rpick_i[m][i] = find_real(exp, 0xa8, nb);
        }
    }
    // tooltip sources
    des_reg_tip(view, st.cap_yes); des_reg_tip(view, st.cap_no); des_reg_tip(view, st.w_cw_text);
    des_reg_tip(view, st.w_role_btn); des_reg_tip(view, st.w_sec_btn);
    for (int i = 0; i < 7; i++) { des_reg_tip(view, st.comp_ico[i]); des_reg_tip(view, st.comp_txt[i]); }
    for (int m = 1; m <= 2; m++) for (int i = 0; i < 8; i++) des_reg_tip(view, st.w_rpick[m][i]);
}

// The designer view is built by setup during the game load, and the load poll resets the per-session registries right after it, so the setup alone cannot be relied on.
// Every designer hook therefore calls this: a view we do not know yet gets its widgets found and its buttons bound (widgets already bound are skipped).
static void des_ensure(uintptr_t view) {
    if (!mk_amph_designer_on || !ptr_like(view)) return;
    if (g_des.find(view) != g_des.end()) return;
    des_bind_widgets(view);
}

static void des_refresh_ui(uintptr_t view) {
    if (!mk_amph_designer_on || des_dbg_mode() == 3) return;
    auto it = g_des.find(view);
    if (it == g_des.end()) return;
    DesState &st = it->second;
    if (!st.non_hq) return;

    uint64_t saved_id = 0;
    uintptr_t data = des_active_tpl_data(view, &saved_id);
    if (!ptr_like(data)) return;

    std::vector<meu::TemplateSlot> slots;
    double eng_cw = 0.0;
    if (!read_template_slots(data, slots, st.tpl_name, st.tpl_id, st.owner_tag, st.is_hq, eng_cw)) return;
    st.tpl_id = des_registered_id(data, st.tpl_name, st.owner_tag, slots, st.tpl_id);   // 0 for a template that is not saved yet
    if (st.is_hq) {
        des_set_strip(st, false);
        for (int m = 1; m <= 2; m++) des_close_dd(st, m);
        return;
    }
    des_set_strip(st, true);

    const meu::Config &cfg = meu_cfg();
    uintptr_t c_obj = player_country_obj();
    st.tech_level = country_amphib_tech_level(cfg, c_obj);
    st.tag = country_tag_string(mk::player_country());
    int delta = g_width_delta_override + (int)mk_amph_width_delta;
    st.eval = meu::evaluate_template(cfg, slots, st.tech_level, delta);
    {   // roles shown = the draft while the owner is choosing for this template, otherwise what is saved
        std::string key = tpl_name_key(st.owner_tag, st.tpl_name);
        if (st.draft_key != key) { st.draft_key = key; st.roles_dirty = false; }
        if (!st.roles_dirty) st.roles = get_template_roles(st.tpl_id, st.owner_tag, st.tpl_name);
    }

    std::string GR = loc_or("MK_AMPH_GRAY", "");
    std::string G = loc_or("MK_AMPH_G", ""), R = loc_or("MK_AMPH_R", ""), Y = loc_or("MK_AMPH_Y", ""), E = loc_or("MK_AMPH_E", "");

    // 1. Amphibious capability: icon meu_1 (capable) or meu_0 (not capable)
    if (st.cap_yes) nf::shared::show_widget(st.cap_yes, st.eval.amphibious_capable);
    if (st.cap_no) nf::shared::show_widget(st.cap_no, !st.eval.amphibious_capable);

    // 2. Width / cap counter
    if (st.w_cw_text) {
        char buf[96];
        bool ok_cw = st.eval.width_cap > 0 && st.eval.total_combat_width <= (double)st.eval.width_cap + 1e-6;
        snprintf(buf, sizeof buf, "%s%.0f / %d%s", (ok_cw ? G.c_str() : R.c_str()), st.eval.total_combat_width, st.eval.width_cap, E.c_str());
        set_text(st.w_cw_text, buf);
    }

    // 3. Role buttons: the icon of the current role is shown on each button; a role the template does not meet tints the button yellow
    auto role_ok = [&](meu::Role r) {
        auto vit = st.eval.verdicts.find(r);
        return vit != st.eval.verdicts.end() && vit->second.eligible;
    };
    for (int i = 0; i < 7; i++) {
        if (st.pri_ico[i]) nf::shared::show_widget(st.pri_ico[i], st.roles.primary == ROLE7[i]);
        if (st.sec_ico[i]) nf::shared::show_widget(st.sec_ico[i], st.roles.secondary == ROLE7[i]);
    }
    if (st.pri_none) nf::shared::show_widget(st.pri_none, st.roles.primary == meu::Role::NONE);
    if (st.sec_none) nf::shared::show_widget(st.sec_none, st.roles.secondary == meu::Role::NONE);
    // Role buttons: disabled (grey, not clickable) when there is nothing to choose and nothing is set; a set role the template no longer meets is greyed but stays clickable (so it can be changed).
    // The button sprite is dark, so the grey look is also put on the icons on top of it (the markers and the role icon) and on the "..." text.
    auto any_choice = [&](int mode) { for (int i = 0; i < 7; i++) if (des_role_selectable(st, ROLE7[i], mode)) return true; return false; };
    auto tint = [&](uintptr_t w, bool off) { if (w) set_widget_color(w, off ? 0.55f : 1.0f, off ? 0.55f : 1.0f, off ? 0.55f : 1.0f, off ? 0.40f : 1.0f); };
    auto btn_state = [&](uintptr_t b, uintptr_t prio, uintptr_t *icons, meu::Role cur, int mode) {
        bool enabled = st.tpl_id != 0 && any_choice(mode);   // no saved template or nothing to choose = grey and locked (a set role the template no longer meets is greyed too)
        bool off = !enabled || (cur != meu::Role::NONE && !role_ok(cur));
        if (!enabled) des_close_dd(st, mode);
        des_lock_dd(st, mode, !enabled);
        des_set_enabled(b, enabled);
        tint(b, off); tint(prio, off);
        for (int i = 0; i < 7; i++) tint(icons[i], off);
        return enabled;
    };
    bool en1 = btn_state(st.w_role_btn, st.pri_prio, st.pri_ico, st.roles.primary, 1);
    bool en2 = btn_state(st.w_sec_btn, st.sec_prio, st.sec_ico, st.roles.secondary, 2);
    if (st.pri_none) { std::string t = (en1 ? "" : GR) + "..." + (en1 ? "" : E); set_text(st.pri_none, t); }
    if (st.sec_none) { std::string t = (en2 ? "" : GR) + "..." + (en2 ? "" : E); set_text(st.sec_none, t); }
    if (!en1) des_close_dd(st, 1);
    if (!en2) des_close_dd(st, 2);

    // 4. Composition strip: percentage of the role (predominance roles) or the unit count (presence roles); green when the template qualifies
    for (int i = 0; i < 7; i++) {
        if (!st.comp_txt[i]) continue;
        meu::Role r = ROLE_DISP[i];
        auto vit = st.eval.verdicts.find(r);
        auto rit = cfg.roles.find(r);
        std::string t = "-";
        if (vit != st.eval.verdicts.end() && rit != cfg.roles.end()) {
            char b[32];
            if (rit->second.is_predominance) snprintf(b, sizeof b, "%.0f%%", vit->second.share * 100.0);
            else snprintf(b, sizeof b, "%d", vit->second.unit_count);
            t = vit->second.eligible ? (G + b + E) : std::string(b);
        }
        set_text(st.comp_txt[i], t);
    }

    // 6. Role cards of both lists (a card the template cannot take is disabled and greyed; the engine opens/closes the lists)
    static const meu::Role MAP[8] = {
        meu::Role::NONE, meu::Role::COMMAND, meu::Role::INFANTRY, meu::Role::ARMOR,
        meu::Role::FIRES, meu::Role::AVIATION, meu::Role::LOGISTICS, meu::Role::RAID
    };
    for (int m = 1; m <= 2; m++) {
        for (int i = 0; i < 8; i++) {
            meu::Role r = MAP[i];
            std::string reason;
            bool locked = r != meu::Role::NONE && !meu::role_unlocked(cfg, r, st.tech_level, st.tag);
            if (locked) reason = loc_or("MK_MEU_ROLE_LOCKED", "Locked: landing craft tech level") + " " + std::to_string(meu::role_unlock_level(cfg, r));
            else if (r != meu::Role::NONE) {
                auto vit = st.eval.verdicts.find(r);
                if (vit != st.eval.verdicts.end()) reason = vit->second.reason;
            }
            bool sel = des_role_selectable(st, r, m);
            if (st.w_rpick[m][i]) des_set_enabled(st.w_rpick[m][i], sel);
            tint(st.w_rpick[m][i], !sel);
            tint(st.w_rpick_i[m][i], !sel);
            if (st.w_rpick_t[m][i]) {
                std::string nm = (r == meu::Role::NONE) ? loc_or("MK_MEU_ROLE_NONE", "None") : role_label(r);
                set_text(st.w_rpick_t[m][i], sel ? nm : (GR + nm + E));
            }
            if (st.w_rpick_r[m][i]) set_text(st.w_rpick_r[m][i], (sel ? G : GR) + reason + E);
        }
    }
}

// Called from the plugin poll (idle tick, main thread): the readout follows the template content whatever path changed it.
static void des_poll() {
    if (!mk_amph_designer_on || g_des.empty()) return;
    static auto t0 = std::chrono::steady_clock::now();
    auto nw = std::chrono::steady_clock::now();
    if (std::chrono::duration<double>(nw - t0).count() < 0.15) return;
    t0 = nw;
    std::vector<uintptr_t> views; for (const auto &kv : g_des) views.push_back(kv.first);
    for (uintptr_t v : views) {
        auto it = g_des.find(v); if (it == g_des.end()) continue;
        DesState &st = it->second;
        if (!ptr_like(v) || rq(v) != st.vt) { g_des.erase(it); continue; }   // view gone
        uintptr_t root = rq(v + 0x68);
        uintptr_t nhq = ptr_like(root) ? find_real(root, 0x1f8, "non_hq_view") : 0;
        if (!nhq || nhq != st.non_hq) { g_des.erase(it); { g_bound.clear(); g_tip.clear(); } continue; }   // the widget tree was rebuilt: the next designer hook binds it again
        uintptr_t data = des_active_tpl_data(v);
        if (!ptr_like(data)) continue;
        std::vector<meu::TemplateSlot> slots; std::string nm; uint64_t id = 0; int owner = 0; bool hq = false; double cw = 0.0;
        if (!read_template_slots(data, slots, nm, id, owner, hq, cw)) continue;
        std::string sig = nm + "|" + std::to_string(owner) + (hq ? "|hq" : "|");
        for (const auto &s : slots) sig += "|" + s.id + (s.is_line ? "L" : "S");
        if (sig == st.sig) continue;
        st.sig = sig;
        des_refresh_ui(v);
    }
}

static std::string des_widget_name(uintptr_t w) {   // the game reads the hovered widget's name the same way (vfn 0xa8 returns a libc++ string)
    uintptr_t f = vf(w, 0xa8);
    if (!f) return "";
    uint8_t *p = ((uint8_t * (*)(uintptr_t)) f)(w);
    if (!ptr_like((uintptr_t)p)) return "";
    if (p[0] & 1) {
        uint64_t n = *(uint64_t *)(p + 8); uintptr_t d = *(uintptr_t *)(p + 0x10);
        return (n > 0 && n < 64 && ptr_like(d)) ? std::string((const char *)d, n) : "";
    }
    return std::string((const char *)(p + 1), p[0] >> 1);
}

static bool des_handle_tooltip(uintptr_t view, uintptr_t hovered, uintptr_t tooltip_obj) {
    if (!mk_amph_designer_on || !ptr_like(tooltip_obj) || !hovered) return false;
    auto it = g_des.find(view);
    if (it == g_des.end()) return false;
    const DesState &st = it->second;
    if (st.is_hq) return false;
    std::string nm = des_widget_name(hovered);
    // the expand buttons of the role dropdowns are named "expand_button" (a fixed engine name): they are told apart by pointer
    if (st.w_role_btn && hovered == st.w_role_btn) nm = "mk_amph_role_btn";
    else if (st.w_sec_btn && hovered == st.w_sec_btn) nm = "mk_amph_sec_role_btn";
    if (nm.compare(0, 8, "mk_amph_") != 0) return false;

    std::string title, body;
    std::string G = loc_or("MK_AMPH_G", ""), R = loc_or("MK_AMPH_R", ""), Y = loc_or("MK_AMPH_Y", ""), E = loc_or("MK_AMPH_E", "");

    if (nm == "mk_amph_cap_yes" || nm == "mk_amph_cap_no") {
        title = loc_or("MK_MEU_TT_CAPABLE_TITLE", "Amphibious Assault Capability");
        if (st.eval.amphibious_capable) {
            body = G + loc_or("MK_MEU_TT_CAPABLE_OK", "All line battalions are amphibious capable. Support companies are excluded from this check.") + E;
        } else if (st.eval.line_battalion_count <= 0) {
            body = R + loc_or("MK_MEU_TT_CAPABLE_NOLINE", "The template has no line battalion.") + E;
        } else {
            body = R + loc_or("MK_MEU_TT_CAPABLE_BAD", "Blocked by non-amphibious line battalion(s):") + E;
            for (const std::string &b : st.eval.offending_battalions) body += "\n  - " + b;
        }
    } else if (nm == "mk_amph_equip_icon") {
        title = loc_or("DIVISION_EQUIPMENT", "Equipment");
        body = loc_or("DIVISION_EQUIPMENT_DESC", "");
    } else if (nm == "mk_amph_cw_text") {
        title = loc_or("MK_MEU_TT_CW_TITLE", "Amphibious Combat Width Limit");
        std::string status_line = st.eval.width_cap <= 0
            ? (R + loc_or("MK_MEU_CW_NO_TECH", "Tech level 0: cannot embark for assault.") + E)
            : (st.eval.total_combat_width <= (double)st.eval.width_cap + 1e-6
                ? (G + loc_or("MK_MEU_CW_OK", "Within cap: eligible for amphibious assault embarkation.") + E)
                : (R + loc_or("MK_MEU_CW_OVER", "Above cap: cannot embark for assault (normal naval transport still allowed).") + E));
        char b[384];
        snprintf(b, sizeof b, "Division width: %.0f / cap: %d (amphibious tech level %d, modifier %+d).\n%s",
            st.eval.total_combat_width, st.eval.width_cap, st.tech_level,
            g_width_delta_override + (int)mk_amph_width_delta, status_line.c_str());
        body = b;
    } else if (nm == "mk_amph_role_btn" || nm == "mk_amph_sec_role_btn") {
        bool pri = (nm == "mk_amph_role_btn");
        meu::Role r = pri ? st.roles.primary : st.roles.secondary;
        title = pri ? loc_or("MK_MEU_TT_PRIMARY", "Primary MEU role") : loc_or("MK_MEU_TT_SECONDARY", "Secondary MEU role");
        if (!st.tpl_id) {
            body = loc_or("MK_MEU_TT_ROLE_SAVE_FIRST", "Save the template first: roles belong to a saved template.");
        } else if (r == meu::Role::NONE) {
            body = loc_or("MK_MEU_ROLE_NONE", "None") + "\n" + loc_or("MK_MEU_TT_ROLE_CLICK", "Click to choose the role.");
        } else {
            auto vit = st.eval.verdicts.find(r);
            body = role_label(r);
            if (vit != st.eval.verdicts.end()) body += "\n" + (vit->second.eligible ? G + loc_or("MK_MEU_ELIGIBLE", "Eligible") : Y + loc_or("MK_MEU_INELIGIBLE", "Ineligible")) + E + ": " + vit->second.reason;
            { std::string fx = effui::role_effects_text(r); if (!fx.empty()) body += "\n\n" + fx; }
            body += "\n" + loc_or("MK_MEU_TT_ROLE_CLICK", "Click to choose the role.");
        }
    } else if (nm.compare(0, 17, "mk_amph_comp_ico_") == 0 || nm.compare(0, 17, "mk_amph_comp_txt_") == 0) {
        int i = nm.back() - '0';
        if (i < 0 || i > 6) return false;
        meu::Role r = ROLE_DISP[i];
        title = role_label(r);
        auto vit = st.eval.verdicts.find(r);
        if (vit != st.eval.verdicts.end()) body = (vit->second.eligible ? G + loc_or("MK_MEU_ELIGIBLE", "Eligible") : Y + loc_or("MK_MEU_INELIGIBLE", "Ineligible")) + E + ": " + vit->second.reason;
        { std::string fx = effui::role_effects_text(r); if (!fx.empty()) body += "\n\n" + fx; }
    } else if ((nm.compare(0, 14, "mk_amph_rpick_") == 0 || nm.compare(0, 14, "mk_amph_spick_") == 0) && nm.size() == 15) {
        int pidx = nm.back() - '0';
        if (pidx < 0 || pidx > 7) return false;
        static const meu::Role MAP[8] = {
            meu::Role::NONE, meu::Role::COMMAND, meu::Role::INFANTRY, meu::Role::ARMOR,
            meu::Role::FIRES, meu::Role::AVIATION, meu::Role::LOGISTICS, meu::Role::RAID
        };
        meu::Role r = MAP[pidx];
        title = (r == meu::Role::NONE) ? loc_or("MK_MEU_ROLE_NONE", "None") : role_label(r);
        if (r != meu::Role::NONE && !meu::role_unlocked(meu_cfg(), r, st.tech_level, st.tag)) {
            body = R + loc_or("MK_MEU_ROLE_LOCKED", "Locked: landing craft tech level") + " " + std::to_string(meu::role_unlock_level(meu_cfg(), r)) + E + "\n" + loc_or("MK_MEU_ROLE_LOCKED_DESC", "Roles are unlocked by the landing craft technologies; a country with its own amphibious doctrine has the roles of that doctrine from the start.");
        } else if (r == meu::Role::NONE) {
            body = loc_or("MK_MEU_TT_ROLE_CLEAR", "Clear role assignment.");
        } else {
            auto vit = st.eval.verdicts.find(r);
            if (vit != st.eval.verdicts.end()) {
                body = (vit->second.eligible ? G + loc_or("MK_MEU_ELIGIBLE", "Eligible") : R + loc_or("MK_MEU_INELIGIBLE", "Ineligible")) + E + ": " + vit->second.reason;
            }
            { std::string fx = effui::role_effects_text(r); if (!fx.empty()) body += "\n\n" + fx; }
        }
    } else {
        return false;
    }

    *(std::string *)tooltip_obj = title;
    *(std::string *)((uint8_t *)tooltip_obj + 0x18) = body;
    return true;
}

}  // namespace designer
}  // namespace amph

extern "C" {

MK_ORIG(amph_des_setup, uintptr_t, (uintptr_t view));
MK_HOOK(amph_des_setup, uintptr_t, (uintptr_t view)) {
    uintptr_t r = mkhook_orig_amph_des_setup(view);
    amph::designer::g_bound.clear(); amph::designer::g_tip.clear();   // setup builds a fresh widget tree: nothing of the old one is bound any more (and its addresses may be reused)
    amph::designer::g_des.erase(view);
    if (amph::designer::g_des.size() > 32) amph::designer::g_des.clear();
    amph::designer::des_bind_widgets(view);
    amph::designer::des_refresh_ui(view);
    return r;
}

// Template selection in the designer (0x101cbe370, called by the template list and by 0x101cbe340). It does not go through the full refresh (0x101cb3cc0),
// so without this hook the readout kept showing the first template.
MK_ORIG(amph_des_select, void, (uintptr_t view, uintptr_t tpl));
MK_HOOK(amph_des_select, void, (uintptr_t view, uintptr_t tpl)) {
    mkhook_orig_amph_des_select(view, tpl);
    amph::designer::des_ensure(view);
    amph::designer::des_refresh_ui(view);
}

MK_ORIG(amph_des_refresh, uintptr_t, (uintptr_t view));
MK_HOOK(amph_des_refresh, uintptr_t, (uintptr_t view)) {
    uintptr_t r = mkhook_orig_amph_des_refresh(view);
    amph::designer::des_ensure(view);
    amph::designer::des_refresh_ui(view);
    return r;
}

MK_ORIG(amph_des_tooltip, uintptr_t, (uintptr_t view, uintptr_t hovered, uintptr_t tooltip_obj));
MK_HOOK(amph_des_tooltip, uintptr_t, (uintptr_t view, uintptr_t hovered, uintptr_t tooltip_obj)) {
    amph::designer::des_ensure(view);
    { static std::set<std::string> seen; std::string hn = amph::designer::des_widget_name(hovered); if (seen.size() < 60 && seen.insert(hn).second) mk_log("[amph] designer tooltip hover: '%s'", hn.c_str()); }
    if (amph::designer::des_handle_tooltip(view, hovered, tooltip_obj)) return 1;
    return mkhook_orig_amph_des_tooltip(view, hovered, tooltip_obj);
}

// Role assignment is not tied to the player: the store is keyed by the template id, so any country (the AI too) can have roles. Exports for other code (AI logic, other plugins):
//   mk_amph_set_template_roles(template_id, primary, secondary) / mk_amph_get_template_roles(template_id, &primary, &secondary); roles are the meu::Role numbers (0 = none, 1 = command .. 7 = raid).
//   Template ids come from amph::designer::template_object_id(templateObject) (collect_country_templates(cfg, countryObject, out) lists the templates of any country with their ids).
__attribute__((visibility("default"))) void mk_amph_set_template_roles(uint64_t id, int primary, int secondary) {
    if (!id || primary < 0 || primary >= (int)amph::meu::Role::COUNT || secondary < 0 || secondary >= (int)amph::meu::Role::COUNT) return;
    amph::designer::set_template_roles(id, 0, "", amph::designer::RolePair{(amph::meu::Role)primary, (amph::meu::Role)secondary});
    amph_roles_save();
}
__attribute__((visibility("default"))) void mk_amph_get_template_roles(uint64_t id, int *primary, int *secondary) {
    amph::designer::RolePair rp = amph::designer::get_template_roles(id, 0, "");
    if (primary) *primary = (int)rp.primary;
    if (secondary) *secondary = (int)rp.secondary;
}
// (The template update / create hooks are gone: roles are keyed by the template id, which does not change on a rename and is new for a new template.)

}  // extern "C"

MK_COMMAND(meu_eval, "mk_meu_eval", "Evaluate all player division templates for MEU roles, amphibious capability, and width cap.", mk::NoArgs) {
    uintptr_t c = amph::player_country_obj();
    if (!c) { reply.fail("No player country loaded."); return; }
    const auto &cfg = amph::meu_cfg();
    int tech = amph::designer::country_amphib_tech_level(cfg, c);
    std::vector<amph::designer::TemplateSnapshot> snaps;
    amph::designer::collect_country_templates(cfg, c, snaps);
    mk_log("[amph] meu_eval: tech_level=%d, %zu non-HQ template(s)", tech, snaps.size());
    for (const auto &ts : snaps) {
        std::string elig;
        for (const auto &kv : ts.eval.verdicts) {
            if (kv.second.eligible) {
                if (!elig.empty()) elig += ",";
                elig += amph::meu::role_key(kv.first);
            }
        }
        std::string off;
        for (const auto &b : ts.eval.offending_battalions) {
            if (!off.empty()) off += ",";
            off += b;
        }
        mk_log("[amph] tpl '%s' (id %llx): cw %.0f/%d (%s), amphib=%d%s, eligible=[%s], assigned=(%s, %s)",
            ts.name.c_str(), (unsigned long long)ts.tpl_id,
            ts.eval.total_combat_width, ts.eval.width_cap, ts.eval.embarkable_assault ? "OK" : "NO",
            (int)ts.eval.amphibious_capable, off.empty() ? "" : (" off:" + off).c_str(),
            elig.c_str(), amph::meu::role_key(ts.roles.primary), amph::meu::role_key(ts.roles.secondary));
    }
    reply.say("Evaluated %zu templates (tech level %d); details in modkit.log.", snaps.size(), tech);
}
