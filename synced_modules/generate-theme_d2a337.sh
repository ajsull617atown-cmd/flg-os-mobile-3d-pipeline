#!/data/data/com.termux/files/usr/bin/bash
cd "$HOME/FLG-OS/flg-vulkan-forge" || exit 1
python build19/tools/flg_theme_offline.py "$@"
