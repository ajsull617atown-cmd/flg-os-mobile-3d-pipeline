#!/data/data/com.termux/files/usr/bin/bash
cd "$HOME/FLG-OS/flg-vulkan-forge" || exit 1
BIN="build19/flg_live_game_build19"
SCENE="$PWD/build19/themes/flg-ai-theme.flgscene.json"

if [ ! -x "$BIN" ]; then
  echo "Build19 renderer binary not compiled yet."
  exit 1
fi

if [ ! -f "$SCENE" ]; then
  echo "Theme scene missing."
  exit 1
fi

if pgrep -f '[f]lg_live_game_build19' >/dev/null; then
  echo "Build19 renderer already running."
  exit 0
fi

export FLG_SCENE_PATH="$SCENE"
export DISPLAY=:0
export SDL_VIDEODRIVER=x11
exec "$BIN"
