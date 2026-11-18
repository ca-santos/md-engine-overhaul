#!/bin/bash
# Refreshes the files this submod REPLACES from a Millennium Dawn checkout that contains the missile VLS changes.
# Usage: ./sync.sh /path/to/Millennium-Dawn
set -euo pipefail
MD="${1:?usage: ./sync.sh /path/to/Millennium-Dawn}"; HERE="$(cd "$(dirname "$0")" && pwd)"
for f in common/units/MD_missile_units.txt common/units/equipment/modules/MD_ship_modules.txt interface/naviesview.gui interface/airselectionview.gui interface/mk_picker.gfx localisation/english/MD_air_missile_ui_l_english.yml; do
  cp "$MD/$f" "$HERE/$f" && echo "synced $f"
done
echo "done. Compare with the base mod after every base mod update: these files replace the base files of the same path."
