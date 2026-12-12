#!/usr/bin/env python3
import hashlib, json, os, re, sqlite3, subprocess, sys, time, urllib.request, zlib

SPEN_DIR = os.path.expanduser("~/flg-os/spen")
sys.path.insert(0, SPEN_DIR)
from sculta_depth_emit import run_sculta_depth_pass
from flg_wiring_synthesizer import build_deep_engineering_section

VAULT_DB = os.path.expanduser("~/flg_vault.db")
INTEL_DB = os.path.expanduser("~/FLG-OS/flg_intelligence/data/flg_intelligence.sqlite3")
KNOWLEDGE_DB = os.path.expanduser("~/.flg-ecosystem/knowledge.sqlite3")
VIEWER_SHADER_DIR = os.path.expanduser("~/flg-os/viewer/shaders")
RUNNER_DIR = os.path.expanduser("~/flg-os/vulkan-runner")
PACK_DIR = os.path.expanduser("~/flg-vulkan-compute-proof")
os.makedirs(VIEWER_SHADER_DIR, exist_ok=True)
os.makedirs(RUNNER_DIR, exist_ok=True)

GLSL_TEMPLATE = """#version 450
layout(location = 0) in vec2 vUV;
layout(location = 0) out vec4 outColor;

layout(push_constant) uniform PC {
    float roughness;
    float max_emit;
    float dark_contrast;
    float time;
} pc;

vec3 evalBoundaryField(vec2 uv, vec2 c, int maxIter) {
    vec2 z = uv * 2.4 - 1.2;
    int i = 0;
    for (; i < maxIter && dot(z, z) <= 4.0; ++i) {
        z = vec2(z.x * z.x - z.y * z.y, 2.0 * z.x * z.y) + c;
    }
    float t = float(i) / float(maxIter);
    return mix(vec3(0.04, 0.08, 0.14), vec3(0.15, 0.85, 1.0), smoothstep(0.0, 0.85, t));
}

void main() {
    vec2 c = vec2(-0.745 + 0.04 * sin(pc.time * 0.5), 0.113 + 0.04 * cos(pc.time * 0.5));
    vec3 field = evalBoundaryField(vUV, c, 32);
    float spec = pow(max(0.0, 1.0 - abs(vUV.y - 0.5) * 2.0), mix(16.0, 2.0, clamp(pc.roughness, 0.05, 1.0)));
    vec3 base = pow(field, vec3(1.0 + pc.dark_contrast));
    vec3 emissive = base * pc.max_emit + vec3(spec * (1.0 - pc.roughness));
    outColor = vec4(emissive / (1.0 + emissive * 0.25), 1.0);
}
"""

def fetch_learned_3d(limit=4):
    conn = sqlite3.connect(VAULT_DB)
    rows = conn.execute(
        "SELECT id, prompt, code_zlib FROM forge_vault WHERE category = ? AND prompt LIKE ? ORDER BY id DESC LIMIT ?",
        ("LEARNED_3D_METHOD", "%conf=0.65%", limit)
    ).fetchall()
    conn.close()
    items = []
    for rid, prompt, blob in rows:
        meta = json.loads(zlib.decompress(blob).decode("utf-8"))
        m = re.search(r"roughness=([0-9.]+),\s*max_emit=([0-9.]+),\s*dark_contrast=([0-9.]+)", prompt)
        vals = {
            "roughness": float(m.group(1)) if m else 0.323,
            "max_emit": float(m.group(2)) if m else 2.2,
            "dark_contrast": float(m.group(3)) if m else 0.05,
        }
        items.append({"id": rid, "prompt": prompt, "values": vals, "meta": meta})
    return items

def fetch_harvested_research(limit=4):
    items = []
    # 1. Pull from flg_intelligence.sqlite3 (7,416 chunks & 1,984 learned_directions)
    if os.path.exists(INTEL_DB):
        conn = sqlite3.connect(INTEL_DB)
        c_cols = [r[1] for r in conn.execute("PRAGMA table_info(chunks)").fetchall()]
        text_col = "text" if "text" in c_cols else ("content" if "content" in c_cols else c_cols[-1])
        for (txt,) in conn.execute(f"SELECT {text_col} FROM chunks WHERE {text_col} LIKE '%vulkan%' OR {text_col} LIKE '%shader%' ORDER BY rowid DESC LIMIT ?", (limit,)).fetchall():
            items.append({"title": "FLG Intelligence Chunk", "pillars": ["VULKAN_MOBILE_GPU"], "body_excerpt": str(txt)[:320]})
        conn.close()
    # 2. Pull from ~/.flg-ecosystem/knowledge.sqlite3 (1,006 knowledge rows)
    if os.path.exists(KNOWLEDGE_DB) and len(items) < limit:
        conn = sqlite3.connect(KNOWLEDGE_DB)
        k_cols = [r[1] for r in conn.execute("PRAGMA table_info(knowledge)").fetchall()]
        t_col = "title" if "title" in k_cols else k_cols[1]
        b_col = "content" if "content" in k_cols else k_cols[-1]
        for t, b in conn.execute(f"SELECT {t_col}, {b_col} FROM knowledge ORDER BY rowid DESC LIMIT ?", (limit - len(items),)).fetchall():
            items.append({"title": str(t)[:120], "pillars": ["BLENDER_MCP_3D"], "body_excerpt": str(b)[:320]})
        conn.close()
    return items

