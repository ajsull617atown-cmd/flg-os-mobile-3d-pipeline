#!/data/data/com.termux/files/usr/bin/bash
set -u
echo "FLG VULKAN ENVIRONMENT REPORT"
echo "============================="
echo "Model: $(getprop ro.product.model 2>/dev/null || echo unknown)"
echo "ABI: $(getprop ro.product.cpu.abi 2>/dev/null || uname -m)"
echo "Android: $(getprop ro.build.version.release 2>/dev/null || echo unknown)"
for f in "$PREFIX/lib/libvulkan.so" /system/lib64/libvulkan.so \
         /vendor/lib64/libvulkan.so; do
    [ ! -e "$f" ] || ls -l "$f"
done
for t in vulkaninfo glslc glslangValidator; do
    command -v "$t" 2>/dev/null || true
done
