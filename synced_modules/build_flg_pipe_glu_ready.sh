#!/data/data/com.termux/files/usr/bin/bash
set -Eeuo pipefail

ROOT="$HOME/blender-addons/FLG-PIPE-STUDIO"
FORGE="$HOME/FLG-OS/flg-vulkan-forge"
STAMP="$(date +%Y%m%d_%H%M%S)"
BUILD="$ROOT/builds/GLU_$STAMP"
RENDER="$ROOT/renderer"

mkdir -p "$ROOT" "$BUILD" "$ROOT/logs" \
  "$ROOT/export" "$ROOT/glu"

LOG="$ROOT/logs/GLU_$STAMP.log"
exec > >(tee -a "$LOG") 2>&1

echo "================================================"
echo " FLG PIPE STUDIO -> GLU PREPARATION"
echo " BUILD: $STAMP"
echo "================================================"

# 1. Preserve original renderer scripts.
mkdir -p "$BUILD/originals"

for f in "$RENDER"/note20_render*.py; do
    [ -f "$f" ] || continue
    cp -p "$f" "$BUILD/originals/"
    echo "PRESERVED: $(basename "$f")"
done

# 2. Locate Blender.
BLENDER=""
BLENDER_MODE="UNAVAILABLE"
DISTRO=""

if command -v blender >/dev/null 2>&1; then
    BLENDER="$(command -v blender)"
    BLENDER_MODE="TERMUX"
fi

if [ -z "$BLENDER" ]; then
    for d in ubuntu debian; do
        if command -v proot-distro >/dev/null 2>&1; then
            if proot-distro login "$d" -- \
                sh -lc 'command -v blender' \
                >/dev/null 2>&1; then
                DISTRO="$d"
                BLENDER_MODE="PROOT"
                break
            fi
        fi
    done
fi

if [ -z "$BLENDER" ]; then
    for base in \
        "$HOME" \
        "$PREFIX/var/lib/proot-distro/installed-rootfs"; do
        [ -d "$base" ] || continue
        FOUND="$(find "$base" -maxdepth 8 \
            -type f -name blender -perm -111 \
            2>/dev/null | head -1 || true)"
        if [ -n "$FOUND" ]; then
            BLENDER="$FOUND"
            BLENDER_MODE="FOUND_EXECUTABLE"
            break
        fi
    done
fi

echo
echo "BLENDER DISCOVERY: $BLENDER_MODE"
echo "BLENDER PATH: ${BLENDER:-NOT FOUND}"
echo "PROOT DISTRO: ${DISTRO:-NONE}"

# 3. Generate unified render launcher.
cat > "$ROOT/flg-pipe-render.sh" <<'LAUNCH'
#!/data/data/com.termux/files/usr/bin/bash
set -Eeuo pipefail

ROOT="$HOME/blender-addons/FLG-PIPE-STUDIO"
SCRIPT="${1:-$ROOT/renderer/note20_render_v6.py}"

if [ ! -f "$SCRIPT" ]; then
    echo "ERROR: Render script missing: $SCRIPT"
    exit 2
fi

if [ -n "${FLG_BLENDER_BIN:-}" ] &&
   [ -x "$FLG_BLENDER_BIN" ]; then
    exec "$FLG_BLENDER_BIN" -b --python "$SCRIPT"
fi

if command -v blender >/dev/null 2>&1; then
    exec blender -b --python "$SCRIPT"
fi

if command -v proot-distro >/dev/null 2>&1; then
    for distro in ubuntu debian; do
        if proot-distro login "$distro" -- \
           sh -lc 'command -v blender' >/dev/null 2>&1; then
            exec proot-distro login "$distro" -- \
                blender -b --python "$SCRIPT"
        fi
    done
fi

echo "BLENDER UNAVAILABLE"
echo "Install or expose Blender before rendering."
echo "Set FLG_BLENDER_BIN to its executable if available."
exit 127
LAUNCH

chmod +x "$ROOT/flg-pipe-render.sh"

