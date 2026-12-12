#!/data/data/com.termux/files/usr/bin/bash
set -eu

cd "$HOME/FLG-OS/flg-vulkan-forge"

export DISPLAY="${DISPLAY:-:0}"
export SDL_VIDEODRIVER=x11
export LD_LIBRARY_PATH="$PREFIX/lib:${LD_LIBRARY_PATH:-}"

if ! test -S "$TMPDIR/.X11-unix/X0"; then
  if ! pgrep -f 'termux-x11 :0' >/dev/null 2>&1; then
    termux-x11 :0 -ac >/dev/null 2>&1 &
    sleep 2
  fi
fi

if ! test -S "$TMPDIR/.X11-unix/X0"; then
  echo "Termux:X11 display :0 is unavailable."
  echo "Open Termux:X11, then run this launcher again."
  exit 1
fi

if ! test -x renderer/flg_live_game; then
  echo "Renderer binary missing or not executable."
  exit 1
fi

exec renderer/flg_live_game
