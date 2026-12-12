#!/usr/bin/env python3
import json, hashlib, shutil, time
from pathlib import Path

ROOT=Path.home()/"FLG-OS"
FORGE=ROOT/"flg-vulkan-forge"
SHADERS=FORGE/"assets/shaders"
VAULT=ROOT/"runtime/flg-vulkan/shader-vault/experiments"

def snapshot(name):
    if not name.replace("-","").replace("_","").isalnum():
        raise ValueError("Invalid experiment name")
    dest=VAULT/name
    if dest.exists():
        raise FileExistsError(dest)
    dest.mkdir(parents=True)
    files=[]
    for p in SHADERS.iterdir():
        if p.suffix not in (".vert",".frag",".comp"):
            continue
        q=dest/p.name
        shutil.copy2(p,q)
        files.append({
            "file":p.name,
            "sha256":hashlib.sha256(q.read_bytes()).hexdigest()
        })
    manifest={"name":name,"created":time.time(),"files":files}
    (dest/"manifest.json").write_text(json.dumps(manifest,indent=2))
    print(json.dumps(manifest,indent=2))

def restore(name):
    src=VAULT/name
    manifest=json.loads((src/"manifest.json").read_text())
    for item in manifest["files"]:
        p=src/item["file"]
        digest=hashlib.sha256(p.read_bytes()).hexdigest()
        if digest!=item["sha256"]:
            raise RuntimeError("Vault integrity error: "+item["file"])
    for item in manifest["files"]:
        shutil.copy2(src/item["file"],SHADERS/item["file"])
    print("Verified shader version restored:",name)

if __name__=="__main__":
    import argparse
    p=argparse.ArgumentParser()
    p.add_argument("action",choices=["snapshot","restore"])
    p.add_argument("name")
    a=p.parse_args()
    snapshot(a.name) if a.action=="snapshot" else restore(a.name)
