#!/data/data/com.termux/files/usr/bin/bash
set -euo pipefail

if [ "$#" -lt 5 ]; then
    echo "Usage:"
    echo "./record-game-result.sh VARIANT FPS FRAME_MS TEMP VISUAL_SCORE [STUTTERS]"
    exit 2
fi

VARIANT="$1"
FPS="$2"
FRAME_MS="$3"
TEMP="$4"
VISUAL="$5"
STUTTERS="${6:-0}"

python "$HOME/FLG-OS/flg-vulkan-forge/tools/shader_forge.py" record \
    --shader game_scene.frag \
    --variant "$VARIANT" \
    --fps "$FPS" \
    --frame-ms "$FRAME_MS" \
    --temperature "$TEMP" \
    --visual-score "$VISUAL" \
    --stutters "$STUTTERS"

python "$HOME/FLG-OS/flg-vulkan-forge/tools/shader_forge.py" learn
