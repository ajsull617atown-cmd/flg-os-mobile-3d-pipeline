#!/data/data/com.termux/files/usr/bin/bash
set -eu

ROOT="$HOME/FLG-OS/flg-vulkan-forge"
cd "$ROOT"

if [ "$#" -lt 1 ]; then
    echo 'Usage: ./build18/generate-theme.sh "Describe your 3D theme"'
    exit 2
fi

python build18/tools/flg_theme.py generate "$@"
