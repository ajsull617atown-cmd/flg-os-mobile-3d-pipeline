#!/data/data/com.termux/files/usr/bin/bash
set -Eeuo pipefail

ROOT="$HOME/FLG-OS/flg-vulkan-forge"
PROJECT="$HOME/blender-addons/FLG-PIPE-STUDIO"
GLB="$(find "$PROJECT/builds" -type f -name FLG_Industrial_Test.glb | sort | tail -1)"
OUT="$PROJECT/builds/FORGE_IMPORT_AUDIT_$(date +%Y%m%d_%H%M%S)"
mkdir -p "$OUT"

exec > >(tee "$OUT/AUDIT.txt") 2>&1

echo "===== FLG FORGE GLTF IMPORT AUDIT ====="
echo "Forge: $ROOT"
echo "GLB: ${GLB:-NOT_FOUND}"

echo
echo "===== BUILD SYSTEM FILES ====="
find "$ROOT" -maxdepth 4 -type f \( \
  -name CMakeLists.txt -o -name Makefile -o -name makefile \
  -o -name meson.build -o -name '*.mk' -o -name '*.cmake' \
  -o -name build.ninja \
\) -print 2>/dev/null | head -100

echo
echo "===== SOURCE FILES ====="
find "$ROOT" -maxdepth 4 -type f \( \
  -name '*.cpp' -o -name '*.hpp' -o -name '*.h' \
  -o -name '*.cc' -o -name '*.c' \
\) -print 2>/dev/null | head -160

echo
echo "===== GLTF / IMPORT REFERENCES ====="
grep -RniE \
  'tinygltf|cgltf|fastgltf|Assimp|gltf|GLB|accessor|bufferView|VkVertexInput|VkBuffer|vkCmdDraw|Vertex' \
  "$ROOT" \
  --include='*.cpp' --include='*.hpp' --include='*.h' \
  --include='CMakeLists.txt' --include='Makefile' --include='*.cmake' \
  2>/dev/null | head -240 || true

echo
echo "===== EXECUTABLES ====="
find "$ROOT" -maxdepth 4 -type f -perm -111 -print 2>/dev/null | head -80

echo
echo "===== ROOT DIRECTORY ====="
ls -lah "$ROOT"

echo
echo "===== GLB FILE ====="
if [ -n "$GLB" ] && [ -f "$GLB" ]; then
    ls -lh "$GLB"
    sha256sum "$GLB"
else
    echo "ERROR: GLB not found"
fi

echo
echo "===== AUDIT COMPLETE ====="
echo "REPORT: $OUT/AUDIT.txt"
