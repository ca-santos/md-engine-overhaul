#!/bin/bash
# Builds the map icons of the mod's ship strikes that share the state row with base raids (32x32 DDS): the glyph of a base raid icon (or a drawn one) plus a small badge of the mod's missile icon.
# Usage: make_raid_icons.sh <out dir for the dds> [preview dir]. Needs ImageMagick (magick). Glyph sources are read from the Millennium Dawn workshop folder and the game folder (read only).
set -e
OUT="${1:?out dir}"; PREV="${2:-}"; mkdir -p "$OUT"; [ -n "$PREV" ] && mkdir -p "$PREV"
MD=/Volumes/Secundario/Games/steamapps/workshop/content/394360/2777392649/gfx/interface/military_raids/map_icons
GM="/Volumes/Secundario/Games/steamapps/common/Hearts of Iron IV - Native MD/gfx/interface/military_raids/map_icons"
MK="${MK_BASE_ICON:-/Volumes/Secundario/Games/steamapps/common/Hearts of Iron IV - Native MD/hoi4-new-features/md-expansion/gfx/interface/military_raids/map_icons/raid_mk_ship_missile_strike.dds}"
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
GOLD='#d6b25a'; DARK='#6b5420'
magick "$MK" "$T/badge.png"
# drawn glyphs (64x64 canvas drawn large, reduced to 32x32): ring with four ticks + symbol
RING=(-fill none -stroke "$GOLD" -strokewidth 3 -draw "circle 32,32 32,5" -strokewidth 2 -draw "line 32,0 32,9" -draw "line 32,55 32,64" -draw "line 0,32 9,32" -draw "line 55,32 64,32")
magick -size 64x64 xc:none "${RING[@]}" -strokewidth 3 -draw "line 22,50 29,14" -draw "line 42,50 35,14" -fill "$GOLD" -stroke none -draw "rectangle 24,44 40,47" -draw "rectangle 25,36 39,39" -draw "rectangle 26,28 38,31" -draw "rectangle 27,20 37,23" "$T/rail.png"
magick -size 64x64 xc:none "${RING[@]}" -strokewidth 3 -draw "line 32,18 32,46" -draw "line 24,50 32,34" -draw "line 40,50 32,34" -fill none -draw "arc 22,16 42,36 220,320" -draw "arc 16,10 48,42 220,320" -fill "$GOLD" -stroke none -draw "circle 32,18 32,22" "$T/net.png"
magick "$T/rail.png" -resize 32x32 "$T/rail32.png"; magick "$T/net.png" -resize 32x32 "$T/net32.png"
src_of() { case "$1" in
  infrastructure) echo "$MD/raid_infrastructure_strike.dds";; industrial_complex) echo "$MD/raid_facility_strike.dds";; arms_factory) echo "$MD/raid_metal_production_raid_air.dds";;
  fuel_silo) echo "$MD/raid_fuel_production_storage_raid_air.dds";; dockyard) echo "$GM/raid_type_icon_naval_facility_raid.dds";; rail_way) echo "$T/rail32.png";; internet_station) echo "$T/net32.png";; esac; }
CLASSES="infrastructure industrial_complex arms_factory fuel_silo dockyard rail_way internet_station"
for c in $CLASSES; do
  magick "$(src_of $c)" -resize 28x28 -background none -gravity northwest -extent 32x32 "$T/g_$c.png"
  magick "$T/g_$c.png" \( "$T/badge.png" -resize 16x16 \) -gravity southeast -composite -define dds:compression=none "$OUT/raid_mk_ship_strike_$c.dds"
  if [ -n "$PREV" ]; then magick "$OUT/raid_mk_ship_strike_$c.dds" "$PREV/$c.png"; fi
done
echo "built: $CLASSES"
