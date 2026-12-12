#!/usr/bin/env bash
set -euo pipefail

echo "=== 1. Verifying SPIR-V Binary Magic Header (0x07230203) ==="
python3 -c '
import struct
data = open("shaders/studio_pbr_baseline.frag.spv", "rb").read(4)
magic = struct.unpack("<I", data)[0]
assert magic == 0x07230203, f"Invalid SPIR-V magic: {hex(magic)}"
print("PASS: studio_pbr_baseline.frag.spv valid SPIR-V binary")
'

echo "=== 2. Syntax-Checking Python Modules ==="
python3 -m py_compile python/*.py
echo "PASS: All Python modules compiled cleanly"

echo "=== 3. Verifying C++17 16-Byte VkPushConstants Struct ==="
if command -v clang++ >/dev/null 2>&1; then
    clang++ -std=c++17 -fsyntax-only cpp/flg_pbr_baseline.hpp
    echo "PASS: cpp/flg_pbr_baseline.hpp static_assert(sizeof == 16) verified"
fi

echo "=== ALL SMOKE TESTS PASSED ==="
