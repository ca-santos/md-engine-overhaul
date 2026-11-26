// meu_armyui.inc: Grupo MEU button in the army header (CArmyBadgeView), included by amphibious_ops.cc after meu_runtime.inc.
// Screen: md-expansion interface/unitview.gui (editor project tools/gui-editor/projects/unitview.json): `mk_meu_btn` + `mk_meu_btn_t` in army_badge_view.
// Engine (docs/amphibious-meu-phase4.md): setup 0x101fad4e0 (param = the badge view, widgets looked up in the container view+0x20, the view itself is the tooltip owner),
// tooltip function 0x101fb0e70 (view, hovered widget, tooltip). The army of a badge is found by scanning the view for a pointer to a plain COrdersGroup (vtable 0x1035174a0, +0x39 == 0).

namespace amph {
namespace armyui {

struct Badge {
    uintptr_t vt = 0;
    uintptr_t cont = 0;
    uintptr_t btn = 0, txt = 0;
    int off = -1;           // view offset where the army pointer was found
    int shown = -1;         // visibility last applied
    std::string label;
};
static std::map<uintptr_t, Badge> g_badges;

static const uint64_t BADGE_VT = 0x10363e3f8ULL;
static const uint64_t GROUP_VT = 0x1035174a0ULL;

// The plain army (COrdersGroup) that a badge shows; 0 for an army group badge or an empty badge.
// Confirmed 2026-11-26 (probe amph_badgearmy.cc): the badge keeps the army as a HANDLE {type 0x35, id} at view+0x1f8 (8 bytes), which resolves (0x10280ef30) to the COrdersGroup itself.
// The offset is cached; if it ever moves the view is scanned for a handle (every 4 bytes) or a direct pointer.
static uintptr_t army_from_word(uint64_t w) {
    if (!w) return 0;
    typedef uintptr_t (*res_t)(const void *);
    uintptr_t r = ((res_t)(0x10280ef30ULL + mk_slide()))(&w);
    if (!ptr_like(r)) return 0;
    uint64_t gvt = GROUP_VT + mk_slide();
    for (uintptr_t c : {r, r + 0x10}) { uint8_t ag = 1; if (ptr_like(c) && rq(c) == gvt && rd(c + 0x39, &ag, 1) && ag == 0) return c; }
    return 0;
}
static uintptr_t find_army(uintptr_t view, Badge *b) {
    uint64_t gvt = GROUP_VT + mk_slide();
    int known = b && b->off >= 0 ? b->off : 0x1f8;
    if (uintptr_t g = army_from_word(rq(view + known))) return g;
    for (int o = 0x28; o < 0x3000; o += 4) {
        uint64_t w = rq(view + o);
        uintptr_t g = army_from_word(w);
        if (!g && !(o & 7) && ptr_like(w) && rq(w) == gvt) { uint8_t ag = 1; if (rd(w + 0x39, &ag, 1) && ag == 0) g = (uintptr_t)w; }
        if (!g) continue;
        if (b && b->off != o) { b->off = o; mk_log("[amph] army badge %llx: army found at view+0x%x", (unsigned long long)view, o); }
        return g;
    }
    return 0;
}

static std::vector<uintptr_t> army_divisions(uintptr_t g) {
    std::vector<uintptr_t> out;
    uint64_t arr = rq(g + 0x50); int cnt = 0; rd(g + 0x5c, &cnt, 4);
    if (!ptr_like(arr) || cnt < 1 || cnt > 512) return out;
    for (int i = 0; i < cnt; i++) { uint64_t e = rq(arr + 8ULL * i); if (ptr_like(e)) out.push_back((uintptr_t)(e - 0xb8)); }   // elements are unit+0xb8 (docs/amphibious-army-link-research.md)
    return out;
}

static meu::MeuGroup *group_of_army(uintptr_t g) {
    uint64_t key = rq(g + 8);
    for (auto &kv : meu_rt::g_reg.groups) if (kv.second.army_group_key == key) return &kv.second;
    return nullptr;
}

static void on_click(uintptr_t view) {
    auto it = g_badges.find(view);
    if (it == g_badges.end()) return;
    uintptr_t g = find_army(view, &it->second);
    if (!g) { mk_log("[amph] army badge %llx: click, but no army pointer found", (unsigned long long)view); return; }
    if (meu::MeuGroup *grp = group_of_army(g)) { std::string r = meu_rt::disband(grp->id); mk_log("[amph] army badge: %s", r.c_str()); return; }
    std::vector<uintptr_t> units = army_divisions(g);
    std::string r = meu_rt::form("", units, g);
    size_t p = 0; while (p < r.size()) { size_t e = r.find('\n', p); if (e == std::string::npos) e = r.size(); if (e > p) mk_log("[amph] army badge: %s", r.substr(p, e - p).c_str()); p = e + 1; }
    char b[512]; snprintf(b, sizeof b, "%s", r.substr(0, r.find('\n')).c_str()); amph_notify_text(b);
}

static void on_setup(uintptr_t view) {
    if (!ptr_like(view)) return;
    Badge &b = g_badges[view];
    b = Badge{};
    b.vt = rq(view);
    b.cont = rq(view + 0x20);
    if (!ptr_like(b.cont)) return;
    b.btn = nf::shared::bind_button(b.cont, view, "mk_meu_btn", (uintptr_t)on_click, false);   // click listener only
    b.txt = find_real(b.cont, 0x98, "mk_meu_btn_t");
    if (b.btn) {   // the badge view is its own tooltip owner (the game does the same for its buttons: btn->vfn 0x240(btn, view))
        uintptr_t own = vf(b.btn, 0x240);
        if (own) ((void (*)(uintptr_t, uintptr_t))own)(b.btn, view);
    }
    mk_log("[amph] army badge %llx set up: button %s, label %s", (unsigned long long)view, b.btn ? "bound" : "NOT FOUND (unitview.gui not updated?)", b.txt ? "found" : "not found");
}

// Idle poll: drop badges that are gone, show the button only on plain armies of the player, label it.
static void poll() {
    if (g_badges.empty()) return;
    static auto t0 = std::chrono::steady_clock::now();
    auto nw = std::chrono::steady_clock::now();
    if (std::chrono::duration<double>(nw - t0).count() < 0.5) return;
    t0 = nw;
    int pc = mk::player_country();
    std::vector<uintptr_t> views; for (const auto &kv : g_badges) views.push_back(kv.first);
    for (uintptr_t v : views) {
        auto it = g_badges.find(v); if (it == g_badges.end()) continue;
        Badge &b = it->second;
        if (!ptr_like(v) || rq(v) != b.vt || !b.btn) { if (!ptr_like(v) || rq(v) != b.vt) g_badges.erase(it); continue; }
        uintptr_t g = find_army(v, &b);
        int owner = 0; if (g) rd(g + 0x3c, &owner, 4);
        bool show = g && owner == pc;
        int sv = show ? 1 : 0;
        if (b.shown != sv) { nf::shared::show_widget(b.btn, show); if (b.txt) nf::shared::show_widget(b.txt, show); b.shown = sv; }
        if (!show || !b.txt) continue;
        meu::MeuGroup *grp = group_of_army(g);
        std::string want = grp ? (meu_rt::g_reg.groups.empty() ? "MEU" : "MEU") : "MEU";
        std::string G = designer::loc_or("MK_AMPH_G", ""), E = designer::loc_or("MK_AMPH_E", "");
        want = grp ? (G + "MEU" + E) : std::string("MEU");
        if (want != b.label) { set_text(b.txt, want); b.label = want; }
    }
}

static bool tooltip(uintptr_t view, uintptr_t hovered, uintptr_t tooltip_obj) {
    auto it = g_badges.find(view);
    if (it == g_badges.end() || !hovered || !ptr_like(tooltip_obj)) return false;
    { static std::set<std::string> seen; std::string hn = designer::des_widget_name(hovered); if (seen.size() < 40 && seen.insert(hn).second) mk_log("[amph] army badge tooltip hover: '%s'%s", hn.c_str(), hovered == it->second.btn ? " (our button)" : ""); }
    if (hovered != it->second.btn && designer::des_widget_name(hovered) != "mk_meu_btn") return false;   // by pointer or by name
    uintptr_t g = find_army(view, &it->second);
    std::string G = designer::loc_or("MK_AMPH_G", ""), R = designer::loc_or("MK_AMPH_R", ""), E = designer::loc_or("MK_AMPH_E", "");
    std::string title = designer::loc_or("MK_MEU_TT_ARMYBTN_TITLE", "Grupo MEU"), body;
    if (!g) body = R + designer::loc_or("MK_MEU_TT_ARMYBTN_NOARMY", "No army found for this header.") + E;
    else if (meu::MeuGroup *grp = group_of_army(g)) body = G + designer::loc_or("MK_MEU_TT_ARMYBTN_IS", "This army is a MEU group.") + E + "\n" + meu_rt::describe(*grp) + "\n" + designer::loc_or("MK_MEU_TT_ARMYBTN_DISBAND", "Click to dissolve the group (the divisions stay in this army).");
    else body = designer::loc_or("MK_MEU_TT_ARMYBTN_FORM", "Click to form a MEU group from the divisions of this army. Their roles come from their templates (Division Designer).");
    *(std::string *)tooltip_obj = title;
    *(std::string *)((uint8_t *)tooltip_obj + 0x18) = body;
    return true;
}

}  // namespace armyui
}  // namespace amph

extern "C" {
MK_ORIG(amph_badge_setup, void, (uintptr_t view));
MK_HOOK(amph_badge_setup, void, (uintptr_t view)) {
    mkhook_orig_amph_badge_setup(view);
    amph::armyui::on_setup(view);
}
MK_ORIG(amph_badge_tooltip, uintptr_t, (uintptr_t view, uintptr_t hovered, uintptr_t tooltip_obj));
MK_HOOK(amph_badge_tooltip, uintptr_t, (uintptr_t view, uintptr_t hovered, uintptr_t tooltip_obj)) {
    if (amph::armyui::tooltip(view, hovered, tooltip_obj)) return 1;
    return mkhook_orig_amph_badge_tooltip(view, hovered, tooltip_obj);
}
}  // extern "C"
