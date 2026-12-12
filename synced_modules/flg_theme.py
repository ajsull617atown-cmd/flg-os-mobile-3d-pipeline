#!/usr/bin/env python3

import argparse
import json
import os
import re
import sys
import urllib.request
import urllib.error
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
BUILD = ROOT / "build18"
OUTPUT = BUILD / "themes"
BASE_SCENE = ROOT / "build11-tests" / "scene-edit-test.flgscene.json"

OLLAMA_URL = os.environ.get(
    "FLG_OLLAMA_URL",
    "http://127.0.0.1:11434/api/generate"
)

MODEL = os.environ.get("FLG_OLLAMA_MODEL", "qwen2.5:1.5b")

MAX_OBJECTS = 48
MAX_MATERIALS = 32


def read_base():
    if not BASE_SCENE.exists():
        raise RuntimeError("Build 11 reference scene missing")
    return json.loads(BASE_SCENE.read_text())


def clean_json(text):
    text = text.strip()
    text = re.sub(r"^```(?:json)?\s*", "", text)
    text = re.sub(r"\s*```$", "", text)
    start = text.find("{")
    end = text.rfind("}")
    if start < 0 or end < start:
        raise ValueError("AI response did not contain a JSON object")
    return json.loads(text[start:end + 1])


def validate_scene(scene):
    if not isinstance(scene, dict):
        raise ValueError("Scene must be a JSON object")

    if scene.get("format") != "flgscene-1":
        raise ValueError("Unsupported scene format")

    objects = scene.get("objects")
    materials = scene.get("materials")

    if not isinstance(objects, list) or not objects:
        raise ValueError("Scene needs at least one object")

    if len(objects) > MAX_OBJECTS:
        raise ValueError("Scene exceeds 48-object limit")

    if not isinstance(materials, list):
        raise ValueError("Scene materials must be an array")

    if len(materials) > MAX_MATERIALS:
        raise ValueError("Scene exceeds 32-material limit")

    material_ids = set()

    for material in materials:
        if not isinstance(material, dict):
            raise ValueError("Invalid material entry")

        mid = material.get("id")
        color = material.get("base_color")

        if not isinstance(mid, str) or not mid:
            raise ValueError("Material ID missing")

        if mid in material_ids:
            raise ValueError("Duplicate material ID")

        material_ids.add(mid)

        if not isinstance(color, list) or len(color) != 4:
            raise ValueError("Material base_color must have four values")

        for value in color:
            if not isinstance(value, (int, float)) or not 0 <= value <= 1:
                raise ValueError("Material color must be between 0 and 1")

    object_ids = set()

    for obj in objects:
        if not isinstance(obj, dict):
            raise ValueError("Invalid scene object")

        oid = obj.get("id")
        if not isinstance(oid, str) or not oid:
            raise ValueError("Object ID missing")

        if oid in object_ids:
            raise ValueError("Duplicate object ID")

        object_ids.add(oid)

        if obj.get("type") not in ("cube", "plane"):
            raise ValueError("Only cube and plane geometry are supported")

        if obj.get("material") not in material_ids:
            raise ValueError("Object references an unknown material")

        for key in ("position", "rotation", "scale"):
            values = obj.get(key)

            if not isinstance(values, list) or len(values) != 3:
                raise ValueError("Invalid object " + key)

            for value in values:
                if not isinstance(value, (int, float)):
                    raise ValueError("Non-numeric transform")

                if abs(value) > 100:
                    raise ValueError("Transform outside safe scene bounds")

        if any(abs(v) < 0.001 for v in obj["scale"]):
            raise ValueError("Object scale cannot be zero")

        if not isinstance(obj.get("visible", True), bool):
            raise ValueError("Object visibility must be boolean")

    # Optional metadata. Build 16 currently renders the object
    # transforms and colors; this metadata is reserved for later
    # camera and lighting renderer integration.
    environment = scene.get("environment", {})

    if not isinstance(environment, dict):
        raise ValueError("Environment settings must be an object")

    return True


