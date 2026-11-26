#!/usr/bin/env python3
"""hoi4-new-features plugin tool: discover, validate, merge hooks, compile, write the runtime file.

Commands (run through ./hoi4nf, which passes the paths):
  list                      table of plugins and their activation rule
  check                     validate every plugin.json and detect hook conflicts (exit 1 on error)
  hooks   <out.tsv>         merged hook list of core + all plugins (what gets patched into the executable copy)
  compile <outdir>          compile core mods and every plugin source into <outdir>
  runtime <modkit_dir>      write <modkit_dir>/plugins.runtime for the loader
"""
import json, os, re, shutil, subprocess, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CORE = os.path.join(ROOT, "core")
PLUGINS = os.path.join(ROOT, "plugins")
ACTIVATIONS = ("always", "requires_mods", "manual")
ID_RE = re.compile(r"^[a-z][a-z0-9-]{1,40}$")
HOOK_RE = re.compile(r"^[a-z][a-z0-9_]{1,60}$")
ADDR_RE = re.compile(r"^0x[0-9a-fA-F]{6,9}$")


def load_local():
    p = os.path.join(ROOT, "local", "local.json")
    if os.path.exists(p):
        with open(p) as f:
            return json.load(f)
    return {}


def read_hooks(path):
    out = []
    with open(path) as f:
        for n, line in enumerate(f, 1):
            line = line.rstrip("\n")
            if not line or line.startswith("#"):
                continue
            t = line.split("\t")
            out.append((t[0], t[1] if len(t) > 1 else "", n))
    return out


def discover():
    plugins = []
    if not os.path.isdir(PLUGINS):
        return plugins
    for d in sorted(os.listdir(PLUGINS)):
        pj = os.path.join(PLUGINS, d, "plugin.json")
        if os.path.exists(pj):
            with open(pj) as f:
                m = json.load(f)
            m["_dir"] = os.path.join(PLUGINS, d)
            m["_dirname"] = d
            plugins.append(m)
    return plugins


def validate(plugins):
    errs, warns = [], []
    seen_ids, seen_hook_names, seen_addrs = {}, {}, {}

    def claim(owner, name, addr, where):
        if name in seen_hook_names and seen_hook_names[name] != owner:
            errs.append(f"{where}: hook name '{name}' is already used by {seen_hook_names[name]}")
        seen_hook_names.setdefault(name, owner)
        key = addr.lower()
        if key in seen_addrs and seen_addrs[key][0] != owner:
            errs.append(f"{where}: function {addr} ('{name}') is already hooked by {seen_addrs[key][0]} as '{seen_addrs[key][1]}' (a function can have only one replacement)")
        seen_addrs.setdefault(key, (owner, name))

    core_hooks = os.path.join(CORE, "hooks.tsv")
    if os.path.exists(core_hooks):
        for name, addr, n in read_hooks(core_hooks):
            claim("core", name, addr, f"core/hooks.tsv:{n}")
    for m in plugins:
        pid = m.get("id", "?")
        w = f"plugins/{m['_dirname']}/plugin.json"
        for k in ("id", "name", "version", "activation", "sources", "hooks"):
            if k not in m:
                errs.append(f"{w}: missing field '{k}'")
        if "id" in m:
            if not ID_RE.match(pid):
                errs.append(f"{w}: id '{pid}' must be lowercase letters, digits and '-'")
            if pid != m["_dirname"]:
                errs.append(f"{w}: id '{pid}' must equal the directory name '{m['_dirname']}'")
            if pid in seen_ids:
                errs.append(f"{w}: duplicate id {pid}")
            seen_ids[pid] = True
        act = m.get("activation")
        if act and act not in ACTIVATIONS:
            errs.append(f"{w}: activation must be one of {ACTIVATIONS}")
        if act == "requires_mods" and not m.get("requires_mods"):
            errs.append(f"{w}: activation 'requires_mods' needs a non-empty requires_mods list")
        if act == "always" and pid != "shared":
            warns.append(f"{w}: activation 'always' loads in every playset; use only for tools that do not change gameplay")
        for s in m.get("sources", []):
            if not os.path.exists(os.path.join(m["_dir"], s)):
                errs.append(f"{w}: source not found: {s}")
        hp = os.path.join(m["_dir"], m.get("hooks", "hooks.tsv"))
        if not os.path.exists(hp):
            errs.append(f"{w}: hooks file not found")
            continue
        for name, addr, n in read_hooks(hp):
            loc = f"plugins/{m['_dirname']}/{m.get('hooks','hooks.tsv')}:{n}"
            if not HOOK_RE.match(name):
                errs.append(f"{loc}: bad hook name '{name}'")
            if not ADDR_RE.match(addr):
                errs.append(f"{loc}: bad address '{addr}' (use 0x<hex>, unslid)")
            claim(pid, name, addr, loc)
        # every exported hook symbol should be declared: scan sources for MK_HOOK(name
        declared = {n for n, _, _ in read_hooks(hp)}
        for s in m.get("sources", []):
            p = os.path.join(m["_dir"], s)
            if os.path.exists(p):
                text = open(p, errors="ignore").read()
                for h in re.findall(r"MK_HOOK\(([a-z][a-z0-9_]*)\s*,", text):
                    if h not in declared and h != "name":   # `name` = the macro parameter of SLOT_HOOK-style macros
                        warns.append(f"{w}: source {s} defines MK_HOOK({h}) but it is not in {m.get('hooks')} (it will never run)")
    return errs, warns


