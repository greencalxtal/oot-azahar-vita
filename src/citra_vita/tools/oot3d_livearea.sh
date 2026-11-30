#!/usr/bin/env bash
# Builds the Ocarina of Time 3D edition's bubble and LiveArea from three images, in any format
# ffmpeg reads:
#
#   IN/bubble.*      -> OUT/icon0.png                       128x128 (shown as a circle)
#   IN/background.*  -> OUT/livearea/contents/bg.png        840x500
#   IN/start.*       -> OUT/livearea/contents/startup.png   280x158 (the gate)
#
#   bash oot3d_livearea.sh [IN] [OUT]     # default: ../sce_sys_oot3d/src -> ../sce_sys_oot3d
#
# Each image is scaled to its height and cropped to its width (the bubble: a square cut from
# the original first). The crops: BG_X and START_X (left edge, in the scaled image) and
# BUBBLE_CROP (w:h:x:y in the original). The output is 8-bit palette PNG, what the Vita takes.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
IN="${1:-$HERE/../sce_sys_oot3d/src}"
OUT="${2:-$HERE/../sce_sys_oot3d}"
: "${BG_X:=60}" "${START_X:=36}" "${BUBBLE_CROP:=1400:1400:1:9}"

pick() {  # the first IN/<name>.*
    local f
    for f in "$IN/$1".*; do [ -f "$f" ] && { echo "$f"; return; }; done
    echo "missing $IN/$1.*" >&2
    exit 1
}

pal8() {  # input, filter, output
    ffmpeg -v error -y -i "$1" -frames:v 1 -filter_complex \
        "[0]$2,format=rgb24,split[a][b];[a]palettegen=max_colors=256:reserve_transparent=0[p];[b][p]paletteuse=dither=sierra2_4a" \
        -pix_fmt pal8 "$3"
    echo "$3"
}

mkdir -p "$OUT/livearea/contents"
pal8 "$(pick bubble)" "crop=$BUBBLE_CROP,scale=128:128:flags=lanczos" "$OUT/icon0.png"
pal8 "$(pick background)" "scale=-2:500:flags=lanczos,crop=840:500:$BG_X:0" \
    "$OUT/livearea/contents/bg.png"
pal8 "$(pick start)" "scale=-2:158:flags=lanczos,crop=280:158:$START_X:0" \
    "$OUT/livearea/contents/startup.png"
cat > "$OUT/livearea/contents/template.xml" <<'EOF'
<?xml version="1.0" encoding="utf-8"?>

<livearea style="a1" format-ver="01.00" content-rev="1">
  <livearea-background>
    <image>bg.png</image>
  </livearea-background>

  <gate>
    <startup-image>startup.png</startup-image>
  </gate>
</livearea>
EOF