def build_prompt(description):
    return f"""You are FLG's 3D scene designer.
Create a compact editable 3D scene for: {description}

Return ONLY valid JSON. No Markdown.

Use exactly this structure:
{{
 "format":"flgscene-1",
 "name":"Theme name",
 "objects":[
  {{"id":"floor","name":"Floor","type":"plane","material":"steel","position":[0,-1,0],"rotation":[0,0,0],"scale":[8,1,8],"visible":true}},
  {{"id":"tower","name":"Tower","type":"cube","material":"red","position":[0,1,0],"rotation":[0,0,0],"scale":[1,3,1],"visible":true}}
 ],
 "materials":[
  {{"id":"steel","name":"Dark Steel","base_color":[0.12,0.14,0.17,1]}},
  {{"id":"red","name":"Factory Red","base_color":[0.9,0.025,0.015,1]}}
 ],
 "environment":{{
  "background":[0.01,0,0.015,1],
  "ambient_color":[0.3,0.3,0.3],
  "lighting_style":"industrial",
  "camera_position":[0,3,10],
  "camera_target":[0,0,0]
 }}
}}

Rules:
- Create 6 objects total, using only cube and plane.
- Use only the two material IDs shown above.
- Every object needs unique id, name, type, material, position,
  rotation, scale and visible.
- Use varied sizes and positions to create a recognizable scene.
- Use Y rotation only.
- Keep all transform values between -100 and 100.
- Preserve the exact flgscene-1 format.
- No scripts, URLs, textures or executable content.
"""

def generate(description, destination):
    prompt = build_prompt(description)

    payload = {
        "model": MODEL,
        "prompt": prompt,
        "stream": False,
        "format": "json",
        "options": {
            "temperature": 0.2,
            "num_ctx": 2048,
            "num_predict": 700
        }
    }

    request = urllib.request.Request(
        OLLAMA_URL,
        data=json.dumps(payload).encode(),
        headers={"Content-Type": "application/json"},
        method="POST"
    )

    print("FLG AI Theme Designer")
    print("Model:", MODEL)
    print("Prompt:", description)
    print("Contacting local Ollama...")

    try:
        with urllib.request.urlopen(request, timeout=180) as response:
            result = json.loads(response.read().decode())
    except urllib.error.URLError as error:
        raise RuntimeError(
            "Ollama unavailable. Start Ollama and retry: " + str(error)
        )

    response_text = result.get("response", "")
    scene = clean_json(response_text)
    validate_scene(scene)

    OUTPUT.mkdir(parents=True, exist_ok=True)
    destination = Path(destination)
    if not destination.is_absolute():
        destination = OUTPUT / destination

    destination.parent.mkdir(parents=True, exist_ok=True)

    temporary = destination.with_suffix(destination.suffix + ".tmp")
    temporary.write_text(json.dumps(scene, indent=2))
    temporary.replace(destination)

    print("AI generation: PASS")
    print("Scene validation: PASS")
    print("Objects:", len(scene["objects"]))
    print("Materials:", len(scene["materials"]))
    print("Saved:", destination)


def check():
    base = read_base()
    validate_scene(base)
    print("Reference scene validation: PASS")
    print("Reference objects:", len(base["objects"]))
    print("Reference materials:", len(base["materials"]))
    print("Ollama URL:", OLLAMA_URL)
    print("Ollama model:", MODEL)


def main():
    parser = argparse.ArgumentParser(
        description="FLG local AI 3D theme generator"
    )

    sub = parser.add_subparsers(dest="command", required=True)

    sub.add_parser("check")

    gen = sub.add_parser("generate")
    gen.add_argument("description", nargs="+")
    gen.add_argument("--output", default="flg-ai-theme.flgscene.json")

    args = parser.parse_args()

    if args.command == "check":
        check()
    else:
        generate(" ".join(args.description), args.output)


if __name__ == "__main__":
    try:
        main()
    except Exception as error:
        print("FLG THEME ERROR:", error, file=sys.stderr)
        sys.exit(1)