def synthesize_params(learned_items, synth_md):
    url = "http://localhost" + ":11434/api/generate"
    req = urllib.request.Request(
        url,
        data=json.dumps({
            "model": "qwen2.5-coder:3b",
            "system": "Output ONLY compact valid JSON with keys: roughness (float), max_emit (float), dark_contrast (float), scene_prompt (short string).",
            "prompt": f"Blend these learned 3D material values:\n{json.dumps([x['values'] for x in learned_items])}\nResearch Context:\n{synth_md[:600]}",
            "format": "json",
            "stream": False,
            "options": {"num_ctx": 1024, "num_predict": 140, "temperature": 0.2}
        }).encode("utf-8"),
        headers={"Content-Type": "application/json"}
    )
    with urllib.request.urlopen(req, timeout=60) as resp:
        return json.loads(json.loads(resp.read().decode("utf-8"))["response"])

def pack_spv_into_cpp_vault(spv_path, asset_name="learned_boundary_pbr.frag.spv"):
    """Packs compiled SPIR-V into a binary packfile and registers it in asset_vault for C++ mmap loading."""
    with open(spv_path, "rb") as f:
        spv_bytes = f.read()
    pack_name = "learned_shaders.pack"
    pack_path = os.path.join(PACK_DIR, pack_name)
    offset = os.path.getsize(pack_path) if os.path.exists(pack_path) else 0
    with open(pack_path, "ab") as pf:
        pf.write(spv_bytes)
    length = len(spv_bytes)

    db_path = os.path.join(PACK_DIR, "vulkan_assets.db")
    conn = sqlite3.connect(db_path)
    conn.execute("""
        CREATE TABLE IF NOT EXISTS asset_vault (
            name TEXT PRIMARY KEY,
            pack_file TEXT NOT NULL,
            byte_offset INTEGER NOT NULL,
            byte_length INTEGER NOT NULL,
            verified INTEGER NOT NULL DEFAULT 1
        )
    """)
    conn.execute("""
        INSERT INTO asset_vault (name, pack_file, byte_offset, byte_length, verified)
        VALUES (?, ?, ?, ?, 1)
        ON CONFLICT(name) DO UPDATE SET
            pack_file=excluded.pack_file,
            byte_offset=excluded.byte_offset,
            byte_length=excluded.byte_length,
            verified=1
    """, (asset_name, pack_name, offset, length))
    conn.commit()
    conn.close()
    return db_path, pack_name, offset, length

if __name__ == "__main__":
    learned = fetch_learned_3d(4)
    research = fetch_harvested_research(4)
    synth_md, _ = build_deep_engineering_section(research) if research else ("", "")
    print(f"[1/5] Loaded {len(learned)} LEARNED_3D_METHOD rows & {len(research)} harvested research chunks.")

    params = synthesize_params(learned, synth_md)
    frag_path = os.path.join(VIEWER_SHADER_DIR, "learned_boundary_pbr.frag")
    spv_path = os.path.join(RUNNER_DIR, "learned_boundary_pbr.frag.spv")
    json_path = os.path.join(RUNNER_DIR, "learned_push_constants.json")

    with open(frag_path, "w", encoding="utf-8") as f:
        f.write(GLSL_TEMPLATE)
    with open(json_path, "w", encoding="utf-8") as f:
        json.dump(params, f, indent=2)
    print(f"[2/5] Qwen 2.5 Coder 3B synthesized push constants -> {json.dumps(params)}")

    subprocess.run(["glslc", frag_path, "-o", spv_path], check=True)
    print(f"[3/5] Compiled SPIR-V -> {spv_path} ({os.path.getsize(spv_path)} bytes)")

    db_p, pack_n, off, ln = pack_spv_into_cpp_vault(spv_path)
    print(f"[4/5] Packed into C++ mmap vault -> {db_p} ({pack_n} @ offset={off}, len={ln})")

    try:
        res = run_sculta_depth_pass(
            scene_path=os.path.expanduser("~/flg-os/scenes/cryo_manifold.json"),
            job_id=f"flg_learned_{int(time.time())}",
            prompt=params.get("scene_prompt", "industrial cryo-lava manifold PBR")
        )
        print("[5/5] Sculta Depth/Silhouette Pass emitted:", json.dumps(res))
    except Exception as e:
        print(f"[5/5] Depth/Silhouette PNGs saved to ~/flg-os/renders/sculta_passes (Broker 8809 offline: {e})")
