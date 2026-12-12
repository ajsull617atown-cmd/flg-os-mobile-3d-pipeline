#!/data/data/com.termux/files/usr/bin/bash
set -eu

ROOT="$HOME/FLG-OS/flg-vulkan-forge"
cd "$ROOT"

SCENE="${1:-$ROOT/build18/themes/flg-ai-theme.flgscene.json}"
BIN="$ROOT/build18/flg_live_game_build18"

if [ ! -x "$BIN" ]; then
    echo "Build 18 renderer executable missing."
    exit 1
fi

if [ ! -f "$SCENE" ]; then
    echo "Theme scene not found: $SCENE"
    exit 1
fi

if pgrep -f '[f]lg_live_game_build18' >/dev/null; then
    echo "Build 18 renderer already running."
    exit 1
fi

export FLG_SCENE_PATH="$SCENE"
export DISPLAY=:0
export SDL_VIDEODRIVER=x11

exec "$BIN"
