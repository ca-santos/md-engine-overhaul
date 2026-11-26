// meu_designer_dev.inc: lab entry points for the Division Designer (Fase 3). Included by ../src/amphibious_ops.cc after meu_designer_ui.inc.
// Driven by the flow injector (dev/inject/amph_flow.cc: desdump, desrefresh, desrole N, dessec N). They run the same code as the button clicks, without the UI driver.
extern "C" {
// Divisions chosen by the flow command meupick (a file of unit pointers, validated here); the game selection is not used so that clicks in the game cannot change the test.
static std::vector<uintptr_t> meu_test_units() {
    std::vector<uintptr_t> out; FILE *f = fopen("/private/tmp/nf_meu_units", "r"); if (!f) return out;
    char line[64]; int pc = mk::player_country();
    while (fgets(line, sizeof line, f)) { uintptr_t u = (uintptr_t)strtoull(line, nullptr, 16); if (amph::meu_rt::is_division_of(u, pc)) out.push_back(u); }
    fclose(f); return out;
}
__attribute__((visibility("default"))) void mk_amph_test_desdump() {
    mk_log("[amph] desdump: %zu designer view(s), roles by id %zu / by name %zu", amph::designer::g_des.size(), amph::designer::g_tpl_roles_by_id.size(), amph::designer::g_tpl_roles_by_name.size());
    for (const auto &kv : amph::designer::g_des) {
        const amph::designer::DesState &s = kv.second;
        int pri = 0, sec = 0, ci = 0, ct = 0, tip = 0; for (int i = 0; i < 7; i++) { pri += !!s.pri_ico[i]; sec += !!s.sec_ico[i]; ci += !!s.comp_ico[i]; ct += !!s.comp_txt[i]; }
        for (int i = 0; i < 7; i++) tip += (int)amph::designer::g_tip.count(s.comp_ico[i]);
        int cards[3] = {0, 0, 0}, ctxt[3] = {0, 0, 0}, cico[3] = {0, 0, 0}, creg = 0;
        for (int m = 1; m <= 2; m++) for (int i = 0; i < 8; i++) { cards[m] += !!s.w_rpick[m][i]; ctxt[m] += !!s.w_rpick_t[m][i]; cico[m] += !!s.w_rpick_i[m][i]; creg += (int)amph::designer::g_tip.count(s.w_rpick[m][i]); }
        auto openflag = [&](uintptr_t dd) { uint8_t f = 0xff; if (dd) amph::rd(dd + 0x958, &f, 1); return (int)f; };
        mk_log("[amph] desdump: view %llx non_hq=%d cap_yes=%d cap_no=%d cw_text=%d role_btn=%d sec_btn=%d pri_ico=%d sec_ico=%d comp_ico=%d comp_txt=%d dd=%d/%d exp=%d/%d open=%d/%d cards=%d/%d txt=%d/%d ico=%d/%d (cards registered for tooltip %d) tip_sources=%zu (comp icons registered %d)",
            (unsigned long long)kv.first, !!s.non_hq, !!s.cap_yes, !!s.cap_no, !!s.w_cw_text, !!s.w_role_btn, !!s.w_sec_btn, pri, sec, ci, ct,
            !!s.dd[1], !!s.dd[2], !!s.w_exp[1], !!s.w_exp[2], openflag(s.dd[1]), openflag(s.dd[2]), cards[1], cards[2], ctxt[1], ctxt[2], cico[1], cico[2], creg, amph::designer::g_tip.size(), tip);
        mk_log("[amph] desdump: view %llx template '%s' id %llx owner %d hq=%d tech=%d cw=%.0f/%d embark=%d amphib=%d primary=%s secondary=%s",
            (unsigned long long)kv.first, s.tpl_name.c_str(), (unsigned long long)s.tpl_id, s.owner_tag, (int)s.is_hq, s.tech_level, s.eval.total_combat_width, s.eval.width_cap, (int)s.eval.embarkable_assault, (int)s.eval.amphibious_capable,
            amph::meu::role_key(s.roles.primary), amph::meu::role_key(s.roles.secondary));
    }
}
// Builds each tooltip text exactly as the hook does (no mouse needed): logs title and body for every registered widget name of the first designer view.
__attribute__((visibility("default"))) void mk_amph_test_destips() {
    for (const auto &kv : amph::designer::g_des) {
        const amph::designer::DesState &s = kv.second;
        std::vector<std::pair<const char *, uintptr_t>> ws = {{"cap_yes", s.cap_yes}, {"cap_no", s.cap_no}, {"cw_text", s.w_cw_text}, {"role_btn", s.w_role_btn}, {"sec_btn", s.w_sec_btn}};
        for (int i = 0; i < 7; i++) ws.push_back({"comp_ico", s.comp_ico[i]});
        for (int m = 1; m <= 2; m++) for (int i = 0; i < 8; i++) ws.push_back({m == 1 ? "rpick" : "spick", s.w_rpick[m][i]});
        for (const auto &w : ws) {
            if (!w.second) continue;
            alignas(16) uint8_t obj[0x60]; memset(obj, 0, sizeof obj);
            std::string *t0 = new (obj) std::string(); std::string *t1 = new (obj + 0x18) std::string();
            bool ok = amph::designer::des_handle_tooltip(kv.first, w.second, (uintptr_t)obj);
            mk_log("[amph] destips: %s name='%s' handled=%d title='%s' body='%s'", w.first, amph::designer::des_widget_name(w.second).c_str(), (int)ok, t0->c_str(), t1->c_str());
            t0->~basic_string(); t1->~basic_string();
        }
    }
}
// Phase 4: the template, id and roles of the selected divisions (select them first, e.g. with the flow command "sel N" or on the map).
__attribute__((visibility("default"))) void mk_amph_test_unitroles() {
    std::vector<uintptr_t> units = meu_test_units();
    mk_log("[amph] unitroles: %zu selected object(s)", units.size());
    for (uintptr_t u : units) {
        uint64_t id = amph::designer::unit_template_id(u);
        amph::designer::RolePair rp = amph::designer::get_template_roles(id, 0, "");
        uintptr_t p = 0; uint64_t w = 0; std::string name = "?";
        if (id && amph::rd(u + 0x3b0, &p, 8) && amph::ptr_like(p) && amph::rd(p + 0x8, &w, 8)) { uintptr_t obj = ((uintptr_t (*)(const void *))(0x10280ef30ULL + mk_slide()))(&w); if (amph::ptr_like(obj)) name = amph::read_std_string(obj + 0x18 + 0x8); }
        mk_log("[amph] unitroles: unit %llx template '%s' id %llx primary=%s secondary=%s", (unsigned long long)u, name.c_str(), (unsigned long long)id, amph::meu::role_key(rp.primary), amph::meu::role_key(rp.secondary));
    }
}
// Phase 4 lab entry points (flow commands meuroles, meuform, meulist, meudetach, meudisband). They log the same text the console commands print.
static void meu_say(const std::string &t) { size_t p = 0; while (p < t.size()) { size_t e = t.find('\n', p); if (e == std::string::npos) e = t.size(); if (e > p) mk_log("[amph] meu-test: %s", t.substr(p, e - p).c_str()); p = e + 1; } }
// Gives the templates of the selected divisions roles IN MEMORY ONLY (nothing is saved): unit i gets the required roles of the recipe in turn (primary), the next one as secondary.
__attribute__((visibility("default"))) void mk_amph_test_meuroles(const char *recipe) {
    std::vector<uintptr_t> units = meu_test_units();
    const amph::meu::Recipe *rec = amph::meu::find_recipe(amph::meu_cfg(), recipe && *recipe ? recipe : "DEFAULT");
    if (!rec || rec->required.empty()) { meu_say("no recipe"); return; }
    std::vector<amph::meu::Role> rr = rec->required; for (auto r : rec->optional) rr.push_back(r);
    size_t i = 0;
    for (uintptr_t u : units) {
        uint64_t id = amph::designer::unit_template_id(u); if (!id) continue;
        amph::designer::RolePair rp{rr[i % rr.size()], rr[(i + 1) % rr.size()]};
        amph::designer::set_template_roles(id, 0, "", rp);
        mk_log("[amph] meu-test: template id %llx of division %llx gets primary=%s secondary=%s (memory only)", (unsigned long long)id, (unsigned long long)u, amph::meu::role_key(rp.primary), amph::meu::role_key(rp.secondary));
        i++;
    }
}
__attribute__((visibility("default"))) void mk_amph_test_meuform(const char *recipe) { std::vector<uintptr_t> sel = meu_test_units(); meu_say(amph::meu_rt::form(recipe ? recipe : "", sel)); }
// Reloads the registry from the sidecar file (what happens at a game load) and lists it.
__attribute__((visibility("default"))) void mk_amph_test_meureload() { amph_meu_groups_load(); meu_say(amph::meu_rt::list_text()); }
// Army header button (meu_armyui.inc): list the badges, and click the button of the badge whose army contains one of the picked divisions (meupick), like a mouse click would.
__attribute__((visibility("default"))) void mk_amph_test_badgelist() {
    mk_log("[amph] badgelist: %zu army badge(s) recorded", amph::armyui::g_badges.size());
    int n = 0;
    for (auto &kv : amph::armyui::g_badges) {
        if (n++ >= 12) break;
        uintptr_t g = amph::armyui::find_army(kv.first, &kv.second);
        std::string nm = g ? ((std::string *)(g + 0x160))->c_str() : "";
        mk_log("[amph] badgelist: badge %llx button=%d label=%d shown=%d army=%llx '%s' divisions=%zu army-offset=0x%x text='%s'", (unsigned long long)kv.first, !!kv.second.btn, !!kv.second.txt, kv.second.shown, (unsigned long long)g, nm.c_str(), g ? amph::armyui::army_divisions(g).size() : 0, kv.second.off, kv.second.label.c_str());
    }
}
__attribute__((visibility("default"))) void mk_amph_test_badgeclick() {
    std::vector<uintptr_t> picked = meu_test_units();
    for (auto &kv : amph::armyui::g_badges) {
        uintptr_t g = amph::armyui::find_army(kv.first, &kv.second); if (!g) continue;
        bool has = false; for (uintptr_t u : amph::armyui::army_divisions(g)) for (uintptr_t p : picked) if (u == p) has = true;
        if (!has) continue;
        mk_log("[amph] badgeclick: clicking the button of badge %llx (army %llx)", (unsigned long long)kv.first, (unsigned long long)g);
        amph::armyui::on_click(kv.first); return;
    }
    mk_log("[amph] badgeclick: no badge shows an army with a picked division");
}
__attribute__((visibility("default"))) void mk_amph_test_meulist() { meu_say(amph::meu_rt::list_text()); }
__attribute__((visibility("default"))) void mk_amph_test_meudetach() { std::vector<uintptr_t> sel = meu_test_units(); if (sel.size() > 1) sel.resize(1); /* only the first picked division */ meu_say(amph::meu_rt::detach(sel)); }
__attribute__((visibility("default"))) void mk_amph_test_meudisband(int id) { meu_say(amph::meu_rt::disband((uint64_t)id)); }
__attribute__((visibility("default"))) void mk_amph_test_desrefresh() {
    std::vector<uintptr_t> views; for (const auto &kv : amph::designer::g_des) views.push_back(kv.first);
    for (uintptr_t v : views) { amph::designer::des_refresh_ui(v); mk_log("[amph] desrefresh: view %llx done", (unsigned long long)v); }
}
// mode 1 = primary picker, 2 = secondary picker; idx 0..7 = NONE, COMMAND, INFANTRY, ARMOR, FIRES, AVIATION, LOGISTICS, RAID
__attribute__((visibility("default"))) void mk_amph_test_desrole(int idx, int mode) {
    std::vector<uintptr_t> views; for (const auto &kv : amph::designer::g_des) views.push_back(kv.first);
    for (uintptr_t v : views) {
        amph::designer::des_refresh_ui(v);   // fills the cards
        amph::designer::des_pick_role(v, idx, mode);
        const auto &s = amph::designer::g_des[v];
        amph::designer::RolePair rp = amph::designer::get_template_roles(0, s.owner_tag, s.tpl_name);
        mk_log("[amph] desrole: view %llx '%s' stored primary=%s secondary=%s (state %s/%s)", (unsigned long long)v, s.tpl_name.c_str(),
            amph::meu::role_key(rp.primary), amph::meu::role_key(rp.secondary), amph::meu::role_key(s.roles.primary), amph::meu::role_key(s.roles.secondary));
    }
}
}  // extern "C"
