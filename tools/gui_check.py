#!/usr/bin/env python3
"""Static checks for a Hearts of Iron IV .gui file (and optional .yml files) before asking for a game run.

  tools/gui_check.py FILE.gui [--game GAME_ROOT] [--mod MOD_ROOT ...] [--yml FILE.yml ...] [--plugin-src FILE.inc ...]

Checks (each one was a real cause of a wasted run, see docs/gui-interface-guide.md):
  1. braces balanced;
  2. buttonType / editBoxType / expandButton with `size = { width .. height .. }` (the engine wants { x y }: "Malformed token: height");
  3. every spriteType / quadTextureSprite / frameAnimatedSpriteType name is defined in a .gfx of the game or of a mod root;
  4. duplicate widget names inside one parent (the finders return the first one only);
  5. .yml: a string with a real line break stops the parser ("Expected colon") and every later key is lost;
  6. --plugin-src: names found by find_real(..., 0x88|0x98|0xa8|0xc0|0x1f8, "name") / des_bind(..., "name") exist in the .gui with the matching widget type.
Exit code 1 when anything is wrong. Output is plain text.
"""
import argparse, glob, os, re, sys

TOK = re.compile(r'"(?:[^"\\]|\\.)*"|#[^\n]*|[{}=]|[^\s{}="#]+')
WIDGETS = {'buttonType', 'iconType', 'instantTextBoxType', 'textBoxType', 'containerWindowType', 'dropDownBoxType', 'gridBoxType', 'editBoxType', 'checkBoxType'}

def parse(src):
    toks = [t for t in TOK.findall(src) if not t.startswith('#')]
    pos = 0
    def block():
        nonlocal pos
        items = []
        while pos < len(toks):
            t = toks[pos]
            if t == '}':
                pos += 1
                return items
            key = t; pos += 1
            if pos < len(toks) and toks[pos] == '=':
                pos += 1
                if toks[pos] == '{':
                    pos += 1
                    items.append((key, block()))
                else:
                    items.append((key, toks[pos].strip('"'))); pos += 1
            else:
                items.append((None, key.strip('"')))
        return items
    return block()

def walk(items, parent='', depth=0):
    for k, v in items:
        if isinstance(v, list):
            yield k, v, parent, depth
            nm = next((x[1] for x in v if x[0] == 'name' and isinstance(x[1], str)), '')
            yield from walk(v, nm or parent, depth + 1)

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('gui'); ap.add_argument('--game'); ap.add_argument('--mod', action='append', default=[])
    ap.add_argument('--yml', action='append', default=[]); ap.add_argument('--plugin-src', action='append', default=[])
    a = ap.parse_args()
    bad = 0
    def fail(msg):
        nonlocal bad; bad += 1; print('FAIL', msg)
    src = open(a.gui, encoding='utf-8-sig', errors='ignore').read()
    if src.count('{') != src.count('}'): fail(f'braces not balanced: {src.count("{")} open, {src.count("}")} close')
    tree = parse(src)
    types = {}
    for k, v, parent, depth in walk(tree):
        nm = next((x[1] for x in v if x[0] == 'name' and isinstance(x[1], str)), None)
        if k in WIDGETS and nm: types.setdefault(nm, k)
        if k in ('buttonType', 'editBoxType', 'expandButton'):
            for k2, v2 in v:
                if k2 == 'size' and isinstance(v2, list) and {x[0] for x in v2} >= {'width', 'height'}:
                    fail(f'{k} "{nm}": size must be {{ x y }}, not {{ width height }} (engine: Malformed token: height)')
        names = [x[1] for x in v if x[0] == 'name' and isinstance(x[1], str)]
        kids = {}
        for k2, v2 in v:
            if k2 in WIDGETS and isinstance(v2, list):
                n2 = next((x[1] for x in v2 if x[0] == 'name' and isinstance(x[1], str)), None)
                if n2: kids.setdefault((k2, n2), 0); kids[(k2, n2)] += 1
        allnames = {}
        for (k2, n2), c in kids.items(): allnames[n2] = allnames.get(n2, 0) + c
        for n2, c in allnames.items():
            if c > 1: fail(f'duplicate widget name "{n2}" x{c} inside "{nm or parent}" (a finder returns the first one only)')
    sprites = set(re.findall(r'(?:spriteType|quadTextureSprite|frameAnimatedSpriteType) = "(GFX_[\w]+)"', src))
    roots = ([a.game] if a.game else []) + a.mod
    defs = ''
    for r in roots:
        for g in glob.glob(os.path.join(r, 'interface', '**', '*.gfx'), recursive=True):
            defs += open(g, encoding='utf-8-sig', errors='ignore').read()
    if roots:
        for s in sorted(sprites):
            if f'"{s}"' not in defs: fail(f'sprite {s} is not defined in any .gfx of the given roots')
    for y in a.yml:
        for i, line in enumerate(open(y, encoding='utf-8-sig', errors='ignore').read().split('\n'), 1):
            if not line.strip() or line.startswith('l_') or line.lstrip().startswith('#'): continue
            if not line.startswith(' ') or line.count('"') % 2: fail(f'{y}:{i}: string with a real line break or a missing quote')
    want = {'0x88': 'buttonType', '0xa8': 'iconType', '0x98': 'instantTextBoxType', '0x1f8': 'containerWindowType', '0xc0': 'dropDownBoxType'}
    for p in a.plugin_src:
        code = open(p, errors='ignore').read()
        for m in re.finditer(r'(?:find_real|find_in)\(\s*[\w.]+\s*,\s*(0x[0-9a-f]+)\s*,\s*"([\w]+)"', code):
            vo, nm = m.group(1), m.group(2)
            if vo in want and types.get(nm) != want[vo]: fail(f'{p}: {nm} is looked up with {vo} ({want[vo]}) but the .gui has {types.get(nm)}')
        for m in re.finditer(r'des_bind\(\s*[\w.]+\s*,\s*view\s*,\s*"([\w]+)"', code):
            if types.get(m.group(1)) != 'buttonType': fail(f'{p}: {m.group(1)} is bound as a button but the .gui has {types.get(m.group(1))}')
    print('OK' if not bad else f'{bad} problem(s)')
    sys.exit(1 if bad else 0)

if __name__ == '__main__':
    main()
