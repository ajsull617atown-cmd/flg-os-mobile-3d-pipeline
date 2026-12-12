#!/usr/bin/env python3
import json
import sys
from pathlib import Path

OUT = Path(__file__).resolve().parents[1] / "themes"

MATERIALS = [
    {"id":"steel","name":"Dark Industrial Steel","base_color":[0.105,0.125,0.16,1]},
    {"id":"red","name":"Factory Crimson","base_color":[0.9,0.025,0.018,1]},
    {"id":"glow","name":"Signal Red","base_color":[1.0,0.08,0.025,1]},
    {"id":"black","name":"Obsidian","base_color":[0.018,0.022,0.03,1]}
]

def obj(i, name, kind, mat, pos, scale, rot=(0,0,0)):
    return {
        "id":f"flg_{i}",
        "name":name,
        "type":kind,
        "material":mat,
        "position":list(pos),
        "rotation":list(rot),
        "scale":list(scale),
        "visible":True
    }

def make_scene(description):
    objects = [
        obj(1,"Main Factory Floor","plane","black",(0,-1.2,0),(10,1,10)),
        obj(2,"Central Reactor Tower","cube","red",(0,1.2,0),(1.25,3.6,1.25)),
        obj(3,"North Production Hall","cube","steel",(0,0,-4),(5,1.3,1.1)),
        obj(4,"South Production Hall","cube","steel",(0,0,4),(5,1.3,1.1)),
        obj(5,"West Industrial Block","cube","steel",(-4,0,0),(1.1,1.5,3.2)),
        obj(6,"East Industrial Block","cube","steel",(4,0,0),(1.1,1.5,3.2)),
        obj(7,"Upper Reactor Platform","cube","black",(0,0.5,0),(3.2,0.18,3.2)),
        obj(8,"Tower Signal Core","cube","glow",(0,3.3,0),(0.38,0.38,0.38)),
        obj(9,"West Crimson Support","cube","red",(-2.6,-0.15,0),(0.2,1.1,0.2)),
        obj(10,"East Crimson Support","cube","red",(2.6,-0.15,0),(0.2,1.1,0.2)),
        obj(11,"North Loading Platform","cube","black",(0,-0.45,-2.5),(2.5,0.2,0.7)),
        obj(12,"South Loading Platform","cube","black",(0,-0.45,2.5),(2.5,0.2,0.7))
    ]

    return {
        "format":"flgscene-1",
        "name":"FLG Crimson Cyberpunk Factory",
        "description":description,
        "objects":objects,
        "materials":MATERIALS,
        "environment":{
            "background":[0.008,0.002,0.012,1],
            "ambient_color":[0.3,0.3,0.3],
            "lighting_style":"industrial",
            "camera_position":[0,3,10],
            "camera_target":[0,0,0]
        }
    }

def validate(scene):
    assert scene["format"] == "flgscene-1"
    assert len(scene["objects"]) <= 48
    assert len(scene["materials"]) <= 32
    ids = {m["id"] for m in scene["materials"]}
    seen = set()
    for o in scene["objects"]:
        assert o["id"] not in seen
        seen.add(o["id"])
        assert o["type"] in ("cube","plane")
        assert o["material"] in ids
        assert len(o["position"]) == 3
        assert len(o["rotation"]) == 3
        assert len(o["scale"]) == 3
        assert all(-100 <= float(v) <= 100 for v in
                   o["position"] + o["rotation"] + o["scale"])
        assert all(float(v) != 0 for v in o["scale"])
    for m in scene["materials"]:
        assert len(m["base_color"]) == 4
        assert all(0 <= float(v) <= 1 for v in m["base_color"])

def main():
    description = " ".join(sys.argv[1:]) or "Crimson industrial factory"
    OUT.mkdir(parents=True, exist_ok=True)
    scene = make_scene(description)
    validate(scene)
    path = OUT / "flg-ai-theme.flgscene.json"
    path.write_text(json.dumps(scene, indent=2) + "\n")
    print("FLG OFFLINE THEME GENERATOR")
    print("Theme:", scene["name"])
    print("Objects:", len(scene["objects"]))
    print("Materials:", len(scene["materials"]))
    print("Scene validation: PASS")
    print("Saved:", path)

if __name__ == "__main__":
    main()