# 4. Audit all existing Python scripts.
echo
echo "===== PYTHON SOURCE AUDIT ====="

python - "$RENDER" "$BUILD" <<'PY'
import ast
import pathlib
import sys

renderer = pathlib.Path(sys.argv[1])
build = pathlib.Path(sys.argv[2])

report = []
for path in sorted(renderer.glob("note20_render*.py")):
    try:
        source = path.read_text()
        ast.parse(source)
        status = "PYTHON_SYNTAX_OK"
        errors = ""
    except Exception as exc:
        status = "SYNTAX_ERROR"
        errors = str(exc)

    report.append((path.name, status, errors))
    print(f"{path.name}: {status} {errors}")

with (build / "python_audit.tsv").open("w") as f:
    f.write("FILE\tSTATUS\tERROR\n")
    for row in report:
        f.write("\t".join(row) + "\n")
PY

# 5. Create GLU interchange contract.
cat > "$ROOT/glu/GLU_INTERCHANGE.md" <<'DOC'
# FLG GLU Interchange Contract

Purpose: Blender-generated scene assets to FLG Vulkan Forge.

Preferred interchange:
- GLB: primary packaged scene format.
- glTF: secondary scene format.
- PNG/JPEG: texture assets.
- JSON: scene metadata and import manifest.

Required validation before Vulkan integration:
1. GLB/glTF file exists and is nonempty.
2. JSON structure parses.
3. Asset buffers and image references resolve.
4. Mesh primitives and vertex attributes are inspected.
5. Indices and accessor ranges are valid.
6. Materials and texture references are recorded.
7. Coordinate-system conversion is explicit.
8. No unsupported feature is silently discarded.

Do not mark an import successful merely because a file exists.

Renderer integration must preserve:
- vertex positions
- normals
- UV coordinates
- indices
- material assignments
- object transforms
- camera data
- texture references

GLU status must distinguish:
SOURCE_READY
BLENDER_READY
EXPORT_READY
ASSET_VALIDATED
VULKAN_IMPORT_READY
RUNTIME_RENDER_VERIFIED
DOC

# 6. Generate GLU asset validator.
cat > "$ROOT/glu/validate_gltf.py" <<'PY'
#!/usr/bin/env python3
import json
import pathlib
import sys

def validate(path):
    p = pathlib.Path(path)
    result = {
        "file": str(p),
        "exists": p.is_file(),
        "size": p.stat().st_size if p.is_file() else 0,
        "valid": False,
        "issues": []
    }

    if not p.is_file():
        result["issues"].append("FILE_MISSING")
        return result

    if p.stat().st_size == 0:
        result["issues"].append("EMPTY_FILE")
        return result

    if p.suffix.lower() == ".gltf":
        try:
            data = json.loads(p.read_text())
            if "asset" not in data:
                result["issues"].append("MISSING_ASSET_METADATA")
            if "scenes" not in data:
                result["issues"].append("MISSING_SCENES")
            if "nodes" not in data:
                result["issues"].append("MISSING_NODES")
            if "meshes" not in data:
                result["issues"].append("MISSING_MESHES")
            result["valid"] = not result["issues"]
        except Exception as exc:
            result["issues"].append("JSON_ERROR: " + str(exc))

    elif p.suffix.lower() == ".glb":
        try:
            with p.open("rb") as f:
                header = f.read(12)
            if len(header) != 12:
                raise ValueError("Incomplete GLB header")
            magic, version, length = (
                int.from_bytes(header[0:4], "little"),
                int.from_bytes(header[4:8], "little"),
                int.from_bytes(header[8:12], "little")
            )
            if magic != 0x46546C67:
                raise ValueError("Invalid GLB magic")
            if version != 2:
                raise ValueError("Unsupported GLB version")
            if length != p.stat().st_size:
                raise ValueError("GLB length mismatch")
            result["valid"] = True
            result["glb_version"] = version
        except Exception as exc:
            result["issues"].append(str(exc))
    else:
        result["issues"].append("UNSUPPORTED_EXTENSION")

    return result

