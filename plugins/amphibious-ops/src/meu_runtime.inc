// meu_runtime.inc: Grupo MEU Phase 4 runtime, included by amphibious_ops.cc after meu_designer_ui.inc.
// A MeuGroup (meu_group.h) is backed by one native army (COrdersGroup), made and filled with the same engine primitives as the task force army (amph_army_sync):
// create FUN_100af7110, add FUN_100958e30, delete-if-empty FUN_100af2e70, regroup guard FUN_101928060. The registry is saved in amph_meu_groups_<game id>.txt.
// Division -> template -> roles: amph::designer::unit_template_id and the role store (division-designer-panel.md). Notes: docs/amphibious-meu-phase4.md.

namespace amph {
namespace meu_rt {

static meu::GroupRegistry g_reg;
static bool g_loaded = false;

static std::string groups_path() {
    const char *h = getenv("HOME");
    return std::string(h ? h : "/tmp") + "/Documents/Paradox Interactive/Hearts of Iron IV/amph_meu_groups_" + amph_game_id() + ".txt";
}

static void groups_save() {
    std::string p = groups_path(), tmp = p + ".tmp";
    FILE *f = fopen(tmp.c_str(), "w"); if (!f) return;
    std::string s = meu::serialize_groups(g_reg);
    fwrite(s.data(), 1, s.size(), f); fclose(f);
    rename(tmp.c_str(), p.c_str());
}

static uintptr_t template_obj(uint64_t tid) {
    if (!tid) return 0;
    typedef uintptr_t (*fn_t)(const void *);
    return ((fn_t)(0x10280ef30ULL + mk_slide()))(&tid);
}

// Roles unlocked for the player: by landing craft tech level, plus the roles of the country's own doctrine (recipe).
static std::set<meu::Role> unlocked_roles(const meu::Config &cfg, int tech, const std::string &tag) {
    std::set<meu::Role> out;
    for (int r = 1; r < (int)meu::Role::COUNT; r++) if (meu::role_unlocked(cfg, (meu::Role)r, tech, tag)) out.insert((meu::Role)r);
    return out;
}

static bool is_division_of(uintptr_t u, int country) {
    int type = -1, owner = -1;
    if (!ptr_like(u) || !rd(u + 8, &type, 4) || !rd(u + 0x1e0, &owner, 4)) return false;
    return type == 0 && owner == country;
}

static bool can_regroup(uintptr_t u) { return ((char (*)(uintptr_t, int, int))(0x101928060ULL + mk_slide()))(u, 0, 1) != 0; }

static meu::GroupMember member_from_unit(uintptr_t unit, const meu::Config &cfg, int tech) {
    meu::GroupMember m;
    m.unit_key = amph_key_of(unit);
    m.template_id = designer::unit_template_id(unit);
    if (m.template_id) {
        designer::RolePair rp = designer::get_template_roles(m.template_id, 0, "");
        m.primary_role = rp.primary; m.secondary_role = rp.secondary;
        uintptr_t tobj = template_obj(m.template_id);
        if (ptr_like(tobj)) {
            std::vector<meu::TemplateSlot> slots; std::string nm; uint64_t id = 0; int ow = 0; bool hq = false; double cw = 0.0;
            if (designer::read_template_slots(tobj + 0x18, slots, nm, id, ow, hq, cw)) {
                m.name = nm;
                meu::TemplateEval ev = meu::evaluate_template(cfg, slots, tech, designer::g_width_delta_override + (int)designer::mk_amph_width_delta);
                m.combat_width = ev.total_combat_width; m.amphibious_capable = ev.amphibious_capable; m.embarkable_assault = ev.embarkable_assault;
            }
        }
    }
    uint64_t st = rq(unit + 0x138); int64_t w = 0;
    if (ptr_like(st) && rd(st + 0x2a0, &w, 8)) m.transport_weight = (double)w / 100000.0;   // fixed point x100000 (amphibious-engine-notes.md)
    return m;
}

// Forget what no longer exists: members whose division is gone, an army the engine deleted, groups with no member left.
static bool prune() {
    bool changed = false;
    for (auto it = g_reg.groups.begin(); it != g_reg.groups.end();) {
        meu::MeuGroup &g = it->second;
        for (size_t i = 0; i < g.members.size();) {
            uintptr_t mu = amph_resolve(g.members[i].unit_key);
            if (ptr_like(mu) && g.army_group_key && amph_group_ptr(g.army_group_key)) {   // a division the player moved to another army leaves the group (same rule as mk_meu_detach: the group loses cohesion)
                uint64_t cg = rq(mu + 0xc0), ck = ptr_like(cg) ? rq(cg + 8) : 0;
                if (ck && ck != g.army_group_key) {
                    mk_log("[amph] meu: group %llu '%s': division %llx was moved to another army (%llx), removed from the group", (unsigned long long)g.id, g.name.c_str(), (unsigned long long)g.members[i].unit_key, (unsigned long long)ck);
                    meu::detach_member(g_reg, meu_cfg(), g.id, g.members[i].unit_key); changed = true; continue;
                }
            }
            if (!ptr_like(mu)) { mk_log("[amph] meu: group %llu '%s': division %llx is gone, removed", (unsigned long long)g.id, g.name.c_str(), (unsigned long long)g.members[i].unit_key); g.members.erase(g.members.begin() + (long)i); changed = true; }
            else i++;
        }
        if (g.army_group_key && !amph_group_ptr(g.army_group_key)) { g.army_group_key = 0; changed = true; }
        if (g.members.empty()) { mk_log("[amph] meu: group %llu '%s' has no division left, removed", (unsigned long long)g.id, g.name.c_str()); it = g_reg.groups.erase(it); changed = true; }
        else ++it;
    }
    return changed;
}

static std::string role_list(const std::vector<meu::Role> &v) {
    std::string s;
    for (meu::Role r : v) { if (!s.empty()) s += ","; s += meu::role_key(r); }
    return s.empty() ? "-" : s;
}

static std::string describe(const meu::MeuGroup &g) {
    const meu::Config &cfg = meu_cfg();
    meu::RecipeFit fit = meu::evaluate_group_recipe(cfg, g);
    char b[512];
    snprintf(b, sizeof b, "group %llu '%s' recipe %s owner %d, %zu division(s), cohesion %.0f, army key %llx: required filled [%s] missing [%s] optional filled [%s]%s",
        (unsigned long long)g.id, g.name.c_str(), g.recipe_id.c_str(), g.owner_tag, g.members.size(), g.cohesion, (unsigned long long)g.army_group_key,
        role_list(fit.filled_required).c_str(), role_list(fit.missing_required).c_str(), role_list(fit.filled_optional).c_str(), fit.ready ? " READY" : "");
    return b;
}

static std::string list_text() {
    prune();
    if (g_reg.groups.empty()) return "no MEU group";
    std::string out;
    for (const auto &kv : g_reg.groups) {
        out += describe(kv.second) + "\n";
        for (const auto &m : kv.second.members) {
            uintptr_t u = amph_resolve(m.unit_key); uint64_t cg = u ? rq(u + 0xc0) : 0; uint64_t ck = cg ? rq(cg + 8) : 0;   // the army the division is in now
            out += std::string("  [") + (ck && ck == kv.second.army_group_key ? "in the MEU army" : (ck ? "in another army" : "no army")) + "] ";
            out += "division " + std::to_string((unsigned long long)m.unit_key) + " '" + m.name + "' slot " + meu::role_key(m.assigned_slot_role) + " (roles " + meu::role_key(m.primary_role) + "/" + meu::role_key(m.secondary_role) + ") width " + std::to_string((int)m.combat_width) + (m.amphibious_capable ? " amphibious" : " not-amphibious") + "\n";
        }
    }
    return out;
}

// Move divisions into a native army (created from the first division's theatre when `g` is 0). Returns the army; old armies that became empty are deleted.
static uintptr_t move_into_army(uintptr_t g, const std::string &name, const std::vector<uintptr_t> &units, int &moved) {
    uintptr_t sl = mk_slide(); moved = 0; std::vector<uintptr_t> old_groups;
    for (uintptr_t u : units) {
        if (!can_regroup(u)) { mk_log("[amph] meu: division %llx cannot be regrouped (group leader or in an executing naval order), left where it is", (unsigned long long)u); continue; }
        int owner = 0, gtag = 0; rd(u + 0x1e0, &owner, 4);
        if (!g) {
            uint64_t theatre = rq(u + 0x298); if (!ptr_like(theatre)) continue;
            std::string nm = name;
            g = ((uintptr_t (*)(uint64_t, uint64_t, std::string *, uint64_t, uint64_t))(0x100af7110ULL + sl))(theatre, 0, &nm, 0, 0);
            if (!ptr_like(g)) { g = 0; continue; }
            mk_log("[amph] meu: created army '%s' (group %llx, key %llx)", name.c_str(), (unsigned long long)g, (unsigned long long)rq(g + 8));
        }
        rd(g + 0x3c, &gtag, 4); if (gtag != owner) continue;
        uint64_t old = rq(u + 0xc0);
        if (old == g) { moved++; continue; }   // already in this army
        ((void (*)(uint64_t, uint64_t, int, int))(0x100958e30ULL + sl))(g, u, 1, 1);
        moved++;
        if (old && old != g && std::find(old_groups.begin(), old_groups.end(), (uintptr_t)old) == old_groups.end()) old_groups.push_back((uintptr_t)old);
    }
    for (uintptr_t og : old_groups) ((void (*)(uint64_t))(0x100af2e70ULL + sl))(og);   // deletes the old army when it is empty
    if (g && rq(g + 0x5c) == 0) {   // never leave an empty army we created
        int cnt = 0; rd(g + 0x5c, &cnt, 4); uint64_t theatre = rq(g + 0x40);
        if (cnt == 0 && ptr_like(theatre)) { ((void (*)(uint64_t, uint64_t, int))(0x100af2ea0ULL + sl))(theatre, g, 1); g = 0; }
    }
    return g;
}

// Form a MEU group from the given divisions (the selection). Divisions already in a group, of another owner, or whose roles do not fit the recipe are refused with a reason.
static std::string form(const std::string &recipe_arg, const std::vector<uintptr_t> &sel, uintptr_t existing_army = 0) {   // existing_army: the army shown in the clicked header, reused as the MEU army
    prune();
    const meu::Config &cfg = meu_cfg();
    if (!cfg.loaded) return "meu_config is not loaded: " + cfg.last_error;
    int pc = mk::player_country();
    if (pc <= 0) return "no player country";
    std::vector<uintptr_t> units;
    for (uintptr_t u : sel) if (is_division_of(u, pc)) units.push_back(u);
    if (units.empty()) return "select divisions of your country first (the selection has none)";
    std::string tag = designer::country_tag_string(pc);
    // default: the country's own doctrine when it has one, otherwise a custom group (no recipe); the argument can name another recipe or CUSTOM
    std::string recipe = recipe_arg.empty() ? (meu::country_has_doctrine(cfg, tag) ? tag : std::string("CUSTOM")) : recipe_arg;
    if (recipe != "CUSTOM" && !cfg.recipes.count(recipe)) { std::string ids; for (const auto &kv : cfg.recipes) ids += (ids.empty() ? "" : ", ") + kv.first; return "unknown recipe '" + recipe + "'; known: " + ids + ", CUSTOM"; }
    int tech = designer::country_amphib_tech_level(cfg, player_country_obj());
    std::set<meu::Role> unlocked = unlocked_roles(cfg, tech, tag);
    uint64_t gid = meu::create_group(g_reg, cfg, pc, recipe);
    meu::MeuGroup *grp = meu::find_group(g_reg, gid);
    std::vector<uintptr_t> accepted; std::string report;
    for (uintptr_t u : units) {
        meu::GroupMember m = member_from_unit(u, cfg, tech);
        std::string reason;
        bool ok = meu::assign_member(g_reg, cfg, gid, m, &reason, &unlocked);
        char b[300]; snprintf(b, sizeof b, "  division %llx '%s' (roles %s/%s): %s%s\n", (unsigned long long)m.unit_key, m.name.c_str(), meu::role_key(m.primary_role), meu::role_key(m.secondary_role), ok ? "" : "REFUSED: ", reason.c_str());
        report += b;
        if (ok) accepted.push_back(u);
    }
    if (accepted.empty()) { meu::disband_group(g_reg, gid); return "no division can join the group (recipe " + recipe + ", tag " + tag + ", tech level " + std::to_string(tech) + "):\n" + report; }
    int moved = 0;
    uintptr_t army = move_into_army(existing_army, grp->name, accepted, moved);
    if (army && existing_army) ((std::string *)(army + 0x160))->assign(grp->name);   // the army takes the MEU name (the engine keeps its group name as a std::string at +0x160)
    grp->army_group_key = army ? rq(army + 8) : 0;
    groups_save();
    std::string head = describe(*grp);
    head += army ? ("; native army with " + std::to_string(moved) + " division(s)") : "; NO native army (regroup refused or failed)";
    mk_log("[amph] meu: formed %s", head.c_str());
    return head + "\n" + report;
}

static std::string detach(const std::vector<uintptr_t> &sel) {
    prune();
    int pc = mk::player_country(); int n = 0; std::string out;
    for (uintptr_t u : sel) {
        if (!is_division_of(u, pc)) continue;
        meu::MeuGroup *g = meu::find_group_of_unit(g_reg, amph_key_of(u));
        if (!g) continue;
        std::string mname; for (const auto &m : g->members) if (m.unit_key == amph_key_of(u)) mname = m.name;
        uint64_t gid = g->id;
        meu::detach_member(g_reg, meu_cfg(), gid, amph_key_of(u));
        int moved = 0; std::vector<uintptr_t> one{u};
        uintptr_t own = move_into_army(0, "Detached " + (mname.empty() ? std::string("division") : mname), one, moved);
        out += "  division " + std::to_string((unsigned long long)amph_key_of(u)) + " detached from group " + std::to_string((unsigned long long)gid) + (own ? " into its own army" : " (could not be moved to its own army)") + "\n";
        n++;
    }
    prune(); groups_save();
    return n ? std::to_string(n) + " division(s) detached:\n" + out : "none of the selected divisions is in a MEU group";
}

static std::string disband(uint64_t gid) {
    prune();
    meu::MeuGroup *g = meu::find_group(g_reg, gid);
    if (!g) return "no such MEU group";
    std::string nm = g->name; size_t n = g->members.size();
    ships_rt::release_group(gid);
    meu::disband_group(g_reg, gid); groups_save();   // the native army stays as an ordinary army with its divisions
    return "group " + std::to_string((unsigned long long)gid) + " '" + nm + "' disbanded (" + std::to_string(n) + " division(s) stay in their army)";
}

}  // namespace meu_rt
}  // namespace amph

