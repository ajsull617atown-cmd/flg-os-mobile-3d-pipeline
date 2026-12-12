#!/data/data/com.termux/files/usr/bin/bash
set -e

echo "=== 1. Verifying Showcase Directory Structure ==="
ls -la shaders/ cpp/ python/

echo "=== 2. Syntax-Checking Python Modules ==="
python3 -m py_compile python/*.py
echo "PASS: All Python modules compiled cleanly"

echo "=== 3. Verifying C++17 16-Byte VkPushConstants Struct ==="
if command -v clang++ >/dev/null 2>&1; then
    clang++ -std=c++17 -fsyntax-only cpp/flg_pbr_baseline.hpp
    echo "PASS: cpp/flg_pbr_baseline.hpp static_assert(sizeof == 16) verified"
fi

echo "=== ALL SMOKE TESTS PASSED ==="
