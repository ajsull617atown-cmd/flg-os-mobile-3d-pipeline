#!/data/data/com.termux/files/usr/bin/bash

set -u

ROOT="$HOME/FLG-OS/flg-vulkan-forge"
OUT="$ROOT/build13"
TEST="$ROOT/build12-tests"
SCENE="$ROOT/build11-tests/scene-edit-test.flgscene.json"
GENERATOR="$ROOT/build11-tests/flg_scene_shader_build_test.py"
SOURCE="$TEST/flg_live_game_test.cpp"
BINARY="$TEST/flg_live_game_test"

cd "$ROOT" || exit 1

REPORT="$OUT/reports/build13-$(date +%Y%m%d-%H%M%S).txt"
LOG="$OUT/logs/build13.log"

exec > >(tee "$LOG") 2>&1

pass() {
    echo "[PASS] $1"
}

fail() {
    echo "[FAIL] $1"
    echo "BUILD 13 FAILED: $1" | tee "$REPORT"
    exit 1
}

{
    echo "FLG VULKAN FORGE — BUILD 13"
    echo "Date: $(date)"
    echo "Device: Android / Termux"
    echo "GPU target: Turnip Adreno 650"
    echo
} > "$REPORT"

echo "======================================"
echo " FLG VULKAN FORGE — BUILD 13"
echo " AUTOMATED SCENE-TO-VULKAN PIPELINE"
echo "======================================"

# 1. Verify isolated source and scene.
test -f "$SCENE" || fail "Editable scene missing"
test -f "$GENERATOR" || fail "Scene generator missing"
test -f "$SOURCE" || fail "Test renderer source missing"

pass "Build inputs found"

# 2. Preserve current test shader.
cp "$ROOT/build11-tests/flg_live.test.vert" \
   "$OUT/shaders/flg_live.previous.vert" || fail "Shader backup"

# 3. Regenerate scene shader.
echo
echo "[2/7] GENERATING SCENE SHADER"

python "$GENERATOR" || fail "Scene shader generation"

test -s "$ROOT/build11-tests/flg_live.test.vert" || fail "Generated shader empty"

cp "$ROOT/build11-tests/flg_live.test.vert" \
   "$OUT/shaders/flg_live.vert" || fail "Shader copy"

pass "Scene shader generated"

# 4. Compile vertex SPIR-V.
echo
echo "[3/7] COMPILING SPIR-V"

glslangValidator -V -S vert \
  "$OUT/shaders/flg_live.vert" \
  -o "$OUT/shaders/flg_live.vert.spv" \
  || fail "SPIR-V compilation"

pass "SPIR-V compiled"

# 5. Validate SPIR-V.
echo
echo "[4/7] VALIDATING SPIR-V"

spirv-val "$OUT/shaders/flg_live.vert.spv" \
  || fail "SPIR-V validation"

pass "SPIR-V validation"

# 6. Update isolated runtime shader.
echo
echo "[5/7] PREPARING ISOLATED RUNTIME"

cp "$OUT/shaders/flg_live.vert.spv" \
   "$TEST/shaders/flg_live.vert.spv" \
   || fail "Runtime shader installation"

test -s "$TEST/shaders/flg_live.frag.spv" \
  || fail "Fragment shader missing"

pass "Isolated runtime shader installed"

# 7. Recompile isolated renderer.
echo
echo "[6/7] COMPILING VULKAN RENDERER"

clang++ -std=c++17 -O0 -g0 \
  -I"$ROOT/renderer" \
  $(pkg-config --cflags sdl2 vulkan) \
  "$SOURCE" \
  -o "$BINARY" \
  $(pkg-config --libs sdl2 vulkan) \
  || fail "Renderer compilation"

test -x "$BINARY" || fail "Renderer executable missing"

pass "Isolated Vulkan renderer compiled"

# 8. Verify final artifacts.
echo
echo "[7/7] FINAL VERIFICATION"

spirv-val "$TEST/shaders/flg_live.vert.spv" \
  || fail "Installed runtime SPIR-V validation"

sha256sum \
  "$OUT/shaders/flg_live.vert.spv" \
  "$TEST/shaders/flg_live.vert.spv" \
  "$BINARY" >> "$REPORT"

pass "Runtime artifacts verified"

{
    echo
    echo "BUILD 13 RESULT: PASS"
    echo "Scene generation: PASS"
    echo "SPIR-V compilation: PASS"
    echo "SPIR-V validation: PASS"
    echo "Isolated renderer compilation: PASS"
    echo "Runtime shader validation: PASS"
    echo "Production renderer source: untouched"
    echo "Production shader files: untouched"
} | tee -a "$REPORT"

echo
echo "BUILD 13 COMPLETE"
echo "REPORT: $REPORT"
echo "LOG: $LOG"
echo
echo "To launch:"
echo "./build12-tests/run-test.sh"
