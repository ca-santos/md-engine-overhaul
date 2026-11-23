// Paradox localisation (.yml): `key:0 "text"`. Only what the editor needs to show real texts.
export function parseLoc(src: string): Map<string, string> | null {
  const out = new Map<string, string>();
  let header = false;
  for (const raw of src.replace(/^﻿/, '').split(/\r?\n/)) {
    const line = raw.trim();
    if (!line || line.startsWith('#')) continue;
    if (!header) { if (line !== 'l_english:') return null; header = true; continue; }
    const m = /^([^\s:#"]+):\d*\s+"(.*)"\s*(?:#.*)?$/.exec(line);
    if (m) out.set(m[1], m[2].replace(/\\"/g, '"'));
  }
  return header ? out : null;
}

/** What the game would show: colour codes dropped, \n turned into a line break. */
export function displayLoc(s: string): string {
  return s.replace(/§./g, '').replace(/\\n/g, '\n');
}
