#!/usr/bin/env python3
import json
import math
import re
import sys
from pathlib import Path

scene_path = Path("build11-tests/scene-edit-test.flgscene.json")
shader_path = Path("build11-tests/flg_live.test.vert")

scene = json.loads(scene_path.read_text())
camera = scene["camera"]
settings = scene["settings"]
objects = [o for o in scene["objects"] if o.get("visible", True)]
materials = {m["id"]: m for m in scene.get("materials", [])}

if not objects:
    raise SystemExit("ERROR: scene has no visible objects")
if len(objects) > 64:
    raise SystemExit("ERROR: scene exceeds 64 visible objects")

def vec3(value, label):
    if not isinstance(value, list) or len(value) < 3:
        raise ValueError(f"{label}: expected three components")
    result = [float(x) for x in value[:3]]
    if not all(math.isfinite(x) for x in result):
        raise ValueError(f"{label}: non-finite component")
    return result

def glsl_vec3(values):
    return "vec3(" + ", ".join(f"{v:.8f}" for v in values) + ")"

positions, scales, rotations, colors, types = [], [], [], [], []

for obj in objects:
    kind = obj.get("type")
    if kind not in ("cube", "plane"):
        raise SystemExit(f"Unsupported object type: {kind}")

    rotation = vec3(obj.get("rotation", [0, 0, 0]), obj["name"] + " rotation")
    if abs(rotation[0]) > 0.0001 or abs(rotation[2]) > 0.0001:
        raise SystemExit(
            f"{obj['name']}: current renderer supports Y-axis rotation only"
        )

    material = materials.get(obj.get("material"))
    if not material:
        raise SystemExit(f"{obj['name']}: material not found")

    color = material.get("base_color", [1, 1, 1, 1])
    positions.append(vec3(obj["position"], obj["name"] + " position"))
    scales.append(vec3(obj["scale"], obj["name"] + " scale"))
    rotations.append(rotation[1])
    colors.append(vec3(color, obj["name"] + " material color"))
    types.append(1 if kind == "plane" else 0)

camera_position = vec3(camera["position"], "camera position")
camera_rotation = vec3(camera.get("rotation", [0, 0, 0]), "camera rotation")
if any(abs(v) > 0.0001 for v in camera_rotation):
    raise SystemExit("Current camera projection requires zero camera rotation")

width = int(settings.get("render_width", 1280))
height = int(settings.get("render_height", 720))
fov = float(camera.get("fov", 60))
near = float(camera.get("near", 0.1))
far = float(camera.get("far", 1000))

if width <= 0 or height <= 0 or not 1 < fov < 179:
    raise SystemExit("Invalid render dimensions or camera FOV")
if near <= 0 or far <= near:
    raise SystemExit("Invalid camera clipping planes")

def replace_array(source, name, glsl_type, values, formatter):
    pattern = (
        rf"const {glsl_type} {name}\[\d+\]\s*=\s*"
        rf"{re.escape(glsl_type)}\[\]\([\s\S]*?\);"
    )
    body = ",\n    ".join(formatter(v) for v in values)
    replacement = (
        f"const {glsl_type} {name}[{len(values)}] = "
        f"{glsl_type}[](\n    {body}\n);"
    )
    result, count = re.subn(pattern, replacement, source, count=1)
    if count != 1:
        raise SystemExit(f"Could not locate shader array: {name}")
    return result

source = shader_path.read_text()
source = replace_array(source, "objectPositions", "vec3", positions, glsl_vec3)
source = replace_array(source, "objectScales", "vec3", scales, glsl_vec3)
source = replace_array(
    source, "objectRotations", "float", rotations,
    lambda v: f"{v:.8f}"
)
source = replace_array(source, "objectColors", "vec3", colors, glsl_vec3)
source = replace_array(
    source, "objectTypes", "int", types,
    lambda v: str(v)
)

source = re.sub(
    r"vec3 cameraRelative = world - vec3\([^;]+\);",
    "vec3 cameraRelative = world - " + glsl_vec3(camera_position) + ";",
    source,
    count=1
)
source = re.sub(
    r"float focal = [^;]+;",
    f"float focal = {1.0 / math.tan(math.radians(fov) / 2):.8f};",
    source,
    count=1
)
source = re.sub(
    r"float aspect = [^;]+;",
    f"float aspect = {width}.0 / {height}.0;",
    source,
    count=1
)
source = re.sub(
    r"float nearPlane = [^;]+;",
    f"float nearPlane = {near:.8f};",
    source,
    count=1
)
source = re.sub(
    r"float farPlane = [^;]+;",
    f"float farPlane = {far:.8f};",
    source,
    count=1
)

if "FLG_SCENE_GENERATED" not in source:
    source = "// FLG_SCENE_GENERATED: source is main.flgscene.json\n" + source

temporary = shader_path.with_suffix(".vert.generated")
temporary.write_text(source)
temporary.replace(shader_path)

print("SCENE:", scene.get("name", "unnamed"))
print("VISIBLE OBJECTS:", len(objects))
for obj in objects:
    print("OBJECT:", obj["name"], "|", obj["type"])
print("CAMERA POSITION:", camera_position)
print("CAMERA FOV:", fov)
print("RENDER SIZE:", f"{width}x{height}")
print("GENERATED:", shader_path)
