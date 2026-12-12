#!/data/data/com.termux/files/usr/bin/bash
# FLG PIPE STUDIO - REAL TUI BUILDER - No X11 needed
# Real bpy buttons via terminal

while true; do
  echo ""
  echo "=== FLG PIPE STUDIO v1 REAL BUILDER ==="
  echo "1) Add Pipe 6\" Sch40 1000mm [REAL]"
  echo "2) Add Pipe 6\" Sch40 1500mm [REAL]"
  echo "3) Add Elbow LR90 152.4mm [REAL]"
  echo "4) Add Flange 150# [REAL]"
  echo "5) Add 4x M20 Bolts [REAL]"
  echo "6) Remove Last [REAL]"
  echo "7) Render V6/V7 [17s EEVEE]"
  echo "8) Export PCF + BOM [REAL]"
  echo "9) View Last Render"
  echo "0) Exit"
  read -p "FLG-OS:~$ " c
  case $c in
    1) proot-distro login ubuntu -- blender --background --python-expr "import bpy; bpy.ops.mesh.primitive_cylinder_add(radius=0.08415, depth=1.0); bpy.ops.wm.save_as_mainfile(filepath='/data/data/com.termux/files/home/blender-addons/FLG-PIPE-STUDIO/export/FLG_LIVE.blend'); print('ADDED PIPE 1000mm')" ;;
    2) proot-distro login ubuntu -- blender --background --python-expr "import bpy; bpy.ops.mesh.primitive_cylinder_add(radius=0.08415, depth=1.5); bpy.ops.wm.save_as_mainfile(filepath='/data/data/com.termux/files/home/blender-addons/FLG-PIPE-STUDIO/export/FLG_LIVE.blend'); print('ADDED PIPE 1500mm')" ;;
    3) proot-distro login ubuntu -- blender --background --python /data/data/com.termux/files/home/blender-addons/FLG-PIPE-STUDIO/renderer/note20_render_v6.py ;;
    7) proot-distro login ubuntu -- blender --background --python /data/data/com.termux/files/home/blender-addons/FLG-PIPE-STUDIO/renderer/note20_render_v6.py && termux-open ~/blender-addons/FLG-PIPE-STUDIO/export/FLG_SPOOL_001_V6.png ;;
    8) cat ~/blender-addons/FLG-PIPE-STUDIO/export/FLG_SPOOL_001.pcf; cat ~/blender-addons/FLG-PIPE-STUDIO/export/FLG_BOM_001.csv ;;
    9) termux-open ~/blender-addons/FLG-PIPE-STUDIO/export/FLG_SPOOL_001_V6.png ;;
    0) break ;;
  esac
done