def cmd_list(plugins):
    local = load_local()
    forced = set(local.get("force_active", []))
    print(f"{'id':18} {'version':8} {'activation':14} requires")
    for m in plugins:
        req = ", ".join(m.get("requires_mods", [])) or "-"
        mark = " (forced locally)" if m["id"] in forced else ""
        print(f"{m['id']:18} {m['version']:8} {m['activation']:14} {req}{mark}")


def cmd_hooks(plugins, out):
    lines = ["# merged hook list generated by tools/nf_plugins.py (do not edit)"]
    core_hooks = os.path.join(CORE, "hooks.tsv")
    if os.path.exists(core_hooks):
        lines += [f"{n}\t{a}" for n, a, _ in read_hooks(core_hooks)]
    for m in plugins:
        lines.append(f"# plugin {m['id']}")
        lines += [f"{n}\t{a}" for n, a, _ in read_hooks(os.path.join(m["_dir"], m["hooks"]))]
    os.makedirs(os.path.dirname(os.path.abspath(out)), exist_ok=True)
    with open(out, "w") as f:
        f.write("\n".join(lines) + "\n")
    print(f"merged hooks: {sum(1 for l in lines if not l.startswith('#'))} -> {out}")


def compile_one(src, out, include_dirs):
    ext = os.path.splitext(src)[1]
    inc = [f"-I{d}" for d in include_dirs]
    if ext == ".cc":
        cmd = ["clang++", "-arch", "x86_64", "-std=c++17", "-O2", "-Wall", "-dynamiclib", "-undefined", "dynamic_lookup", *inc, "-o", out, src]
    elif ext == ".mm":
        cmd = ["clang++", "-arch", "x86_64", "-std=c++17", "-ObjC++", "-O2", "-Wall", "-dynamiclib", "-undefined", "dynamic_lookup", "-framework", "Cocoa", "-framework", "ImageIO", *inc, "-o", out, src]
    elif ext == ".c":
        cmd = ["clang", "-arch", "x86_64", "-dynamiclib", "-O2", "-Wall", "-undefined", "dynamic_lookup", *inc, "-o", out, src]
    else:
        raise SystemExit(f"unknown source type: {src}")
    r = subprocess.run(cmd)
    if r.returncode:
        raise SystemExit(f"compile failed: {src}")
    print(f"compiled {os.path.relpath(out, ROOT)}")


def cmd_compile(plugins, outdir):
    inc = [os.path.join(CORE, "include")]
    shared_inc = os.path.join(PLUGINS, "shared", "include")
    if os.path.isdir(shared_inc):
        inc.append(shared_inc)
    coredir = os.path.join(outdir, "mods")
    os.makedirs(coredir, exist_ok=True)
    for f in os.listdir(coredir):
        if f.endswith(".dylib"):
            os.remove(os.path.join(coredir, f))
    for s in sorted(os.listdir(os.path.join(CORE, "mods_src"))):
        base = os.path.splitext(s)[0]
        compile_one(os.path.join(CORE, "mods_src", s), os.path.join(coredir, base + ".dylib"), inc)
    for m in plugins:
        pdir = os.path.join(outdir, "plugins", m["id"])
        os.makedirs(pdir, exist_ok=True)
        for f in os.listdir(pdir):
            if f.endswith(".dylib"):
                os.remove(os.path.join(pdir, f))
        for s in m["sources"]:
            base = os.path.splitext(os.path.basename(s))[0]
            compile_one(os.path.join(m["_dir"], s), os.path.join(pdir, base + ".dylib"), inc + [os.path.join(m["_dir"], "src")])
        src_data = os.path.join(m["_dir"], "data")
        dst_data = os.path.join(pdir, "data")
        if os.path.isdir(dst_data):
            shutil.rmtree(dst_data)
        if os.path.isdir(src_data):
            shutil.copytree(src_data, dst_data)
            print(f"copied {os.path.relpath(dst_data, ROOT)}")


def cmd_runtime(plugins, modkit_dir):
    local = load_local()
    lines = ["# generated by tools/nf_plugins.py runtime (do not edit)"]
    ordered = sorted(plugins, key=lambda m: (0 if m["id"] == "shared" else 1, m["id"]))
    for m in ordered:
        d = os.path.join(modkit_dir, "plugins", m["id"])
        lines.append("\t".join(["plugin", m["id"], m["activation"], d, "|".join(m.get("requires_mods", []))]))
    for pid in local.get("force_active", []):
        lines.append(f"force\t{pid}")
    with open(os.path.join(modkit_dir, "plugins.runtime"), "w") as f:
        f.write("\n".join(lines) + "\n")
    print(f"plugins.runtime written ({len(plugins)} plugin(s), {len(local.get('force_active', []))} forced)")


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return 2
    cmd = sys.argv[1]
    plugins = discover()
    errs, warns = validate(plugins)
    if cmd == "check":
        for w in warns:
            print("warning:", w)
        for e in errs:
            print("ERROR:", e)
        print(f"{len(plugins)} plugin(s), {len(errs)} error(s), {len(warns)} warning(s)")
        return 1 if errs else 0
    if errs:
        for e in errs:
            print("ERROR:", e)
        print("fix the errors above (./hoi4nf check)")
        return 1
    if cmd == "list":
        cmd_list(plugins)
    elif cmd == "hooks":
        cmd_hooks(plugins, sys.argv[2])
    elif cmd == "compile":
        cmd_compile(plugins, sys.argv[2])
    elif cmd == "runtime":
        cmd_runtime(plugins, sys.argv[2])
    else:
        print(__doc__)
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main())
