#!/data/data/com.termux/files/usr/bin/bash
set -u

ROOT="$HOME/FLG-OS"
FORGE="$ROOT/flg-vulkan-forge"
BIN="$FORGE/renderer/flg_vulkan_runtime"

if [ ! -x "$BIN" ]; then
  echo "FLG Vulkan native runtime is not compiled."
  echo "Run the FLG-OS Build 10 runtime repair script again."
  exit 2
fi

export LD_LIBRARY_PATH="${PREFIX:-/data/data/com.termux/files/usr}/lib:${LD_LIBRARY_PATH:-}"
exec "$BIN"
