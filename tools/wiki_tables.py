#!/usr/bin/env python3
"""Prints markdown tables for the player wiki from plugins/amphibious-ops/data/meu_config.json and the submod localisation.
Usage: python3 tools/wiki_tables.py [--lang en|pt] [--loc <localisation dir>] [--section roles|unlocks|ships|effects|support|recipes|all]
The numbers come from the data file only; names come from the .yml files of the language (fallback: the key)."""
import argparse, json, os, re, sys
HERE = os.path.dirname(os.path.abspath(__file__))
CFG = os.path.join(HERE, "..", "plugins", "amphibious-ops", "data", "meu_config.json")
DEFAULT_LOC = "/Volumes/Secundario/Games/steamapps/common/Hearts of Iron IV - Native MD/hoi4-new-features/md-expansion/localisation"
BASE_LOC = "/Volumes/Secundario/Games/steamapps/workshop/content/394360/2777392649/localisation"   # Millennium Dawn names (modules, techs); the submod overrides them
LANGDIR = {"en": "english", "pt": "braz_por"}
H = {"en": dict(role="Role", tech="Landing craft tech level", cap="Assault width limit", roles="Unlocks", module="Battery module", troops="Troops", air="Aviation", heavy="Armor / Heavy",
                well="Well deck", flight="Flight deck", yes="yes", no="no", stat="Stat", present="While present", missing="If required and missing", ship="Support ship",
                per="Per ship", maxs="Max ships", recipe="Doctrine", required="Required roles", optional="Optional roles", inactive="(not active yet)", effects="Effects", tier="Each tier above 1 adds"),
     "pt": dict(role="Papel", tech="Nível da tecnologia de barcaça", cap="Limite de largura de assalto", roles="Libera", module="Módulo do slot Battery", troops="Tropas", air="Aviação", heavy="Blindados / Pesado",
                well="Doca alagável", flight="Convés de voo", yes="sim", no="não", stat="Atributo", present="Enquanto presente", missing="Se exigido e ausente", ship="Navio de apoio",
                per="Por navio", maxs="Máx. de navios", recipe="Doutrina", required="Papéis exigidos", optional="Papéis opcionais", inactive="(ainda não ativo)", effects="Efeitos", tier="Cada tier acima de 1 soma")}

def load_loc(locdir, lang):
    out = {}
    d = os.path.join(locdir, LANGDIR[lang])
    if os.path.isdir(d):
        for f in sorted(os.listdir(d)):
            if f.endswith(".yml"):
                for ln in open(os.path.join(d, f), encoding="utf-8-sig"):
                    m = re.match(r'^\s*([A-Za-z0-9_.\-]+):\d*\s+"(.*)"\s*$', ln)
                    if m: out[m.group(1)] = m.group(2)
    return out

def fmt(unit, v):
    if unit == "days": return ("%+.1f d" % v).replace(".0 d", " d")
    if unit == "hours": return "%+.0f h" % v
    pc = v * 100
    return ("%+.0f%%" % pc) if abs(pc - round(pc)) < 0.05 else ("%+.1f%%" % pc)

def main():
    ap = argparse.ArgumentParser(); ap.add_argument("--lang", default="en", choices=["en", "pt"]); ap.add_argument("--loc", default=DEFAULT_LOC)
    ap.add_argument("--section", default="all"); a = ap.parse_args()
    c = json.load(open(CFG)); L = load_loc(BASE_LOC, a.lang); L.update(load_loc(a.loc, a.lang)); h = H[a.lang]
    name = lambda k, fb=None: L.get(k, fb or k)
    role = lambda r: name("MK_MEU_ROLE_" + r, r)
    want = lambda s: a.section in ("all", s)
    out = []
    if want("unlocks"):
        out += ["### " + h["tech"], "", "| %s | %s | %s |" % (h["tech"], h["cap"], h["roles"]), "|---|---|---|"]
        caps = {int(k): v for k, v in c["tech_width_caps"]["level_caps"].items()}; un = c["role_unlock"]
        for lvl in sorted(k for k in caps if k > 0):
            new = [role(r) for r, l in un.items() if not r.startswith("_") and l == lvl]
            techs = "%d" % lvl if lvl < 5 else "5-10"
            out.append("| %s | %d | %s |" % (techs, caps[lvl], ", ".join(new) or "-"))
        out.append("")
    if want("ships"):
        out += ["### " + h["module"], "", "| %s | %s | %s | %s | %s | %s |" % (h["module"], h["troops"], h["air"], h["heavy"], h["well"], h["flight"]), "|---|---|---|---|---|---|"]
        for k, m in c["ship_modules"]["modules"].items():
            if "flight_deck" not in k and "well_deck" not in k: continue
            out.append("| %s | %d | %d | %d | %s | %s |" % (name(k, k), m["troops"], m["aviation"], m["heavy"], h["yes"] if m["well_deck"] else h["no"], h["yes"] if m["flight_deck"] else h["no"]))
        out.append("")
    E = c["effects"]; stats = E["stats"]
    def eff(m): return ", ".join("%s %s%s" % (fmt(stats[s]["unit"], v), name("MK_EFF_" + s, s), (" " + h["inactive"]) if not stats[s]["implemented"] else "") for s in E["stat_order"] if s in m for v in [m[s]])
    if want("effects"):
        out += ["### " + h["effects"], "", "| %s | %s | %s |" % (h["role"], h["present"], h["missing"]), "|---|---|---|"]
        for r, e in E["roles"].items(): out.append("| %s | %s | %s |" % (role(r), eff(e["present"]), eff(e["missing"])))
        out.append("")
    if want("support"):
        out += ["### " + h["ship"], "", "| %s | %s | %s |" % (h["ship"], h["per"], h["maxs"]), "|---|---|---|"]
        for s in E["support_ships"]: out.append("| %s | %s | %d |" % (name("MK_EFF_SRC_" + s["prefix"], s["prefix"]), eff(s["per_ship"]), s["max_ships"]))
        out += ["", "%s: +%d%%" % (h["tier"], int(E["support_ships"][0]["tier_scale"] * 100)), ""]
    if want("recipes"):
        out += ["### " + h["recipe"], "", "| %s | %s | %s |" % (h["recipe"], h["required"], h["optional"]), "|---|---|---|"]
        for k, r in c["recipes"].items(): out.append("| %s (%s) | %s | %s |" % (r.get("name", k), k, ", ".join(role(x) for x in r["required"]) or "-", ", ".join(role(x) for x in r.get("optional", [])) or "-"))
        out.append("")
    print("\n".join(out))

if __name__ == "__main__": main()
