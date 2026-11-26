import type { Entry, Block } from './clausewitz.ts';

export const SCHEMA_VERSION = 1;

export type PropKind = 'sprite' | 'string' | 'text' | 'number' | 'bool' | 'enum' | 'font' | 'color';
export type SizeMode = 'none' | 'optional' | 'required' | 'maxwh';

export interface PackProp {
  key: string;            // gui key, emitted exactly like this
  label?: string;
  kind: PropKind;
  options?: string[];
  default?: string;
  quote?: boolean;        // force quotes on emit
  group?: string;
}

/** An extra palette card that creates a component with ready-made settings (a panel with a background, a styled button...). */
export interface PackPreset {
  label: string;
  hint?: string;
  category?: string;                 // palette section; defaults to the component's own
  name?: string;                     // default element name
  props: Record<string, string>;     // replaces the component's default props
  cols?: number; rows?: number;      // size in cells
  extra?: string;                    // gui text kept verbatim in the element (for example a background block)
}

export interface Pack {
  id: string;
  label: string;
  category: string;
  guiType: string;        // key in the .gui file (matched case-insensitively)
  container?: boolean;
  palette?: boolean;      // default true; false = import/round-trip only
  sizeMode: SizeMode;
  /** sprite-sized elements that grow and shrink through their `scale` property (the game's iconType has no size) */
  resizeBy?: 'scale';
  props: PackProp[];
  defaults?: { name?: string; cols?: number; rows?: number; props?: Record<string, string> };
  preview?: { renderer: string };
  /** size used for the preview when the element has no sprite to take it from */
  previewSize?: { cols: number; rows: number };
  /** extra palette cards that create this component with preset props (for example a progress bar is an icon with a progress sprite) */
  presets?: PackPreset[];
  // Optional custom emitter, see docs/gui-editor.md (component packs).
  emit?: { template: string };
  source?: 'builtin' | 'user';
}

// Verbatim copy of the original position/size blocks of an off-grid node.
export interface RawBox { position?: Block; size?: Block }

export interface GuiNode {
  id: string;
  type: string;           // pack id, or 'generic'
  guiKey?: string;        // original gui key, used by 'generic' nodes
  name: string;
  col?: number;
  row?: number;
  cols?: number;
  rows?: number;
  offGrid?: boolean;
  raw?: RawBox;
  props: Record<string, string>;
  extra: Entry[];         // unmapped gui entries, emitted verbatim
  children: GuiNode[];
  required?: boolean;     // a native plugin looks this name up
  overlay?: boolean;      // may overlap siblings
  locked?: boolean;       // editor only: this element cannot be selected, moved or deleted until unlocked (its children are not affected)
  comment?: string;       // free note about the element; written as # lines above it in the generated .gui
  hidden?: boolean;       // preview only: not drawn on the stage (the game shows/hides elements at run time)
  sample?: string;        // preview only: text shown instead of the file's text (text a plugin fills in at run time)
}

export interface Screen {
  schema: number;
  name: string;
  grid: { cell: number };
  source?: string;        // relative path of the imported .gui
  roots: GuiNode[];
  guiExtra: Entry[];      // entries inside guiTypes that are not elements (e.g. @variables), emitted first
  fileExtra: Entry[];     // top level entries other than guiTypes
  requiredNames: string[];
  spritePrefix: string;
  export?: { guiPath?: string };   // where the generated .gui goes inside the mod
  view?: { activeRoot?: string; ref?: { x: number; y: number; scale: number; opacity: number } };  // window shown when the project is opened; placement of the reference image over it
  noGuiTypes?: boolean;            // the imported file had no guiTypes block at all (some mods ship empty .gui files)
  warnings?: string[];
}

export function uid(): string {
  return Math.random().toString(36).slice(2, 10);
}

export function emptyScreen(name: string, cell = 8): Screen {
  return {
    schema: SCHEMA_VERSION, name, grid: { cell }, roots: [], guiExtra: [], fileExtra: [],
    requiredNames: [], spritePrefix: 'GFX_nfe_',
  };
}