if __name__ == "__main__":
    if len(sys.argv) < 2:
        print("Usage: validate_gltf.py asset.glb|asset.gltf")
        sys.exit(2)

    result = validate(sys.argv[1])
    print(json.dumps(result, indent=2))
    sys.exit(0 if result["valid"] else 1)
PY

# 7. Inspect Forge for existing GLTF/GLB support.
echo
echo "===== FORGE IMPORT CAPABILITY AUDIT ====="

mkdir -p "$BUILD/forge_audit"

if [ -d "$FORGE" ]; then
    grep -RniE \
      'tinygltf|cgltf|fastgltf|Assimp|glTF|GLTF|GLB|gltf' \
      "$FORGE" \
      --include='*.cpp' --include='*.hpp' \
      --include='*.h' --include='CMakeLists.txt' \
      2>/dev/null \
      | head -150 \
      > "$BUILD/forge_audit/import_references.txt" || true

    cat "$BUILD/forge_audit/import_references.txt"

    echo
    echo "Existing Forge build directories:"
    find "$FORGE" -maxdepth 2 -type d \
      \( -name build -o -name build22 -o -name bin \) \
      2>/dev/null | head -30
else
    echo "FORGE DIRECTORY MISSING"
fi

# 8. Blender capability verification.
echo
echo "===== BLENDER CAPABILITY TEST ====="

BLENDER_TEST="NOT_RUN"

if [ "$BLENDER_MODE" = "TERMUX" ]; then
    if blender -b --python-expr \
      'import bpy; print("BLENDER_VERSION", bpy.app.version_string); print("GLTF_EXPORT_OPERATOR", hasattr(bpy.ops.export_scene, "gltf"))' \
      2>&1 | tee "$BUILD/blender_test.txt"; then
        BLENDER_TEST="EXECUTED"
    else
        BLENDER_TEST="FAILED"
    fi

elif [ "$BLENDER_MODE" = "PROOT" ]; then
    if proot-distro login "$DISTRO" -- \
      blender -b --python-expr \
      'import bpy; print("BLENDER_VERSION", bpy.app.version_string); print("GLTF_EXPORT_OPERATOR", hasattr(bpy.ops.export_scene, "gltf"))' \
      2>&1 | tee "$BUILD/blender_test.txt"; then
        BLENDER_TEST="EXECUTED"
    else
        BLENDER_TEST="FAILED"
    fi
else
    echo "Blender not available. Export capability remains unverified."
fi

# 9. Readiness report.
cat > "$BUILD/GLU_READINESS.txt" <<REPORT
FLG PIPE STUDIO GLU READINESS
Build: $STAMP

Project: $ROOT
Forge: $FORGE

Blender mode: $BLENDER_MODE
Blender executable: ${BLENDER:-NOT FOUND}
Proot distro: ${DISTRO:-NONE}
Blender test: $BLENDER_TEST

Python audit: $BUILD/python_audit.tsv
Forge audit: $BUILD/forge_audit/import_references.txt

Original renderer scripts:
$(find "$BUILD/originals" -maxdepth 1 -type f -printf '%f\n' 2>/dev/null)

STATUS:
SOURCE_PRESERVED
LAUNCHER_CREATED
INTERCHANGE_CONTRACT_CREATED
GLTF_VALIDATOR_CREATED

Export and Vulkan import are NOT certified until tested
with a real Blender export and actual Forge runtime import.
REPORT

cp "$BUILD/GLU_READINESS.txt" "$ROOT/GLU_READINESS.txt"

echo
echo "================================================"
echo " GLU PREPARATION COMPLETE"
echo "================================================"
cat "$ROOT/GLU_READINESS.txt"
echo
echo "RENDER LAUNCHER:"
echo "$ROOT/flg-pipe-render.sh"
echo
echo "GLTF VALIDATOR:"
echo "$ROOT/glu/validate_gltf.py"
echo
echo "BUILD:"
echo "$BUILD"
echo "LOG:"
echo "$LOG"
