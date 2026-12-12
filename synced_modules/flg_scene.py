#!/usr/bin/env python
import argparse
import json
import math
import sys
import uuid
from pathlib import Path

DEFAULT = Path(__file__).resolve().parents[1] / "projects/main.flgscene.json"

def load(path):
    p = Path(path)
    data = json.loads(p.read_text())
    if data.get("format") != "flgscene-1":
        raise ValueError("Unsupported scene format")
    return data

def save(path, data):
    p = Path(path)
    p.parent.mkdir(parents=True, exist_ok=True)
    tmp = p.with_suffix(p.suffix + ".tmp")
    tmp.write_text(json.dumps(data, indent=2) + "\n")
    tmp.replace(p)

def validate(data):
    errors = []
    ids = set()
    materials = {m.get("id") for m in data.get("materials", [])}

    for key in ("position", "rotation", "scale"):
        for obj in data.get("objects", []):
            value = obj.get(key)
            if not isinstance(value, list) or len(value) != 3:
                errors.append(f"{obj.get('name','?')}: invalid {key}")
                continue
            if not all(isinstance(x, (int, float)) and math.isfinite(x) for x in value):
                errors.append(f"{obj.get('name','?')}: non-finite {key}")

    for obj in data.get("objects", []):
        oid = obj.get("id")
        if not oid or oid in ids:
            errors.append(f"Missing or duplicate object ID: {oid}")
        ids.add(oid)
        if obj.get("material") and obj["material"] not in materials:
            errors.append(f"{obj.get('name')}: missing material {obj['material']}")
        if obj.get("type") not in ("cube", "sphere", "plane", "mesh", "empty"):
            errors.append(f"{obj.get('name')}: unsupported object type")

    for mat in data.get("materials", []):
        color = mat.get("base_color", [])
        if len(color) != 4 or not all(isinstance(v, (int,float)) for v in color):
            errors.append(f"{mat.get('name')}: invalid base_color")

    return errors

def find_object(data, name):
    for obj in data["objects"]:
        if obj["id"] == name or obj["name"] == name:
            return obj
    raise ValueError(f"Object not found: {name}")

def cmd_status(args):
    data = load(args.scene)
    errors = validate(data)
    print(f"Scene: {data.get('name')}")
    print(f"Objects: {len(data.get('objects', []))}")
    print(f"Materials: {len(data.get('materials', []))}")
    print(f"Animation tracks: {len(data.get('animation', {}).get('tracks', []))}")
    print(f"Camera: {data.get('camera', {}).get('name')}")
    print("Validation:", "PASS" if not errors else "FAIL")
    for e in errors:
        print("ERROR:", e)
    if errors:
        raise SystemExit(2)

def cmd_list(args):
    data = load(args.scene)
    for obj in data["objects"]:
        print(f"{obj['id']:20} {obj['type']:8} {obj['name']}")

def cmd_add(args):
    data = load(args.scene)
    if args.name in [o["name"] for o in data["objects"]]:
        raise ValueError("An object with that name already exists")
    obj = {
        "id": "obj_" + uuid.uuid4().hex[:12],
        "name": args.name,
        "type": args.type,
        "position": args.position,
        "rotation": args.rotation,
        "scale": args.scale,
        "material": args.material,
        "visible": True
    }
    data["objects"].append(obj)
    save(args.scene, data)
    print("Created:", obj["id"], obj["name"])

def cmd_transform(args):
    data = load(args.scene)
    obj = find_object(data, args.object)
    if args.position:
        obj["position"] = args.position
    if args.rotation:
        obj["rotation"] = args.rotation
    if args.scale:
        obj["scale"] = args.scale
    save(args.scene, data)
    print("Updated:", obj["name"])

def cmd_remove(args):
    data = load(args.scene)
    before = len(data["objects"])
    data["objects"] = [
        o for o in data["objects"]
        if o["id"] != args.object and o["name"] != args.object
    ]
    if len(data["objects"]) == before:
        raise ValueError("Object not found: " + args.object)
    save(args.scene, data)
    print("Removed:", args.object)

def cmd_material(args):
    data = load(args.scene)
    mat = {
        "id": "mat_" + uuid.uuid4().hex[:12],
        "name": args.name,
        "base_color": args.color,
        "metallic": args.metallic,
        "roughness": args.roughness
    }
    data["materials"].append(mat)
    save(args.scene, data)
    print("Created material:", mat["id"])

def cmd_camera(args):
    data = load(args.scene)
    if args.position:
        data["camera"]["position"] = args.position
    if args.rotation:
        data["camera"]["rotation"] = args.rotation
    if args.fov is not None:
        data["camera"]["fov"] = args.fov
    save(args.scene, data)
    print("Camera updated")

def parser():
    p = argparse.ArgumentParser(description="FLG Studio scene authoring")
    p.add_argument("--scene", default=str(DEFAULT))
    sub = p.add_subparsers(dest="command", required=True)

    sub.add_parser("status").set_defaults(func=cmd_status)
    sub.add_parser("list").set_defaults(func=cmd_list)

    a = sub.add_parser("add")
    a.add_argument("name")
    a.add_argument("--type", choices=["cube","sphere","plane","empty"], default="cube")
    a.add_argument("--position", nargs=3, type=float, default=[0,0,0])
    a.add_argument("--rotation", nargs=3, type=float, default=[0,0,0])
    a.add_argument("--scale", nargs=3, type=float, default=[1,1,1])
    a.add_argument("--material", default="mat_factory_red")
    a.set_defaults(func=cmd_add)

    t = sub.add_parser("transform")
    t.add_argument("object")
    t.add_argument("--position", nargs=3, type=float)
    t.add_argument("--rotation", nargs=3, type=float)
    t.add_argument("--scale", nargs=3, type=float)
    t.set_defaults(func=cmd_transform)

    r = sub.add_parser("remove")
    r.add_argument("object")
    r.set_defaults(func=cmd_remove)

    m = sub.add_parser("material")
    m.add_argument("name")
    m.add_argument("--color", nargs=4, type=float, default=[1,0,0,1])
    m.add_argument("--metallic", type=float, default=0.0)
    m.add_argument("--roughness", type=float, default=0.5)
    m.set_defaults(func=cmd_material)

    c = sub.add_parser("camera")
    c.add_argument("--position", nargs=3, type=float)
    c.add_argument("--rotation", nargs=3, type=float)
    c.add_argument("--fov", type=float)
    c.set_defaults(func=cmd_camera)
    return p

if __name__ == "__main__":
    args = parser().parse_args()
    try:
        args.func(args)
    except Exception as exc:
        print("FLG Studio error:", exc, file=sys.stderr)
        raise SystemExit(1)
