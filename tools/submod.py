#!/usr/bin/env python3
"""Submods: third-party Hearts of Iron IV mods kept in this project, each in its own folder.
The corrected copy goes to md-expansion/addon/<id>/, a subfolder of the MD Expansion repo. It is never merged
into the mod root. The game does not read a subfolder by itself: see docs/submod.md before expecting an effect.

A submod lives in submods/<id>/ :
  source/        verbatim copy of the Steam Workshop folder (never edited by this tool)
  submod.json    manifest: policy and the list of recorded corrections (patches)
  installed.json what `apply` wrote into md-expansion/addon/<id>/ (sha256), used by `remove`

Commands:
  add <workshop_dir> --id <slug>   copy a workshop mod into submods/<slug>/source and write a manifest
  check <slug>                     validate the submod against the base mod and md-expansion (exit 1 on errors)
  apply <slug> [--force]           check, then write the kept files (with the patches) into md-expansion/
  remove <slug>                    delete the files that `apply` wrote
  list                             submods and their install state
  selftest                         offline tests of the text helpers

Policy (default, see the manifest): a file that exists in the base mod with different content is NOT copied
(the game replaces whole files, so an old copy would silently remove base content). Such files are reported,
and the content they add must be moved with an `import_block` patch or accepted as dropped.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import re
import shutil
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SUBMODS = ROOT / "submods"
MD_DIR = ROOT / "md-expansion"
ADDON_DIR = MD_DIR / "addon"  # corrected submods live here, in their own folder, never at the mod root
TOGGLE_FILE = ROOT / "submods.conf"
BASE_NAME = "Millennium Dawn: A Modern Day Mod"
MOD_LIST = Path.home() / "Documents/Paradox Interactive/Hearts of Iron IV/mod"
TEXT_EXT = {".txt", ".gfx", ".gui", ".yml"}
ROOT_SKIP = {"descriptor.mod", "thumbnail.png"}


class PatchError(Exception):
    pass


# ---------------------------------------------------------------- bytes and text

def read_text(p: Path) -> str:
    return p.read_bytes().decode("utf-8", errors="surrogateescape")


def to_bytes(s: str) -> bytes:
    return s.encode("utf-8", errors="surrogateescape")


def sha_bytes(b: bytes) -> str:
    return hashlib.sha256(b).hexdigest()


# ---------------------------------------------------------------- Paradox block parser

KEY_RE = re.compile(r"^\s*([A-Za-z0-9_]+)\s*=\s*\{")


def code(line: str) -> str:
    return line.split("#", 1)[0]


def depth_map(lines: list[str]) -> list[int]:
    d, out = 0, []
    for line in lines:
        out.append(d)
        c = code(line)
        d += c.count("{") - c.count("}")
    return out


def block_end(lines: list[str], dep: list[int], start: int) -> int:
    """Exclusive end index of the block opened on line `start`."""
    for j in range(start + 1, len(lines)):
        if dep[j] <= dep[start]:
            return j
    return len(lines)


WRAPPER_KEYS = {
    "sub_units", "technologies", "equipments", "duplicate_archetypes",
    "scripted_gui", "scripted_map_modes", "unit_medals", "dynamic_modifiers",
    "opinion_modifiers", "on_actions", "ideas", "spriteTypes", "guiTypes",
}


def layout(text: str) -> dict:
    """Children of the file. A file whose only top-level block is a Paradox container (`sub_units`,
    `technologies`, `unit_medals`, etc.) has its children one level down; otherwise top-level blocks."""
    lines = text.split("\n")
    dep = depth_map(lines)
    allc = []
    for i, line in enumerate(lines):
        m = KEY_RE.match(code(line))
        if m:
            allc.append((i, m.group(1), dep[i]))
    top = [c for c in allc if c[2] == 0]
    depth, close = 0, None
    if len(top) == 1 and top[0][1] in WRAPPER_KEYS:
        s = top[0][0]
        e = block_end(lines, dep, s)
        before = [x for x in lines[:s] if code(x).strip()]
        after = [x for x in lines[e:] if code(x).strip()]
        inner = [c for c in allc if c[2] == 1 and c[0] > s]
        if not before and not after and inner:
            depth, close = 1, e - 1
    children = [(i, k) for i, k, d in allc if d == depth]
    return {"lines": lines, "dep": dep, "children": children, "close": close}


def child_keys(text: str) -> list[str]:
    return [k for _, k in layout(text)["children"]]


def _single_child(text: str, key: str) -> tuple[dict, int]:
    L = layout(text)
    hits = [i for i, k in L["children"] if k == key]
    if len(hits) != 1:
        raise PatchError(f"'{key}' found {len(hits)} time(s) at the block level, expected 1")
    return L, hits[0]


def remove_block(text: str, key: str) -> str:
    L, s = _single_child(text, key)
    e = block_end(L["lines"], L["dep"], s)
    return "\n".join(L["lines"][:s] + L["lines"][e:])


def extract_block(text: str, key: str) -> list[str]:
    L, s = _single_child(text, key)
    e = block_end(L["lines"], L["dep"], s)
    return L["lines"][s:e]


def insert_block(dest: str, block: list[str], key: str) -> str:
    L = layout(dest)
    if any(k == key for _, k in L["children"]):
        raise PatchError(f"'{key}' already defined in the destination file")
    lines = L["lines"]
    if L["close"] is not None:
        at = L["close"]
    elif lines and lines[-1] == "":
        at = len(lines) - 1
    else:
        at = len(lines)
    return "\n".join(lines[:at] + block + lines[at:])


def remove_sprite_type(text: str, name: str) -> str:
    """Remove the spriteType block whose name = "<name>" (used when the base already defines that sprite)."""
    lines = text.split("\n")
    dep = depth_map(lines)
    hits = [i for i, line in enumerate(lines) if re.search(r'name\s*=\s*"' + re.escape(name) + r'"', code(line))]
    if len(hits) != 1:
        raise PatchError(f"sprite name '{name}' found {len(hits)} time(s), expected 1")
    i = hits[0]
    if re.search(r"spriteType\s*=\s*\{", code(lines[i]), re.I):  # one-line block: name and block on the same line
        return "\n".join(lines[:i] + lines[i + 1:])
    for s in range(i, -1, -1):
        if re.match(r"^\s*spriteType\s*=\s*\{", code(lines[s])) and dep[s] < dep[i]:
            e = block_end(lines, dep, s)
            return "\n".join(lines[:s] + lines[e:])
    raise PatchError(f"no spriteType block around '{name}'")


def remove_loc_keys(text: str, keys: list[str]) -> str:
    out = text
    for k in keys:
        out, n = re.subn(r'^[ \t]*' + re.escape(k) + r':\d?\s*"[^\n]*\n?', "", out, flags=re.M)
        if n == 0:
            raise PatchError(f"localisation key '{k}' not found")
    return out


def rename_word(text: str, frm: str, to: str) -> str:
    new, n = re.subn(r"(?<![A-Za-z0-9_])" + re.escape(frm) + r"(?![A-Za-z0-9_])", to, text)
    if n == 0:
        raise PatchError(f"'{frm}' not found")
    return new


def add_enable_subunits(text: str, tech: str, keys: list[str]) -> str:
    """Add sub-unit keys to the enable_subunits list of one technology (the unlock of the base companies)."""
    L = layout(text)
    hits = [i for i, k in L["children"] if k == tech]
    if len(hits) != 1:
        raise PatchError(f"technology '{tech}' found {len(hits)} time(s), expected 1")
    lines, dep = L["lines"], L["dep"]
    s = hits[0]
    e = block_end(lines, dep, s)
    inner = [j for j in range(s + 1, e) if re.match(r"^\s*enable_subunits\s*=\s*\{", code(lines[j]))]
    indent = "\t" * (dep[s] + 1)
    if inner:
        j = inner[0]
        end = block_end(lines, dep, j)
        present = set(re.findall(r"[A-Za-z0-9_]+", "\n".join(lines[j:end])))
        add = [f"{indent}\t{k}" for k in keys if k not in present]
        return "\n".join(lines[:end - 1] + add + lines[end - 1:])
    block = [f"{indent}enable_subunits = {{"] + [f"{indent}\t{k}" for k in keys] + [f"{indent}}}"]
    return "\n".join(lines[:e - 1] + block + lines[e - 1:])


def remove_subblocks(text: str, key: str) -> str:
    """Remove every block `key = { ... }` at any depth and every bare list line `key`."""
    lines = text.split("\n")
    dep = depth_map(lines)
    rm = set()
    for i, line in enumerate(lines):
        c = code(line).strip()
        if re.match(r"^" + re.escape(key) + r"\s*=\s*\{", c):
            rm.update(range(i, block_end(lines, dep, i)))
        elif re.match(r"^" + re.escape(key) + r"$", c):
            rm.add(i)
    if not rm:
        raise PatchError(f"subblock/entry '{key}' not found")
    return "\n".join(l for idx, l in enumerate(lines) if idx not in rm)


def replace_exact(text: str, frm: str, to: str) -> str:
    if frm not in text:
        raise PatchError(f"text {frm!r} not found")
    return text.replace(frm, to)


def add_can_convert_from(text: str) -> str:
    """Inject can_convert_from = { ... } chains inside equipments = { ... } based on archetype/parent order."""
    lines = text.split("\n")
    dep = depth_map(lines)
    in_eq = False
    arch_of: dict[str, str] = {}
    chains: dict[str, list[str]] = {}
    inserts: dict[int, str] = {}
    i = 0
    while i < len(lines):
        c = code(lines[i])
        if dep[i] == 0:
            in_eq = bool(re.match(r"^\s*equipments\s*=\s*\{", c))
        elif in_eq and dep[i] == 1:
            m = KEY_RE.match(c)
            if m:
                key = m.group(1)
                j = block_end(lines, dep, i)
                body = "\n".join(code(l) for l in lines[i:j])
                if (
                    not re.search(r"\bis_archetype\s*=\s*yes\b", body)
                    and not re.search(r"\bis_convertable\s*=\s*no\b", body)
                    and "can_convert_from" not in body
                ):
                    ma = re.search(r"\barchetype\s*=\s*([A-Za-z0-9_]+)", body)
                    mp = re.search(r"\bparent\s*=\s*([A-Za-z0-9_]+)", body)
                    arch = ma.group(1) if ma else (arch_of.get(mp.group(1)) if mp else None)
                    if arch:
                        arch_of[key] = arch
                        prev = chains.setdefault(arch, [])
                        if prev:
                            inserts[j - 1] = "\t\tcan_convert_from = { " + " ".join(prev) + " }"
                        prev.append(key)
                i = j
                continue
        i += 1
    out: list[str] = []
    for idx, line in enumerate(lines):
        if idx in inserts:
            out.append(inserts[idx])
        out.append(line)
    return "\n".join(out)


def rename_sprite(text: str, frm: str, to: str) -> str:
    new, n = re.subn(r"(sprite\s*=\s*)" + re.escape(frm) + r"(?![A-Za-z0-9_])",
                     lambda m: m.group(1) + to, text)
    if n == 0:
        raise PatchError(f"sprite '{frm}' not found")
    return new


# ---------------------------------------------------------------- mod folders

def parse_descriptor(p: Path) -> dict:
    out: dict = {"dependencies": []}
    if not p.exists():
        return out
    t = read_text(p)
    for k in ("name", "version", "supported_version"):
        m = re.search(rf'^{k}\s*=\s*"([^"]*)"', t, re.M)
        if m:
            out[k] = m.group(1)
    dep = re.search(r"dependencies\s*=\s*\{([^}]*)\}", t)
    if dep:
        out["dependencies"] = re.findall(r'"([^"]+)"', dep.group(1))
    return out


def find_base(explicit: str | None) -> Path:
    if explicit:
        return Path(explicit)
    if MOD_LIST.exists():
        for f in sorted(MOD_LIST.glob("*.mod")):
            t = read_text(f)
            if f'name="{BASE_NAME}"' in t:
                m = re.search(r'^path="([^"]+)"', t, re.M)
                if m:
                    return Path(m.group(1))
    sys.exit("base mod not found in the launcher mod folder: pass --base <folder>")


def files_under(root: Path, sub: str = "") -> dict[str, Path]:
    base = root / sub
    out: dict[str, Path] = {}
    if not base.exists():
        return out
    for p in base.rglob("*"):
        if not p.is_file():
            continue
        rel = p.relative_to(root).as_posix()
        if rel.endswith(".bak") or any(part.startswith(".") for part in rel.split("/")):
            continue
        if rel.lower() in ROOT_SKIP:
            continue
        out[rel] = p
    return out


_cache: dict = {}


def def_keys(rel: str, text: str) -> list[str]:
    """Definition keys in `rel` that must be unique across files in the same folder."""
    if rel.startswith(("history/", "common/on_actions/", "common/countries/", "events/")):
        return []
    if rel.startswith("common/country_tags/"):
        return re.findall(r"^\s*([A-Z0-9]{3})\s*=", "\n".join(code(l) for l in text.split("\n")), re.M)
    if rel.startswith("common/national_focus/"):
        return re.findall(r"^\s*id\s*=\s*([A-Za-z0-9_]+)", "\n".join(code(l) for l in text.split("\n")), re.M)
    if rel.startswith("common/scripted_localisation/"):
        return re.findall(r"^\s*name\s*=\s*([A-Za-z0-9_]+)", "\n".join(code(l) for l in text.split("\n")), re.M)
    if rel.startswith("common/ideas/"):
        lines = text.split("\n")
        dep = depth_map(lines)
        out = []
        for i, line in enumerate(lines):
            if dep[i] == 2:
                m = KEY_RE.match(code(line))
                if m:
                    out.append(m.group(1))
        return out
    return child_keys(text)


def base_defs(base: Path, folder: str) -> dict[str, str]:
    """key -> file for the definition keys of every .txt under `folder` in the base mod."""
    ck = ("defs", str(base), folder)
    if ck not in _cache:
        d: dict[str, str] = {}
        for rel, p in files_under(base, folder).items():
            if p.suffix == ".txt":
                for k in def_keys(rel, read_text(p)):
                    d.setdefault(k, rel)
        _cache[ck] = d
    return _cache[ck]


def base_tokens(base: Path) -> set[str]:
    ck = ("tokens", str(base))
    if ck not in _cache:
        toks: set[str] = set()
        for folder in ("common", "history"):
            for rel, p in files_under(base, folder).items():
                if p.suffix == ".txt":
                    toks.update(re.findall(r"[A-Za-z0-9_]+", read_text(p)))
        _cache[ck] = toks
    return _cache[ck]


def gfx_names(roots: list[Path]) -> dict[str, str]:
    names: dict[str, str] = {}
    for root in roots:
        for p in root.rglob("*") if root.exists() else []:
            # .gfx sprite names and .asset entity names are global; .gui only has top-level window names
            if not p.is_file():
                continue
            if p.suffix in (".gfx", ".asset"):
                for n in re.findall(r'name\s*=\s*"?([A-Za-z0-9_]+)"?', read_text(p)):
                    names.setdefault(n, str(p))
            elif p.suffix == ".gui":
                lines = read_text(p).split("\n")
                dep = depth_map(lines)
                for i, line in enumerate(lines):
                    if dep[i] == 2:
                        m = re.match(r'^\s*name\s*=\s*"?([A-Za-z0-9_]+)"?', code(line))
                        if m:
                            names.setdefault(m.group(1), str(p))
    return names


def loc_keys(root: Path) -> dict[str, dict[str, str]]:
    """language folder -> key -> file"""
    out: dict[str, dict[str, str]] = {}
    loc = root / "localisation"
    if not loc.exists():
        return out
    for p in loc.rglob("*.yml"):
        lang = p.parent.name
        d = out.setdefault(lang, {})
        for m in re.finditer(r'^\s*([A-Za-z0-9_.\-]+):\d?\s*"', read_text(p), re.M):
            d.setdefault(m.group(1), str(p))
    return out


# ---------------------------------------------------------------- submod paths and manifest

def sub_dir(slug: str) -> Path:
    d = SUBMODS / slug
    if not (d / "submod.json").exists():
        sys.exit(f"no submod '{slug}' (expected {d / 'submod.json'})")
    return d


def load_json(p: Path, default):
    return json.loads(p.read_text(encoding="utf-8")) if p.exists() else default


def installed_of(slug: str) -> dict:
    return load_json(SUBMODS / slug / "installed.json", {"files": {}})


def out_dir(slug: str) -> Path:
    """The corrected mod: md-expansion/addon/<slug>/ (a subfolder, not the mod root)."""
    return ADDON_DIR / slug


def read_toggles(path: Path = TOGGLE_FILE) -> dict[str, bool]:
    """Read [submods] entries from submods.conf -> {slug: enabled_bool}. Unlisted slugs default to True."""
    out: dict[str, bool] = {}
    if not path.exists():
        return out
    text = path.read_text(encoding="utf-8-sig")
    section = "submods"
    for line in text.splitlines():
        for c in ("#", ";"):
            if c in line:
                line = line.split(c, 1)[0]
        line = line.strip()
        if not line:
            continue
        if line.startswith("[") and line.endswith("]"):
            sec = line[1:-1].strip()
            if sec:
                section = sec
            continue
        if section != "submods":
            continue
        sep = "=" if "=" in line else (":" if ":" in line else None)
        if not sep:
            continue
        key, val = [x.strip() for x in line.split(sep, 1)]
        if not key:
            continue
        v = val.lower()
        if v in ("off", "false", "0", "no", "disabled", "disable"):
            out[key] = False
        elif v in ("on", "true", "1", "yes", "enabled", "enable"):
            out[key] = True
    return out


def set_toggle(slug: str, enabled: bool, path: Path = TOGGLE_FILE, only_if_missing: bool = False):
    """Update or insert `<slug> = on|off` inside [submods] in submods.conf while preserving comments and other sections."""
    val = "on" if enabled else "off"
    lines = path.read_text(encoding="utf-8").splitlines(keepends=True) if path.exists() else [
        "# Submod toggles and configuration (read by submod-loader at startup, including run-prod).\n",
        "# Restart the game after editing this file for changes to take effect.\n\n",
        "[submods]\n",
    ]
    pat = re.compile(r"^(\s*" + re.escape(slug) + r"\s*[=:]\s*)(\S+)(.*)$")
    section = "submods"
    submods_end = len(lines)
    saw_submods_header = False
    found = False
    for idx, line in enumerate(lines):
        stripped = line.split("#", 1)[0].split(";", 1)[0].strip()
        if stripped.startswith("[") and stripped.endswith("]"):
            sec = stripped[1:-1].strip()
            if section == "submods" and saw_submods_header and sec != "submods":
                submods_end = idx
            if sec == "submods":
                saw_submods_header = True
            section = sec
            continue
        if section == "submods":
            m = pat.match(line.rstrip("\r\n"))
            if m:
                found = True
                if only_if_missing:
                    return
                nl = "\r\n" if line.endswith("\r\n") else ("\n" if line.endswith("\n") else "")
                lines[idx] = f"{m.group(1)}{val}{m.group(3)}{nl}"
    if not found:
        insert_at = submods_end
        while insert_at > 0 and lines[insert_at - 1].strip() == "":
            insert_at -= 1
        if insert_at > 0 and not lines[insert_at - 1].endswith("\n"):
            lines[insert_at - 1] += "\n"
        lines.insert(insert_at, f"{slug:<22} = {val}\n")
    path.write_text("".join(lines), encoding="utf-8")


# ---------------------------------------------------------------- plan: what is kept, what is patched

def plan(slug: str, base: Path, manifest: dict):
    src = SUBMODS / slug / "source"
    sub = files_under(src)
    allow = set(manifest.get("allow_override", []))
    skip = set(manifest.get("skip", []))
    kept: dict[str, Path] = {}
    skipped: dict[str, str] = {}
    for rel, p in sorted(sub.items()):
        if rel in skip:
            skipped[rel] = "listed in manifest skip"
            continue
        bp = base / rel
        if bp.is_file():
            if bp.read_bytes() == p.read_bytes():
                skipped[rel] = "identical to base"
                continue
            if rel not in allow:
                skipped[rel] = "replaces a base file (keep_base policy)"
                continue
        kept[rel] = p
    # additions/ is ours (not the workshop copy): copied as they are, never allowed to replace a base file
    add_dir = SUBMODS / slug / "additions"
    errors: list[str] = []
    for rel, p in files_under(add_dir).items():
        if rel in kept:
            errors.append(f"addition {rel} clashes with a kept file of the source")
        elif (base / rel).is_file() and rel not in allow:
            errors.append(f"addition {rel} would replace a base file")
        else:
            kept[rel] = p
    texts = {rel: read_text(p) for rel, p in kept.items() if p.suffix in TEXT_EXT}
    based: set[str] = set()
    for pt in manifest.get("patches", []):
        op = pt.get("op")
        try:
            if op == "remove_sprite_type":
                f = pt["file"]
                if f not in texts:
                    raise PatchError(f"{f} is not a kept text file")
                texts[f] = remove_sprite_type(texts[f], pt["name"])
            elif op == "remove_loc_keys":
                f = pt["file"]
                if f not in texts:
                    raise PatchError(f"{f} is not a kept text file")
                texts[f] = remove_loc_keys(texts[f], pt["keys"])
            elif op == "rename_word":
                f = pt["file"]
                if f not in texts:
                    raise PatchError(f"{f} is not a kept text file")
                texts[f] = rename_word(texts[f], pt["from"], pt["to"])
            elif op == "take_base":
                f = pt["file"]
                if f in kept:
                    raise PatchError(f"{f} is already kept from the submod source")
                if not (base / f).is_file():
                    raise PatchError(f"{f} is not in the base mod")
                kept[f] = base / f
                texts[f] = read_text(base / f)
                based.add(f)
            elif op == "add_enable_subunits":
                f = pt["file"]
                if f not in texts or f not in based:
                    raise PatchError(f"{f} must be taken from the base first (take_base)")
                texts[f] = add_enable_subunits(texts[f], pt["tech"], pt["keys"])
            elif op == "remove_block":
                f = pt["file"]
                if f not in texts:
                    raise PatchError(f"{f} is not a kept text file")
                texts[f] = remove_block(texts[f], pt["key"])
            elif op == "import_block":
                src_rel, dest = pt["from"], pt["to"]
                if src_rel not in sub:
                    raise PatchError(f"{src_rel} is not in the submod")
                if dest not in texts:
                    raise PatchError(f"{dest} is not a kept text file")
                block = extract_block(read_text(sub[src_rel]), pt["key"])
                texts[dest] = insert_block(texts[dest], block, pt["key"])
            elif op == "remove_subblocks":
                f = pt["file"]
                if f not in texts:
                    raise PatchError(f"{f} is not a kept text file")
                texts[f] = remove_subblocks(texts[f], pt["key"])
            elif op == "replace_exact":
                f = pt["file"]
                if f not in texts:
                    raise PatchError(f"{f} is not a kept text file")
                texts[f] = replace_exact(texts[f], pt["from"], pt["to"])
            elif op == "add_can_convert_from":
                f = pt["file"]
                if f not in texts or f not in based:
                    raise PatchError(f"{f} must be taken from the base first (take_base)")
                texts[f] = add_can_convert_from(texts[f])
            elif op == "rename_sprite":
                f = pt["file"]
                if f not in texts:
                    raise PatchError(f"{f} is not a kept text file")
                texts[f] = rename_sprite(texts[f], pt["from"], pt["to"])
            else:
                raise PatchError(f"unknown op {op!r}")
        except (PatchError, KeyError) as e:
            errors.append(f"{op} {pt.get('key') or pt.get('from') or ''} ({pt.get('file') or pt.get('to')}): {e}")
    return sub, kept, skipped, texts, errors, based


# ---------------------------------------------------------------- analysis

class Report:
    def __init__(self):
        self.items: list[tuple[str, str, str, str]] = []

    def add(self, level: str, code_: str, file: str, msg: str):
        self.items.append((level, code_, file, msg))

    @property
    def errors(self) -> int:
        return sum(1 for i in self.items if i[0] == "ERROR")

    def print(self):
        order = {"ERROR": 0, "WARN": 1, "INFO": 2}
        for level, code_, file, msg in sorted(self.items, key=lambda x: order[x[0]]):
            print(f"{level:5} {code_:<18} {file}  {msg}")


def analyze(slug: str, base: Path, manifest: dict, sub, kept, skipped, texts, patch_errors, based=frozenset()) -> Report:
    rep = Report()
    src = SUBMODS / slug / "source"
    add_dir = SUBMODS / slug / "additions"
    allow = set(manifest.get("allow_override", []))
    base_gfx_roots = [base / "interface", base / "gfx"]

    for e in patch_errors:
        rep.add("ERROR", "patch-failed", "submod.json", e)

    # descriptor and version
    sd = parse_descriptor(src / "descriptor.mod")
    sd.update(manifest.get("descriptor") or {})
    bd = parse_descriptor(base / "descriptor.mod")
    sv, bv = sd.get("supported_version", ""), bd.get("supported_version", "")
    if sv and bv and sv.split(".")[:2] != bv.split(".")[:2]:
        rep.add("WARN", "version-gap", "descriptor.mod",
                f"submod supports {sv}, base supports {bv}: check every change after the base update")
    deps = sd.get("dependencies", [])
    if BASE_NAME not in deps:
        rep.add("WARN", "dependency", "descriptor.mod", f"base name '{BASE_NAME}' not in the dependencies")

    bak_count = sum(1 for p in src.rglob("*.bak") if p.is_file())
    if bak_count:
        rep.add("INFO", "backup-files", "source", f"{bak_count} .bak file(s) ignored by the flow")

    for rel, why in sorted(skipped.items()):
        if why == "identical to base":
            continue
        rep.add("WARN", "skipped", rel, why)

    # dropped content: block-level keys of skipped .txt files that exist nowhere else
    kept_defs: set[str] = set()
    for rel, t in texts.items():
        if rel.endswith(".txt"):
            kept_defs.update(child_keys(t))
    kept_tokens: set[str] = set()
    for rel, t in texts.items():
        if rel.endswith(".txt"):
            kept_tokens.update(re.findall(r"[A-Za-z0-9_]+", t))
    btoks = base_tokens(base)
    accepted = set((manifest.get("accepted_drops") or {}).get("keys", []))
    for rel, why in skipped.items():
        if not rel.endswith(".txt") or "base file" not in why:
            continue
        folder = str(Path(rel).parent.as_posix())
        bdefs = base_defs(base, folder)
        for k in child_keys(read_text(sub[rel])):
            if k in bdefs or k in kept_defs:
                continue
            if k in accepted:
                rep.add("INFO", "accepted-drop", rel, f"'{k}' dropped on purpose (manifest accepted_drops)")
            elif k in kept_tokens or k in btoks:
                rep.add("ERROR", "lost-content", rel,
                        f"'{k}' exists only in the skipped copy and is used by kept files or the base: "
                        f"add an import_block patch")
            else:
                rep.add("INFO", "dropped-unused", rel, f"'{k}' dropped (not used anywhere)")

    # duplicated definition keys between kept files and the base
    for rel in sorted(texts):
        if not rel.endswith(".txt") or rel in based or rel in allow:
            continue
        folder = str(Path(rel).parent.as_posix())
        bdefs = base_defs(base, folder)
        for k in def_keys(rel, texts[rel]):
            if k in bdefs:
                rep.add("ERROR", "duplicate-key", rel,
                        f"'{k}' is also defined in base {bdefs[k]} (the game keeps one of them)")

    # equipment needs: keys of need/essential/transport must be equipment archetypes/types (exclude modules/upgrades)
    equip_defs: set[str] = set()
    for erel, ep in files_under(base, "common/units/equipment").items():
        if ep.suffix == ".txt" and not erel.startswith(("common/units/equipment/modules/", "common/units/equipment/upgrades/")):
            txt = read_text(ep)
            lines = txt.split("\n")
            dep = depth_map(lines)
            for idx, line in enumerate(lines):
                if dep[idx] in (0, 1):
                    m = KEY_RE.match(code(line))
                    if m and m.group(1) not in ("equipments", "duplicate_archetypes"):
                        equip_defs.add(m.group(1))
    for rel in sorted(texts):
        if not rel.endswith(".txt"):
            continue
        stripped = "\n".join(code(l) for l in texts[rel].split("\n"))
        for m in re.finditer(r"(?:need|need_equipment)\s*=\s*\{([^{}]*)\}", stripped):
            for tok in re.findall(r"^\s*([A-Za-z_][A-Za-z0-9_]*)", m.group(1), re.M):
                if tok not in equip_defs:
                    rep.add("ERROR", "need-missing", rel, f"'{tok}' is not an equipment type or archetype in the base")
        for m in re.finditer(r"essential\s*=\s*\{([^{}]*)\}", stripped):
            if "=" in m.group(1):
                rep.add("ERROR", "essential-syntax", rel, "essential = { } only accepts equipment names, not '= number'")
            for tok in re.findall(r"^\s*([A-Za-z_][A-Za-z0-9_]*)", m.group(1), re.M):
                if tok not in equip_defs:
                    rep.add("ERROR", "need-missing", rel, f"'{tok}' in essential is not an equipment type or archetype in the base")

    # sprites
    defined = gfx_names(base_gfx_roots + [src / "interface", src / "gfx", add_dir / "interface", add_dir / "gfx"])
    base_defined = gfx_names(base_gfx_roots)
    # unit sprite keys (sprite = X) are resolved by the game through the unit model tables, not by a gfx name:
    # a key that the base's own sub-units already use is accepted (evidence: base usage)
    base_unit_sprites: set[str] = set()
    for rel, p in files_under(base, "common/units").items():
        if p.suffix == ".txt":
            base_unit_sprites.update(re.findall(r'sprite\s*=\s*"?([A-Za-z0-9_]+)', read_text(p)))
    for rel in sorted(texts):
        if not rel.endswith(".txt"):
            continue
        for s in sorted(set(re.findall(r'sprite\s*=\s*"?([A-Za-z0-9_]+)', texts[rel]))):
            if s not in defined and s not in base_unit_sprites:
                rep.add("ERROR", "sprite-missing", rel,
                        f"sprite '{s}' is not defined in the base mod or the submod, and the base units do not use it")
    for rel in sorted(texts):
        if rel.endswith(".gfx"):
            for n in sorted(set(re.findall(r'name\s*=\s*"?([A-Za-z0-9_]+)"?', texts[rel]))):
                if n in base_defined:
                    rep.add("ERROR", "sprite-duplicate", rel,
                            f"'{n}' is already defined in base {base_defined[n]}")
        elif rel.endswith(".gui"):
            lines = texts[rel].split("\n")
            dep = depth_map(lines)
            for i, line in enumerate(lines):
                if dep[i] == 2:
                    m = re.match(r'^\s*name\s*=\s*"?([A-Za-z0-9_]+)"?', code(line))
                    if m and m.group(1) in base_defined:
                        rep.add("ERROR", "sprite-duplicate", rel,
                                f"'{m.group(1)}' is already defined in base {base_defined[m.group(1)]}")

    # localisation
    base_loc = loc_keys(base)
    for rel in sorted(texts):
        if rel.endswith(".yml"):
            lang = Path(rel).parent.name
            keys = set(re.findall(r'^\s*([A-Za-z0-9_.\-]+):\d?\s*"', texts[rel], re.M))
            over = sorted(k for k in keys if k in base_loc.get(lang, {}))
            if over:
                rep.add("WARN", "loc-overlap", rel,
                        f"{len(over)} key(s) also in base {lang} (last loaded wins): {', '.join(over[:5])}")

    rep.add("INFO", "summary", slug,
            f"{len(kept)} file(s) kept, {len(skipped)} skipped, {sum(1 for r in skipped.values() if 'base file' in r)} replace a base file")
    return rep


# ---------------------------------------------------------------- commands

def cmd_add(args):
    src_dir = Path(args.workshop_dir).expanduser()
    if not (src_dir / "descriptor.mod").exists():
        sys.exit(f"{src_dir} has no descriptor.mod")
    target = SUBMODS / args.id
    if target.exists():
        sys.exit(f"submod '{args.id}' already exists")
    (target / "source").mkdir(parents=True)
    for p in src_dir.rglob("*"):
        if not p.is_file():
            continue
        rel = p.relative_to(src_dir)
        if p.name.endswith(".bak") or any(part.startswith(".") for part in rel.parts):
            continue
        dest = target / "source" / rel
        dest.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(p, dest)
    d = parse_descriptor(target / "source" / "descriptor.mod")
    manifest = {
        "id": args.id,
        "name": args.name or d.get("name", args.id),
        "source_workshop_id": src_dir.name,
        "source_version": d.get("version", ""),
        "supported_version": d.get("supported_version", ""),
        "dependencies": d.get("dependencies", []),
        "policy": "keep_base: a file that replaces a base file is not copied unless listed in allow_override",
        "skip": [],
        "allow_override": [],
        "patches": [],
        "notes": "",
    }
    (target / "submod.json").write_text(json.dumps(manifest, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    print(f"added {args.id} from workshop {src_dir.name} ({sum(1 for _ in (target / 'source').rglob('*') if _.is_file())} files)")
    print(f"next: python3 tools/submod.py check {args.id}")


def cmd_check(args, quiet=False):
    base = find_base(args.base)
    manifest = load_json(sub_dir(args.slug) / "submod.json", {})
    sub, kept, skipped, texts, perr, based = plan(args.slug, base, manifest)
    rep = analyze(args.slug, base, manifest, sub, kept, skipped, texts, perr, based)
    rep.print()
    print(f"base: {base}")
    print("RESULT:", "FAILED" if rep.errors else "OK")
    return 1 if rep.errors else 0


def cmd_apply(args):
    base = find_base(args.base)
    d = sub_dir(args.slug)
    manifest = load_json(d / "submod.json", {})
    sub, kept, skipped, texts, perr, based = plan(args.slug, base, manifest)
    rep = analyze(args.slug, base, manifest, sub, kept, skipped, texts, perr, based)
    rep.print()
    if rep.errors and not args.force:
        print("RESULT: refused (fix the ERROR lines or pass --force)")
        return 2
    out = out_dir(args.slug)
    prev = installed_of(args.slug)["files"]
    new_files: dict[str, str] = {}
    for rel in sorted(kept):
        content = to_bytes(texts[rel]) if rel in texts else kept[rel].read_bytes()
        dest = out / rel
        dest.parent.mkdir(parents=True, exist_ok=True)
        dest.write_bytes(content)
        new_files[rel] = sha_bytes(content)
    for rel, sha in prev.items():
        if rel not in new_files:
            p = out / rel
            if p.exists() and sha_bytes(p.read_bytes()) == sha:
                p.unlink()
    # the corrected mod gets its own descriptor, copied from the workshop one (the game reads it as a mod folder)
    desc = d / "source" / "descriptor.mod"
    if desc.exists():
        text = read_text(desc)
        for k, v in (manifest.get("descriptor") or {}).items():
            if isinstance(v, list):
                items = "\n".join(f'\t"{x}"' for x in v)
                block = f"{k}={{\n{items}\n}}"
                text, n = re.subn(rf"^{k}\s*=\s*\{{[^}}]*\}}", block, text, flags=re.M)
                if n == 0:
                    if text and not text.endswith("\n"):
                        text += "\n"
                    text += block + "\n"
            else:
                text, n = re.subn(rf'^{k}\s*=\s*"[^"]*"', f'{k}="{v}"', text, flags=re.M)
                if n == 0:
                    if text and not text.endswith("\n"):
                        text += "\n"
                    text += f'{k}="{v}"\n'
        content = to_bytes(text)
        (out / "descriptor.mod").write_bytes(content)
        new_files["descriptor.mod"] = sha_bytes(content)
    record = {"slug": args.slug, "applied_at": time.strftime("%Y-%m-%d %H:%M:%S"), "base": str(base),
              "out": str(out), "files": new_files}
    (d / "installed.json").write_text(json.dumps(record, indent=2) + "\n", encoding="utf-8")
    set_toggle(args.slug, True, only_if_missing=True)
    print(f"RESULT: wrote {len(new_files)} file(s) to {out} (separate from md-expansion/)")
    return 0


def cmd_remove(args):
    d = sub_dir(args.slug)
    rec = installed_of(args.slug)
    removed = kept_modified = 0
    for rel, sha in rec["files"].items():
        p = out_dir(args.slug) / rel
        if p.exists() and sha_bytes(p.read_bytes()) == sha:
            p.unlink()
            removed += 1
        elif p.exists():
            kept_modified += 1
            print(f"WARN  modified since apply, kept: {rel}")
    if (d / "installed.json").exists():
        (d / "installed.json").unlink()
    out = out_dir(args.slug)
    if out.exists() and not any(out.rglob("*")):
        shutil.rmtree(out)
    elif out.exists() and getattr(args, "purge", False):
        shutil.rmtree(out)
    if getattr(args, "purge", False) and d.exists():
        shutil.rmtree(d)
    print(f"RESULT: removed {removed} file(s), kept {kept_modified} modified file(s)")
    return 0


def cmd_enable(args):
    sub_dir(args.slug)
    set_toggle(args.slug, True)
    print(f"enabled '{args.slug}' in {TOGGLE_FILE.name}")
    return 0


def cmd_disable(args):
    sub_dir(args.slug)
    set_toggle(args.slug, False)
    print(f"disabled '{args.slug}' in {TOGGLE_FILE.name}")
    return 0


def cmd_list(args):
    if not SUBMODS.exists():
        print("no submods yet")
        return 0
    toggles = read_toggles()
    for d in sorted(SUBMODS.iterdir()):
        if not (d / "submod.json").exists():
            continue
        m = load_json(d / "submod.json", {})
        inst = installed_of(d.name)["files"]
        state = f"applied ({len(inst)} files)" if inst else "not applied"
        toggle = "on" if toggles.get(d.name, True) else "off"
        print(f"{d.name:<24} {m.get('name', ''):<36} v{m.get('source_version', '?'):<8} workshop {m.get('source_workshop_id', '?'):<12} {state:<20} toggle={toggle}")
    return 0


def cmd_selftest(args):
    t = (
        "sub_units = {\n"
        "\talpha = {\n\t\tsprite = A\n\t\ttype = {\n\t\t\tx\n\t\t}\n\t}\n"
        "\tbeta = {\n\t\tsprite = B # comment { brace\n\t}\n"
        "}\n"
    )
    assert child_keys(t) == ["alpha", "beta"], child_keys(t)
    r = remove_block(t, "alpha")
    assert "alpha" not in r and "beta" in r
    blk = extract_block(t, "beta")
    dest = "sub_units = {\n\tgamma = {\n\t}\n}\n"
    out = insert_block(dest, blk, "beta")
    assert child_keys(out) == ["gamma", "beta"], child_keys(out)
    assert rename_sprite("\t\tsprite = MD4_x\n", "MD4_x", "GFX_y").strip() == "sprite = GFX_y"
    flat = "tech_a = {\n\tcost = 1\n}\n"
    assert child_keys(flat) == ["tech_a"]
    assert insert_block(flat, ["tech_b = {", "}"], "tech_b").count("tech_b") == 1
    assert def_keys("common/ideas/test.txt", "ideas = {\n\tcountry = {\n\t\tmy_idea = {\n\t\t}\n\t}\n}\n") == ["my_idea"]
    assert def_keys("common/on_actions/test.txt", "on_actions = {\n\ton_startup = {\n\t}\n}\n") == []
    eq = "equipments = {\n\tgun = {\n\t\tis_archetype = yes\n\t}\n\tgun_0 = {\n\t\tarchetype = gun\n\t}\n\tgun_1 = {\n\t\tparent = gun_0\n\t}\n}\n"
    assert "can_convert_from = { gun_0 }" in add_can_convert_from(eq)
    import tempfile
    with tempfile.TemporaryDirectory() as td:
        tf = Path(td) / "submods.conf"
        set_toggle("demo-mod", False, path=tf)
        assert read_toggles(tf) == {"demo-mod": False}
        set_toggle("demo-mod", True, path=tf, only_if_missing=True)
        assert read_toggles(tf) == {"demo-mod": False}
        set_toggle("demo-mod", True, path=tf)
        assert read_toggles(tf) == {"demo-mod": True}
    print("selftest OK")
    return 0


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sp = ap.add_subparsers(dest="cmd", required=True)
    a = sp.add_parser("add")
    a.add_argument("workshop_dir")
    a.add_argument("--id", required=True)
    a.add_argument("--name")
    a.set_defaults(fn=cmd_add)
    for name, fn in (("check", cmd_check), ("apply", cmd_apply)):
        s = sp.add_parser(name)
        s.add_argument("slug")
        s.add_argument("--base", help="folder of the base mod (default: from the launcher mod folder)")
        if name == "apply":
            s.add_argument("--force", action="store_true")
        s.set_defaults(fn=fn)
    r = sp.add_parser("remove")
    r.add_argument("slug")
    r.add_argument("--purge", action="store_true", help="also delete submods/<slug>/ and md-expansion/addon/<slug>/")
    r.set_defaults(fn=cmd_remove)
    for name, fn in (("enable", cmd_enable), ("disable", cmd_disable)):
        t = sp.add_parser(name)
        t.add_argument("slug")
        t.set_defaults(fn=fn)
    sp.add_parser("list").set_defaults(fn=cmd_list)
    sp.add_parser("selftest").set_defaults(fn=cmd_selftest)
    args = ap.parse_args(argv)
    return args.fn(args) or 0


if __name__ == "__main__":
    sys.exit(main())
