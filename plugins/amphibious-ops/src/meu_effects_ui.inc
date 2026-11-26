// meu_effects_ui.inc: localised text of the Expeditionary Unit effects (buffs / debuffs), included by amphibious_ops.cc before meu_designer_ui.inc.
// role_effects_text(role): what a role gives or costs (Division Designer tooltips). group_effects_text(group, support hulls): what a formed unit gets right now, with the sources (unit tooltips).
// Every text comes from localisation keys (MK_EFF_*); stats that the game layer does not apply yet are marked "(not active yet)" so a tooltip never promises more than the game does.

namespace amph {
namespace effui {

struct Col { std::string Y, E, R, G, g; };
static Col cols() { return Col{chip_loc("MK_AMPH_Y"), chip_loc("MK_AMPH_E"), chip_loc("MK_AMPH_R"), chip_loc("MK_AMPH_G"), chip_loc("MK_AMPH_GRAY")}; }
static std::string loc(const char *key, const std::string &fb) { std::string s = chip_loc(key); return s.empty() ? fb : s; }
static std::string stat_name(const std::string &stat) { std::string k = "MK_EFF_" + stat; return loc(k.c_str(), stat); }
static std::string role_name(meu::Role r) { return loc(meu::role_loc_key(r), meu::role_key(r)); }

static std::string source_name(const std::string &source) {
    size_t c = source.find(':'); std::string kind = source.substr(0, c), rest = c == std::string::npos ? "" : source.substr(c + 1);
    if (kind == "role" || kind == "missing") {
        meu::Role r = meu::parse_role(rest);
        return kind == "role" ? role_name(r) : loc("MK_EFF_MISSING_SHORT", "Missing") + ": " + role_name(r);
    }
    std::string k = "MK_EFF_SRC_" + rest; return loc(k.c_str(), rest);
}

static std::string effect_line(const meu::EffectsCfg &E, const Col &k, const std::string &stat, double v) {
    bool benefit = meu::effect_is_benefit(E, stat, v);
    std::string o = "  " + (benefit ? k.G : k.R) + meu::format_effect(E, stat, v) + k.E + " " + stat_name(stat);
    auto it = E.stats.find(stat);
    if (it != E.stats.end() && !it->second.implemented) o += " " + k.g + loc("MK_EFF_INACTIVE", "(not active yet)") + k.E;
    return o + "\n";
}

static std::string role_effects_text(meu::Role r) {
    const meu::Config &cfg = meu_cfg(); if (!cfg.loaded) return "";
    auto it = cfg.effects.roles.find(r); if (it == cfg.effects.roles.end()) return "";
    const meu::EffectsCfg &E = cfg.effects; Col k = cols();
    std::string o = k.Y + loc("MK_EFF_HEADER", "Effects on the Expeditionary Unit") + k.E + "\n";
    for (const auto &st : E.stat_order) { auto e = it->second.present.find(st); if (e != it->second.present.end()) o += effect_line(E, k, st, e->second); }
    if (!it->second.missing.empty()) {
        o += k.g + loc("MK_EFF_MISSING", "If the doctrine requires this role and nobody fills it:") + k.E + "\n";
        for (const auto &st : E.stat_order) { auto e = it->second.missing.find(st); if (e != it->second.missing.end()) o += effect_line(E, k, st, e->second); }
    }
    o += k.g + loc("MK_EFF_NOTE", "Benefits scale with the unit's cohesion and are halved while the doctrine is incomplete. Divisions under 50% strength do not count.") + k.E;
    return o;
}

static std::string group_effects_text(const meu::MeuGroup &g, const std::vector<std::string> &support_hulls) {
    const meu::Config &cfg = meu_cfg(); if (!cfg.loaded) return "";
    const meu::EffectsCfg &E = cfg.effects; Col k = cols();
    meu::GroupEffects fx = meu::compute_group_effects(cfg, g, support_hulls);
    char b[96];
    std::string o = k.Y + loc("MK_EFF_GROUP_HEADER", "Expeditionary Unit effects") + k.E + "\n";
    double scale = fx.cohesion_scale * fx.recipe_scale;
    if (scale < 0.999) { snprintf(b, sizeof b, "%.0f%%", scale * 100.0); o += "  " + k.g + loc("MK_EFF_SCALE", "Benefits applied at") + " " + b + " (" + loc("MK_MEU_TT_COHESION", "Cohesion") + " " + std::to_string((int)(g.cohesion + 0.5)) + "%" + (fx.recipe_scale < 1.0 ? ", " + loc("MK_MEU_TT_NOT_READY", "Missing roles") : std::string()) + ")" + k.E + "\n"; }
    bool any = false;
    for (const auto &st : E.stat_order) { auto t = fx.total.find(st); if (t != fx.total.end() && std::fabs(t->second) > 1e-9) { o += effect_line(E, k, st, t->second); any = true; } }
    if (!any) o += "  " + k.g + loc("MK_EFF_NONE", "No effect yet.") + k.E + "\n";
    // sources: one compact line each
    std::vector<std::string> order; std::map<std::string, std::string> per;
    for (const auto &l : fx.lines) { if (!per.count(l.source)) order.push_back(l.source); per[l.source] += (per[l.source].empty() ? "" : ", ") + std::string(l.benefit ? k.G : k.R) + meu::format_effect(E, l.stat, l.value) + k.E + " " + stat_name(l.stat); }
    if (!order.empty()) { o += k.g + loc("MK_EFF_SOURCES", "Sources:") + k.E + "\n"; for (const auto &s : order) o += "  " + k.Y + source_name(s) + k.E + ": " + per[s] + "\n"; }
    return o;
}

// Localised summary of a formed unit (popup after forming, army tooltips): name, doctrine, divisions, cohesion, roles filled / missing.
static std::string role_names(const std::vector<meu::Role> &v) { std::string s; for (meu::Role r : v) { if (!s.empty()) s += ", "; s += role_name(r); } return s; }
static std::string group_summary_text(const meu::MeuGroup &g) {
    const meu::Config &cfg = meu_cfg(); Col k = cols();
    meu::RecipeFit fit = meu::evaluate_group_recipe(cfg, g);
    std::string o = k.Y + g.name + k.E + "\n";
    o += "  " + loc("MK_MEU_SUM_RECIPE", "Doctrine") + ": " + k.Y + g.recipe_id + k.E + " | " + loc("MK_MEU_TT_DIV_COUNT", "division(s)") + ": " + k.Y + std::to_string(g.members.size()) + k.E + " | " + loc("MK_MEU_TT_COHESION", "Cohesion") + " " + k.Y + std::to_string((int)(g.cohesion + 0.5)) + "%" + k.E;
    if (fit.recipe_found) o += " | " + (fit.ready ? k.G + loc("MK_MEU_TT_READY", "Ready") : k.R + loc("MK_MEU_TT_NOT_READY", "Missing roles")) + k.E;
    o += "\n";
    if (!fit.filled_required.empty()) o += "  " + loc("MK_MEU_SUM_REQ", "Required roles filled") + ": " + k.G + role_names(fit.filled_required) + k.E + "\n";
    if (!fit.missing_required.empty()) o += "  " + loc("MK_MEU_SUM_MISSING", "Required roles missing") + ": " + k.R + role_names(fit.missing_required) + k.E + "\n";
    if (!fit.filled_optional.empty()) o += "  " + loc("MK_MEU_SUM_OPT", "Optional roles filled") + ": " + k.Y + role_names(fit.filled_optional) + k.E + "\n";
    return o;
}

}  // namespace effui
}  // namespace amph
