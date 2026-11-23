import { existsSync, readFileSync } from 'node:fs';
import { basename, join, resolve, dirname } from 'node:path';
import { TOOL_ROOT } from './assets.ts';

export interface SourceRoot { dir: string; label: string }

export interface Config {
  gameRoot: string;
  /** lookup roots, lowest priority first: the game, then mods, then the submod (like the game loading them) */
  roots: string[];
  /** a short name for each root, same order, shown next to sprites and screens */
  sources: SourceRoot[];
  submodRoot: string;
  outDir: string;
  port: number;
  /** imported elements whose name starts with one of these are locked as "required by plugin" */
  requiredPrefixes: string[];
}

function findGameRoot(): string {
  if (process.env.HOI4_ROOT) return resolve(process.env.HOI4_ROOT);
  let d = TOOL_ROOT;
  for (let i = 0; i < 8; i++) {
    if (existsSync(join(d, 'interface', 'core.gfx'))) return d;
    const up = dirname(d);
    if (up === d) break;
    d = up;
  }
  throw new Error('game folder not found; set HOI4_ROOT or config.json gameRoot');
}

/** `name="..."` of a mod's descriptor.mod, or the folder name. */
function modLabel(dir: string): string {
  try {
    const m = /^\s*name\s*=\s*"([^"]+)"/m.exec(readFileSync(join(dir, 'descriptor.mod'), 'utf8'));
    if (m) return m[1].replace(/^Millennium Dawn.*$/i, 'Millennium Dawn');
  } catch { /* no descriptor */ }
  return basename(dir);
}

// Steam Workshop id of Millennium Dawn: A Modern Day Mod
const MD_WORKSHOP_ID = '2777392649';

export function loadConfig(): Config {
  const file = join(TOOL_ROOT, 'config.json');
  const user = existsSync(file) ? JSON.parse(readFileSync(file, 'utf8')) : {};
  const gameRoot = user.gameRoot ? resolve(user.gameRoot) : findGameRoot();
  // GUI_EDITOR_SUBMOD lets the tests point the editor at a temporary folder: they must never write into the real submod
  const submodRoot = process.env.GUI_EDITOR_SUBMOD ? resolve(process.env.GUI_EDITOR_SUBMOD) : user.submodRoot ? resolve(user.submodRoot) : join(TOOL_ROOT, '..', '..', 'submod-missile-vls');

  // mods whose interface the editor can use (read only): Millennium Dawn from the Steam Workshop if installed, plus extraRoots
  const mods: string[] = [];
  if (user.autoDetectMods !== false) {
    const md = join(gameRoot, '..', '..', 'workshop', 'content', '394360', MD_WORKSHOP_ID);
    if (existsSync(join(md, 'descriptor.mod'))) mods.push(resolve(md));
  }
  for (const p of user.extraRoots ?? []) { const r = resolve(p); if (existsSync(r) && !mods.includes(r)) mods.push(r); }

  const sources: SourceRoot[] = [
    { dir: gameRoot, label: 'Game' },
    ...mods.map((dir) => ({ dir, label: modLabel(dir) })),
    ...(existsSync(submodRoot) ? [{ dir: submodRoot, label: 'Submod' }] : []),
  ];
  return {
    gameRoot, submodRoot, sources,
    roots: sources.map((s) => s.dir),
    outDir: process.env.GUI_EDITOR_OUT ? resolve(process.env.GUI_EDITOR_OUT) : user.outDir ? resolve(user.outDir) : join(TOOL_ROOT, 'out'),
    port: Number(process.env.GUI_EDITOR_PORT) || user.port || 5174,
    requiredPrefixes: user.requiredPrefixes ?? ['mk_'],
  };
}
