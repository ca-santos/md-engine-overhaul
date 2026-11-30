#!/usr/bin/env python3
"""Make 2D unit icons for the companies of a submod.

For every entry of "icons" in submods/<slug>/submod.json: copy a base counter (DDS), draw a short label on it
with ImageMagick and write the result as DDS into submods/<slug>/additions/gfx/... ; then write the
SpriteType entries into submods/<slug>/additions/interface/<slug>_icons.gfx.

Usage: python3 tools/submod_icons.py <slug> [--base <folder>]
Needs ImageMagick (`magick`) with DDS support. Idempotent: rewrites the same files.
"""
import argparse
import json
import subprocess
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import submod  # noqa: E402

FONT = "/System/Library/Fonts/Supplemental/Arial Bold.ttf"


def main(argv=None):
    ap = argparse.ArgumentParser()
    ap.add_argument("slug")
    ap.add_argument("--base")
    args = ap.parse_args(argv)
    base = submod.find_base(args.base)
    d = submod.sub_dir(args.slug)
    manifest = json.loads((d / "submod.json").read_text(encoding="utf-8"))
    add = d / "additions"
    lines = []
    with tempfile.TemporaryDirectory() as tmp:
        for ic in manifest.get("icons", []):
            key, label = ic["key"], ic["label"]
            src = base / ic["from"]
            if not src.is_file():  # an art file that only the workshop copy has
                src = d / "source" / ic["from"]
            rel = f"gfx/interface/counters/divisions_large/{key}.dds"
            dst = add / rel
            dst.parent.mkdir(parents=True, exist_ok=True)
            png = Path(tmp) / f"{key}.png"
            subprocess.run(["magick", str(src), str(png)], check=True)
            subprocess.run(["magick", str(png), "-gravity", "south", "-fill", "white", "-stroke", "black",
                            "-strokewidth", "1", "-font", FONT, "-pointsize", str(ic.get("pointsize", 16)),
                            "-annotate", "+0+4", label, "-define", "dds:compression=dxt5", str(dst)], check=True)
            lines.append(f'\tSpriteType = {{ name = "GFX_unit_{key}_icon_medium" texturefile = "{rel}" noOfFrames = 2 }}')
            print(f"icon {key}: from {ic['from']} label {label}")
    gfx = add / "interface" / f"{args.slug}_icons.gfx"
    gfx.parent.mkdir(parents=True, exist_ok=True)
    gfx.write_text("spriteTypes = {\n" + "\n".join(lines) + "\n}\n", encoding="utf-8")
    print(f"wrote {gfx}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
