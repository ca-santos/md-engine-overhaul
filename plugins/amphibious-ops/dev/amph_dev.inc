// amph_dev.inc: DIAGNOSTICS AND LAB ENTRY POINTS of the amphibious-ops plugin. Kept on purpose (owner decision 2026-11-23): new features reuse them. They are exported with C names and are
// driven by the flow injector (dev/inject/amph_flow.cc) and the lab scripts (dev/labs/). Nothing here runs unless a lab calls it. Included at the end of src/amphibious_ops.cc, so it can use every
// static of that file. See dev/README.md.
extern "C" {
// one-shot diagnostic (called from the flow injector): every counter item and mission item of the game, with its task force list and whether it resolves to a bound task force
static void chip_dump_bases() {   // the naval base map icons (vtable 0x1035df0a8) keep their ship rows in a gridbox at icon+0x4e0 -> +0; print what the rows are
    std::vector<uint64_t> a, b; amph::scan_vtables(0x1035df0a8ULL + mk_slide(), 0, a, b, 512); mk_log("[amph] base dump: %zu naval base icons", a.size()); int shown = 0;
    for (uint64_t ic : a) { uint64_t h = 0, grid = 0, arr = 0; int cnt = 0; if (!amph::rd(ic + 0x4e0, &h, 8) || !amph::ptr_like(h) || !amph::rd(h, &grid, 8) || !amph::ptr_like(grid) || !amph::rd(grid + 400, &arr, 8) || !amph::rd(grid + 0x19c, &cnt, 4) || cnt < 1 || cnt > 40 || !amph::ptr_like(arr)) continue;
        for (int i = 0; i < cnt && shown < 24; i++) { uint64_t it = 0, vt = 0; amph::rd(arr + 8 * (uint64_t)i, &it, 8); if (!amph::ptr_like(it) || !amph::rd(it, &vt, 8)) continue; shown++;
            int n30 = 0, n44 = 0; uint64_t p30 = 0, p38 = 0; amph::rd(it + 0x3c, &n30, 4); amph::rd(it + 0x30, &p30, 8); amph::rd(it + 0x44, &n44, 4); amph::rd(it + 0x38, &p38, 8);
            uint64_t c28 = 0, c970 = 0; amph::rd(it + 0x28, &c28, 8); amph::rd(it + 0x970, &c970, 8); bool r28 = amph::ptr_like(c28) && chips_real((uintptr_t)c28), r970 = amph::ptr_like(c970) && chips_real((uintptr_t)c970);
            std::vector<uintptr_t> u1, u2; chip_units_at(p30, n30, u1); chip_units_at(p38, n44, u2);
            mk_log("[amph] base dump: base %llx row %d item %llx vt %llx | +0x30 n %d divisions %zu chips(+0x970) %d | +0x38 n %d divisions %zu chips(+0x28) %d", (unsigned long long)ic, i, (unsigned long long)it, (unsigned long long)(vt - mk_slide()), n30, u1.size(), r970 ? 1 : 0, n44, u2.size(), r28 ? 1 : 0); } }
}
extern "C" __attribute__((visibility("default"))) void mk_amph_chip_dump() {
    chip_dump_bases();
    std::vector<uint64_t> a, b, m; amph::scan_vtables(0x1035e24e0ULL + mk_slide(), 0x1035e0948ULL + mk_slide(), a, b, 4096); m = b;
    mk_log("[amph] chip dump: %zu counter items, %zu mission items, %d bound divisions", a.size(), m.size(), mk_amph_bound_n);
    int bad_empty = 0, shown_bound = 0, hidden_empty = 0;
    for (int pass = 0; pass < 2; pass++) for (uint64_t it : (pass ? m : a)) { uintptr_t item = (uintptr_t)it; int kind = -1, n = 0; uint64_t arr = 0, c = 0; uintptr_t cont = 0;
        if (pass == 0) { amph::rd(item + 0x180, &kind, 4); amph::rd(item + 0x44, &n, 4); amph::rd(item + 0x38, &arr, 8); amph::rd(item + 0x28, &c, 8); } else { amph::rd(item + 0x3c, &n, 4); amph::rd(item + 0x30, &arr, 8); amph::rd(item + 0x970, &c, 8); }
        cont = amph::ptr_like(c) ? (uintptr_t)c : 0; bool real = cont && chips_real(cont); if (pass == 0 && kind == 0) continue;   // plain army counters are not interesting
        std::vector<uintptr_t> u; chip_units_at(arr, n, u);
        uint8_t fb = 0, ft = 0, fi = 0, fs = 0, fo = 0;
        if (real) {
            uintptr_t w;
            if ((w = amph::find_in(cont, 0x88, "mk_amph_b1"))) amph::rd(w + 0x65, &fb, 1);
            if ((w = amph::find_in(cont, 0x98, "mk_amph_t1"))) amph::rd(w + 0x65, &ft, 1);
            if ((w = amph::find_in(cont, 0xa8, "mk_amph_ic"))) amph::rd(w + 0x65, &fi, 1);
            if ((w = amph::find_in(cont, 0xa8, "mk_amph_bs"))) amph::rd(w + 0x65, &fs, 1);
            if ((w = amph::find_in(cont, 0xa8, "mk_amph_bo"))) amph::rd(w + 0x65, &fo, 1);
        }
        bool any_vis = real && (((fb | ft | fi | fs | fo) & 0x08) != 0 || ((fb & 0x10) == 0) || ((ft & 0x10) == 0) || ((fi & 0x10) == 0) || ((fs & 0x10) == 0) || ((fo & 0x10) == 0));
        if (real && u.empty()) { if (any_vis) bad_empty++; else hidden_empty++; }
        if (real && !u.empty() && any_vis) shown_bound++;
        if (!u.empty() || any_vis || n > 0) mk_log("[amph] chip dump: %s %llx kind %d n %d chips %d divisions %zu flags(b,t,i,s,o)=%02x,%02x,%02x,%02x,%02x", pass ? "MISSION" : "counter", (unsigned long long)item, kind, n, real ? 1 : 0, u.size(), fb, ft, fi, fs, fo); }
    mk_log("[amph] chip dump summary: hidden_empty=%d bad_empty=%d shown_bound=%d", hidden_empty, bad_empty, shown_bound);
}
// diagnostic (flow command "tiptest"): call the tooltip handler of every chip-carrying item that has embarked divisions, through the item's own vtable slot 20 (+0xa0), with the chip as hovered widget, and print the text
extern "C" __attribute__((visibility("default"))) void mk_amph_chip_tiptest() {
    int done = 0;
    for (int pass = 0; pass < 2; pass++) { const std::set<uintptr_t> &set = pass ? g_mis_items : g_chip_items;
        for (uintptr_t item : set) { std::vector<uintptr_t> u; uintptr_t cont = 0;
            if (pass) { uint64_t c = 0; if (amph::rd(item + 0x970, &c, 8) && amph::ptr_like(c)) cont = (uintptr_t)c; chip_units_mis(item, u); } else { cont = chip_cont(item); chip_units(item, u); }
            if (!cont || u.empty()) continue; uintptr_t b1 = amph::find_in(cont, 0x88, "mk_amph_b1"); uint64_t vt = 0, fn = 0; if (!b1 || !amph::rd(item, &vt, 8) || !amph::rd(vt + 0xa0, &fn, 8) || !fn) continue;
            { uintptr_t bg = amph::find_in(cont, 0x88, "count_bg"); int ob = -1, oc = -1; for (int o = 0x60; o < 0x300; o += 8) { uint64_t v = 0; if (b1 && ob < 0 && amph::rd(b1 + o, &v, 8) && v == item + 0x18) ob = o; v = 0; if (bg && oc < 0 && amph::rd(bg + o, &v, 8) && v == item + 0x18) oc = o; }
              mk_log("[amph] tiptest: tooltip owner (item+0x18) found in chip at +0x%x, in count_bg at +0x%x (-1 = not found)", ob, oc); }
            std::string tip; ((uintptr_t (*)(uintptr_t, uintptr_t, uintptr_t))fn)(item, b1, (uintptr_t)&tip); done++;
            for (char &ch : tip) if (ch == '\n') ch = '|';
            mk_log("[amph] tiptest: %s item %llx chip %llx divisions %zu label '%s' tooltip: %s", pass ? "mission" : "counter", (unsigned long long)item, (unsigned long long)b1, u.size(), chip_label(u).c_str(), tip.c_str()); } }
    { std::string y = chip_loc("MK_AMPH_Y"), e = chip_loc("MK_AMPH_E"), g = chip_loc("MK_AMPH_TT_PICK"); char h[200]; int m = 0; for (unsigned char c : y) m += snprintf(h + m, sizeof h - m, "%02x ", c); m += snprintf(h + m, sizeof h - m, "| "); for (unsigned char c : e) m += snprintf(h + m, sizeof h - m, "%02x ", c);
      mk_log("[amph] tiptest: loc MK_AMPH_Y/E bytes: %s (len %zu/%zu); MK_AMPH_TT_PICK len %zu", h, y.size(), e.size(), g.size()); }
    mk_log("[amph] tiptest: %d item(s) tested", done);
}
// diagnostic (flow command "dimdiag"): what the widgets of a dimmed naval counter and of an eligible army counter look like in memory (vtable, slot +0xf8 target, float fields in (0,1))
static void dim_diag_widget(const char *tag, const char *name, uintptr_t w) {
    if (!amph::ptr_like(w)) { mk_log("[amph] dimdiag %s %s: none", tag, name); return; } uint64_t vt = 0, f = 0; amph::rd(w, &vt, 8); amph::rd(vt + 0xf8, &f, 8); std::string fl;
    for (int o = 0x60; o < 0x300; o += 4) { uint32_t u = 0; amph::rd(w + o, &u, 4); float x; memcpy(&x, &u, 4); if (x > 0.001f && x < 0.999f && fl.size() < 220) { char b[32]; snprintf(b, sizeof b, " +0x%x=%.3f", o, x); fl += b; } }
    mk_log("[amph] dimdiag %s %s: widget %llx vt %llx slot0xf8 -> %llx floats:%s", tag, name, (unsigned long long)w, (unsigned long long)(vt - mk_slide()), (unsigned long long)(f - mk_slide()), fl.c_str());
}
extern "C" __attribute__((visibility("default"))) void mk_amph_dim_diag() {
    int doneA = 0, doneN = 0, total = 0, armyItems = 0; uintptr_t ivt = 0x1035e24e0ULL + mk_slide(), mvt = 0x1035e0948ULL + mk_slide();
    for (uintptr_t item : g_all_items) { uint64_t v = 0; if (!amph::rd(item, &v, 8) || (v != ivt && v != mvt)) continue; bool mission = v == mvt; int k = mission ? 1 : -1; if (!mission) amph::rd(item + 0x180, &k, 4); int cn = 0; amph::rd(item + (mission ? 0x3c : 0x44), &cn, 4); if (cn < 1) continue; total++;
        uintptr_t cont = dim_container(item, mission); if (!cont) continue; bool elig = item_eligible(item, mission); bool army = (!mission && k == 0); if (army) armyItems++;
        if (army && elig && !doneA) { doneA = 1; const char *tag = "ELIGIBLE-ARMY"; dim_diag_widget(tag, "window", cont); dim_diag_widget(tag, "count_bg(btn)", amph::find_in(cont, 0x88, "count_bg")); dim_diag_widget(tag, "type(icon)", amph::find_in(cont, 0xa8, "type")); dim_diag_widget(tag, "flag(icon)", amph::find_in(cont, 0xa8, "flag")); dim_diag_widget(tag, "counter_overlay(icon)", amph::find_in(cont, 0xa8, "counter_overlay")); dim_diag_widget(tag, "count_txt(text)", amph::find_in(cont, 0x98, "count_txt")); dim_diag_widget(tag, "count_selected(icon)", amph::find_in(cont, 0xa8, "count_selected")); }
        if (!army && !elig && !doneN) { doneN = 1; const char *tag = mission ? "DIMMED-MISSION" : "DIMMED-NAVY"; dim_diag_widget(tag, "window", cont); dim_diag_widget(tag, "count_bg(btn)", amph::find_in(cont, 0x88, "count_bg")); dim_diag_widget(tag, "group_marker(icon)", amph::find_in(cont, 0xa8, "group_marker")); } }
    mk_log("[amph] dimdiag: %d items with units (%d army), eligible-army diag %d, dimmed-naval diag %d, mode %s", total, armyItems, doneA, doneN, g_mode_tf ? "on" : "OFF");
}
// lab / test entry points (flow injector): simulate a lift loss of `pct` percent on the task force of the first bound row; make the first bound row's task force vanish; show a toast
__attribute__((visibility("default"))) void mk_amph_test_liftloss(int pct) { if (mk_amph_bound_n < 1) return; uintptr_t tf = amph_resolve(mk_amph_bound[0][4]); if (!tf) return; double cap = amph::tf_capacity(tf); std::lock_guard<std::mutex> g(g_loss_mu); g_losses.push_back({mk_amph_bound[0][4], cap, cap * (100 - pct) / 100.0}); }
__attribute__((visibility("default"))) void mk_amph_test_gone() { if (mk_amph_bound_n < 1) return; uint64_t k = mk_amph_bound[0][4]; for (int i = 0; i < mk_amph_bound_n; i++) if (mk_amph_bound[i][4] == k) mk_amph_bound[i][4] = 0x7fff00001234ULL; }   // an unresolvable key
// lab: what a load does to the plugin without a real load: write the snapshot, forget the table (as the load hook does) and let the idle poll rebind from the file
__attribute__((visibility("default"))) void mk_amph_test_reload() { amph_sidecar_write(); mk_amph_bound_n = 0; g_amph_rebound = false; g_amph_pending_loaded = false; g_amph_pending.clear(); mk_log("[amph] test reload: table cleared, the poll must rebind from the snapshot"); }
__attribute__((visibility("default"))) void mk_amph_test_orphan() {   // lab: forget the table (the transfers stay) and select the task force and its divisions, as a player would to repair
    if (mk_amph_bound_n < 1) return; uintptr_t tf = amph_resolve(mk_amph_bound[0][4]); std::vector<uintptr_t> us; for (int i = 0; i < mk_amph_bound_n; i++) us.push_back((uintptr_t)mk_amph_bound[i][1]); mk_amph_bound_n = 0;
    uint64_t g = 0; if (!amph::rd(0x10372be88ULL + mk_slide(), &g, 8) || !amph::ptr_like(g)) return; uintptr_t sl = mk_slide(); ((void (*)(uint64_t))(uintptr_t)(0x1006bd0e0ULL + sl))(g); (void)tf;
    bool first = true; for (uintptr_t u : us) { ((void (*)(uint64_t, uint64_t, int, char))(uintptr_t)(0x1006bce50ULL + sl))(g, u, 0, first ? 0 : 1); first = false; } mk_log("[amph] test orphan: table cleared, task force and %zu division(s) selected", us.size()); }
__attribute__((visibility("default"))) void mk_amph_test_notify() { amph_notify_text("Test message from the amphibious plugin."); }
__attribute__((visibility("default"))) void mk_amph_test_snapshot() { amph_sidecar_write(); mk_log("[amph] snapshot written for hour %ld: %s", (long)mk::hours(), amph_sidecar_path().c_str()); }
__attribute__((visibility("default"))) void mk_amph_rows_dump() { for (int i = 0; i < mk_amph_bound_n; i++) mk_log("[amph] row %d: unit %llx (key %llx) fleet %llx (key %llx) cap %.2f hold %.1f", i, (unsigned long long)mk_amph_bound[i][1], (unsigned long long)mk_amph_bound[i][6], (unsigned long long)mk_amph_bound[i][2], (unsigned long long)mk_amph_bound[i][4], (double)mk_amph_bound[i][5] / 100000.0, (double)(int64_t)mk_amph_bound[i][3] / 100000.0); mk_log("[amph] game id '%s', hour %ld", amph_game_id().c_str(), (long)mk::hours()); }
__attribute__((visibility("default"))) void mk_amph_test_pickclick(int province_id) {   // lab: the right click of the planner on a province (FUN_1025c7ff0 = destination semantics)
    uintptr_t T = amph_tool(); uint64_t pv = amph_province(province_id); if (!T || !amph::ptr_like(pv)) { mk_log("[amph] pickclick: no tool or province"); return; } ((void (*)(uint64_t, uint64_t))(0x1025c7ff0ULL + mk_slide()))(T, pv); mk_log("[amph] pickclick: right click sent on %d", province_id); }
__attribute__((visibility("default"))) void mk_amph_test_pickdump() {
    uintptr_t T = amph_tool(); if (!T) { mk_log("[amph] pickdump: no tool"); return; } uint64_t order = amph::rq(T + 0x218); int nt = 0, src = 0; if (amph::ptr_like(order)) { amph::rd(order + 0x7c, &nt, 4); amph::rd(order + 0xb8, &src, 4); }
    mk_log("[amph] pickdump: state %d, tool mode %llu, army %llx (picker group %llx), edited order %llx (source %d, targets %d), hover %llx, mapmode %d, active %d", g_pick.st, (unsigned long long)amph::rq(T + 0x90), (unsigned long long)amph::rq(T + 0x80), (unsigned long long)g_pick_group, (unsigned long long)order, src, nt, (unsigned long long)amph::rq(T + 0x258), mk_amph_get_mapmode(), (int)g_pick_active); }
__attribute__((visibility("default"))) void mk_amph_test_seaprobe() {   // lab: sea province next to the port of the first bound task force and a coastal land province next to it (foreign owner preferred); results in mk_amph_lab_S / mk_amph_lab_L
    mk_amph_lab_S = mk_amph_lab_L = 0; if (mk_amph_bound_n < 1) return; uintptr_t tf = amph_resolve(mk_amph_bound[0][4]); uintptr_t u = (uintptr_t)mk_amph_bound[0][1]; if (!tf) return; uint64_t p0 = amph::rq(tf + 0x1f0); std::vector<int> adj; amph_prov_adjacent(p0, adj); int bestS = 0, bestL = 0, bestScore = -1;
    for (int sid : adj) { uint64_t sp = amph_province(sid); if (!amph::ptr_like(sp) || amph::is_land(sp)) continue; std::vector<int> a2; amph_prov_adjacent(sp, a2);
        for (int lid : a2) { uint64_t lp = amph_province(lid); if (!amph::ptr_like(lp) || !amph::is_land(lp)) continue; int ow = 0; amph::rd(lp + 0x188, &ow, 4); bool host = amph_hostile_province(u, lp); int score = (host ? 4 : 0) + (ow > 0 && ow != mk::player_country() ? 2 : 0) + (lid != amph::pid_of(p0) ? 1 : 0);
            mk_log("[amph] seaprobe: sea %d land %d owner %d hostile %d score %d", sid, lid, ow, (int)host, score); if (score > bestScore) { bestScore = score; bestS = sid; bestL = lid; } } }
    mk_amph_lab_S = bestS; mk_amph_lab_L = bestL; mk_log("[amph] seaprobe: chosen sea %d land %d (port province %d)", bestS, bestL, amph::pid_of(p0)); }
__attribute__((visibility("default"))) void mk_amph_test_war() {   // lab: global flag read by the submod on_daily hook (declares war on the player's neighbours); same mechanism as the missile handshake
    uintptr_t sl = mk_slide(), gs = amph::rq(0x10372bf00ULL + sl), store = amph::ptr_like(gs) ? amph::rq(gs + 0x220) : 0; static const char *F = "mk_amph_lab_war"; struct { const char *p; size_t n; } sv = {F, strlen(F)};
    if (!amph::ptr_like(store)) return; int id = ((int (*)(void *))(0x102c02480ULL + sl))(&sv); if (!id) { mk_log("[amph] lab war: the game does not know the flag token (submod not loaded?)"); return; }
    ((void (*)(uintptr_t, int, int, int))(0x1006b7a90ULL + sl))(store, id, 1, 3); mk_log("[amph] lab war: flag %s (id %d) set", F, id); }
__attribute__((visibility("default"))) void mk_amph_test_tfpos() { for (int i = 0; i < mk_amph_bound_n; i++) { uintptr_t tf = amph_resolve(mk_amph_bound[i][4]); mk_log("[amph] tfpos: row %d unit prov %d tf prov %d (tf %llx)", i, amph::pid_of(amph::rq((uintptr_t)mk_amph_bound[i][1] + 0x1f0)), tf ? amph::pid_of(amph::rq(tf + 0x1f0)) : -1, (unsigned long long)tf); }
    for (const LandJob &j : g_land_jobs) mk_log("[amph] tfpos: landing job unit key %llx P %d L %d ready %ld converted %d now %ld", (unsigned long long)j.ukey, j.P, j.L, j.ready_hour, (int)j.conv, (long)mk::hours()); }
__attribute__((visibility("default"))) void mk_amph_test_meueval() {
    uintptr_t c = amph::player_country_obj(); if (!c) { mk_log("[amph] meueval: no player country"); return; }
    const auto &cfg = amph::meu_cfg();
    int tech = amph::designer::country_amphib_tech_level(cfg, c);
    std::vector<amph::designer::TemplateSnapshot> snaps;
    amph::designer::collect_country_templates(cfg, c, snaps);
    mk_log("[amph] meueval: tech_level=%d templates=%zu", tech, snaps.size());
    for (const auto &ts : snaps) {
        std::string elig, off;
        for (const auto &kv : ts.eval.verdicts) if (kv.second.eligible) { if (!elig.empty()) elig += ","; elig += amph::meu::role_key(kv.first); }
        for (const auto &b : ts.eval.offending_battalions) { if (!off.empty()) off += ","; off += b; }
        mk_log("[amph] meueval: '%s' id=%llx cw=%.0f/%d embark=%d amphib=%d off=[%s] elig=[%s]",
            ts.name.c_str(), (unsigned long long)ts.tpl_id, ts.eval.total_combat_width, ts.eval.width_cap,
            (int)ts.eval.embarkable_assault, (int)ts.eval.amphibious_capable, off.c_str(), elig.c_str());
    }
}
}  // extern "C"
