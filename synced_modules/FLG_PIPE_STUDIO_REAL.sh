#!/data/data/com.termux/files/usr/bin/bash
echo "FLG OS - Launching Real Pipe Studio..."
echo "Blender 4.0.2 + FLG Addon + EGL surfaceless"
proot-distro login ubuntu -- env DISPLAY=:0 blender --enable-addons flg_pipe_studio
