import { findNode } from '../../core/tree.ts';
import { moveIntoPreviousContainer, moveOutOfParent, reorderSelected, ungroup, useStore } from './store.ts';

/** Layer order of the selected elements: later in the list is drawn on top. */
export function OrderButtons() {
  const n = useStore((s) => s.selection.length);
  const off = n === 0;
  return (
    <span className="btngroup" role="group" aria-label="Layer order">
      <button disabled={off} onClick={() => reorderSelected('front')} title="Bring to front: draw last, on top of everything in its container (⇧⌘])">⤒</button>
      <button disabled={off} onClick={() => reorderSelected('forward')} title="Bring forward: one step towards the top (⌘])">↑</button>
      <button disabled={off} onClick={() => reorderSelected('backward')} title="Send backward: one step towards the bottom (⌘[)">↓</button>
      <button disabled={off} onClick={() => reorderSelected('back')} title="Send to back: draw first, under everything in its container (⇧⌘[)">⤓</button>
    </span>
  );
}

/** Take elements out of a container or put them into the container before them, without moving them on screen. */
export function NestButtons() {
  const selection = useStore((s) => s.selection);
  const screen = useStore((s) => s.screen);
  const off = selection.length === 0;
  const single = selection.length === 1 ? findNode(screen.roots, selection[0]) : undefined;
  return (
    <span className="btngroup" role="group" aria-label="Containers">
      <button disabled={off} onClick={() => moveOutOfParent()} title="Move out of its container (it stays where it is on screen)">⇤ out</button>
      <button disabled={off} onClick={() => moveIntoPreviousContainer()} title="Move into the container drawn just before it (it stays where it is on screen)">⇥ into</button>
      {single && single.children.length > 0 && <button onClick={() => ungroup(single.id)} title="Remove this container but keep everything inside it, in place">Ungroup</button>}
    </span>
  );
}
