#!/data/data/com.termux/files/usr/bin/bash
set -e

if [ $# -eq 0 ]; then
    echo "Usage: ~/FLG-OS/blender_render.sh <blender_args...>"
    echo "Example: ~/FLG-OS/blender_render.sh -b /sdcard/scene.blend -o /sdcard/render_ -f 1"
    exit 1
fi

# 1. Check Note 20 Ultra thermal (<38°C) and battery (>12%) guardrails first
DECISION=$(python3 ~/FLG-OS/flg_scheduler.py batch 7 | python3 -c "import sys,json; d=json.load(sys.stdin); print(d['decision'])")
if [ "$DECISION" = "PAUSE_THERMAL_COOLDOWN" ] || [ "$DECISION" = "POWER_SAVER_TINY_ONLY" ]; then
    echo "[BLOCKED by flg_scheduler] $DECISION — let device cool below 38°C or plug in above 12%."
    exit 1
fi

# 2. Run Blender cleanly inside Ubuntu proot-distro with --shared-tmp so /sdcard & /tmp paths match
proot-distro login ubuntu --shared-tmp -- bash -c "
  LIBGL_ALWAYS_SOFTWARE=1 MESA_GL_VERSION_OVERRIDE=4.3 xvfb-run -a blender --factory-startup \"\$@\"
" -- "$@"
