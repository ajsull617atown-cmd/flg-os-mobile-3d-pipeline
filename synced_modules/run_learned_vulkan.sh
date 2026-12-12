#!/data/data/com.termux/files/usr/bin/bash
set -e

echo "[1/4] Syncing latest LEARNED_3D_METHOD (conf=0.65) -> Push Constants & Packfile..."
python3 -c '
import json, os, re, sqlite3, subprocess, time

h = os.path.expanduser("~")
c = sqlite3.connect(f"{h}/flg_vault.db")
row = c.execute("SELECT prompt FROM forge_vault WHERE category=? AND prompt LIKE ? ORDER BY id DESC LIMIT 1", ("LEARNED_3D_METHOD", "%conf=0.65%")).fetchone()
c.close()

m = re.search(r"roughness=([0-9.]+),\s*max_emit=([0-9.]+),\s*dark_contrast=([0-9.]+)", row[0] if row else "")
params = {
    "roughness": float(m.group(1)) if m else 0.323,
    "max_emit": float(m.group(2)) if m else 2.2,
    "dark_contrast": float(m.group(3)) if m else 0.05,
    "scene_prompt": row[0] if row else "learned 3d manifold"
}
os.makedirs(f"{h}/flg-os/vulkan-runner", exist_ok=True)
json.dump(params, open(f"{h}/flg-os/vulkan-runner/learned_push_constants.json", "w"), indent=2)

frag = f"{h}/flg-os/viewer/shaders/learned_boundary_pbr.frag"
spv = f"{h}/flg-os/vulkan-runner/learned_boundary_pbr.frag.spv"
subprocess.run(["glslc", frag, "-o", spv], check=True)

data = open(spv, "rb").read()
pk = f"{h}/flg-vault/packs/learned_3d.pack"
open(pk, "wb").write(data)
vc = sqlite3.connect(f"{h}/flg-vault/vault.db")
vc.execute("UPDATE asset_vault SET pack_file=?, byte_offset=0, byte_length=?, verified=1 WHERE name=?", ("learned_3d.pack", len(data), "quad_frag_spv"))
vc.commit()
vc.close()
print("   Active Params:", json.dumps(params))
'

echo "[2/4] Executing Native Adreno 650 Vulkan Zero-Copy MMAP Loader..."
~/flg-vulkan-compute-proof/vault_vulkan_proof

echo "[3/4] Generating Sculta Depth & Silhouette Passes..."
python3 -c '
import os, sys, time
sys.path.insert(0, os.path.expanduser("~/flg-os/spen"))
from sculta_depth_emit import render_fallback_procedural
out = os.path.expanduser("~/flg-os/renders/sculta_passes")
os.makedirs(out, exist_ok=True)
jid = f"flg_tap_{int(time.time())}"
render_fallback_procedural(os.path.expanduser("~/flg-os/scenes/cryo_manifold.json"), f"{out}/{jid}_depth.png", f"{out}/{jid}_sil.png")
print(f"   Saved {jid}_depth.png & {jid}_sil.png")
'

echo "[4/4] Starting FLG Sculta 3D Viewer on http://localhost:8890 ..."
pkill -f sculta_webgl_server.py 2>/dev/null || true
nohup python3 ~/flg-os/viewer/sculta_webgl_server.py > ~/flg-os/viewer/server.log 2>&1 &
echo "DONE! Open http://localhost:8890 in your browser."
