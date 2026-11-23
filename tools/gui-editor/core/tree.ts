import type { GuiNode } from './model.ts';

export function walk(nodes: GuiNode[], fn: (n: GuiNode, parent: GuiNode | null, depth: number) => void, parent: GuiNode | null = null, depth = 0): void {
  for (const n of nodes) {
    fn(n, parent, depth);
    walk(n.children, fn, n, depth + 1);
  }
}

export function findNode(nodes: GuiNode[], id: string): GuiNode | undefined {
  for (const n of nodes) {
    if (n.id === id) return n;
    const c = findNode(n.children, id);
    if (c) return c;
  }
  return undefined;
}

// Structural-sharing update: only the path to the changed node is copied.
export function updateNode(nodes: GuiNode[], id: string, fn: (n: GuiNode) => GuiNode | null): GuiNode[] {
  let changed = false;
  const out: GuiNode[] = [];
  for (const n of nodes) {
    if (n.id === id) {
      changed = true;
      const r = fn(n);
      if (r) out.push(r);
      continue;
    }
    const kids = updateNode(n.children, id, fn);
    if (kids !== n.children) { changed = true; out.push({ ...n, children: kids }); } else out.push(n);
  }
  return changed ? out : nodes;
}

export function cloneNode(n: GuiNode, fresh: () => string): GuiNode {
  return { ...n, id: fresh(), props: { ...n.props }, extra: structuredClone(n.extra), raw: n.raw ? structuredClone(n.raw) : undefined, children: n.children.map((c) => cloneNode(c, fresh)) };
}