static void amph_meu_groups_load() {
    std::string text; FILE *f = fopen(amph::meu_rt::groups_path().c_str(), "r");
    if (f) { char buf[4096]; size_t n; while ((n = fread(buf, 1, sizeof buf, f)) > 0) text.append(buf, n); fclose(f); }
    amph::meu::deserialize_groups(text, amph::meu_rt::g_reg);
    amph::meu_rt::g_loaded = true;
    if (amph::meu_rt::prune()) amph::meu_rt::groups_save();
    mk_log("[amph] meu groups loaded: %zu group(s)", amph::meu_rt::g_reg.groups.size());
}

MK_COMMAND(meu_form, "mk_meu_form", "mk_meu_form [recipe]: form a MEU group (and its native army) from the selected divisions; recipes: DEFAULT USA ENG BRA SOV CHI (roles are read from their templates).", mk::TakesArgs) {
    std::vector<uintptr_t> sel; amph::selection(sel);
    std::string r = amph::meu_rt::form(args.first(), sel); reply.say("%s", r.c_str());
}
MK_COMMAND(meu_detach, "mk_meu_detach", "Detach the selected divisions from their MEU group (each goes to its own army; the group loses cohesion).", mk::NoArgs) {
    std::vector<uintptr_t> sel; amph::selection(sel);
    std::string r = amph::meu_rt::detach(sel); reply.say("%s", r.c_str());
}
MK_COMMAND(meu_disband, "mk_meu_disband", "mk_meu_disband <group id>: dissolve a MEU group (its divisions stay in their army).", mk::TakesArgs) {
    long id = 0; if (!args.first_int(&id) || id <= 0) { reply.fail("usage: mk_meu_disband <group id> (see mk_meu_list)"); return; }
    std::string r = amph::meu_rt::disband((uint64_t)id); reply.say("%s", r.c_str());
}
MK_COMMAND(meu_list, "mk_meu_list", "List the MEU groups with their members and how well they fit the recipe.", mk::NoArgs) {
    std::string r = amph::meu_rt::list_text(); reply.say("%s", r.c_str());
}
