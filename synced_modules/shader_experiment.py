#!/usr/bin/env python3
import hashlib
import json
import shutil
import time
from pathlib import Path

ROOT = Path.home() / "FLG-OS"
FORGE = ROOT / "flg-vulkan-forge"
SHADERS = FORGE / "assets/shaders"
VAULT = ROOT / "runtime/flg-vulkan/shader-vault"

def sha(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()

def snapshot(name):
    target = VAULT / "experiments" / name
    target.mkdir(parents=True, exist_ok=True)

    copied = []
    for p in SHADERS.iterdir():
        if p.suffix in (".vert", ".frag", ".comp"):
            dest = target / p.name
            shutil.copy2(p, dest)
            copied.append({
                "file": p.name,
                "sha256": sha(p),
                "size": p.stat().st_size
            })

    manifest = {
        "name": name,
        "created": time.time(),
        "files": copied
    }
    (target / "manifest.json").write_text(
        json.dumps(manifest, indent=2)
    )
    print(json.dumps(manifest, indent=2))

def restore(name):
    source = VAULT / "experiments" / name
    manifest_path = source / "manifest.json"
    if not manifest_path.exists():
        raise SystemExit("Experiment not found: " + name)

    manifest = json.loads(manifest_path.read_text())
    for item in manifest["files"]:
        src = source / item["file"]
        if not src.exists() or sha(src) != item["sha256"]:
            raise SystemExit("Vault integrity failure: " + item["file"])

    for item in manifest["files"]:
        shutil.copy2(source / item["file"], SHADERS / item["file"])

    print("Restored verified shader experiment:", name)

if __name__ == "__main__":
    import argparse
    p = argparse.ArgumentParser()
    p.add_argument("action", choices=["snapshot", "restore"])
    p.add_argument("name")
    a = p.parse_args()
    snapshot(a.name) if a.action == "snapshot" else restore(a.name)
