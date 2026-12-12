#!/data/data/com.termux/files/usr/bin/bash
cd "$HOME/FLG-OS/flg-vulkan-forge" || exit 1
export DISPLAY=:0
export SDL_VIDEODRIVER=x11
exec build12-tests/flg_live_game_test
