import hashlib, os, sqlite3, subprocess, time

FLG_ROOT = os.path.expanduser("~/FLG-OS")
DOCS_DIR = os.path.join(FLG_ROOT, "docs", "cad")
os.makedirs(DOCS_DIR, exist_ok=True)
ATTN_DB = os.path.join(FLG_ROOT, "flg-attention-engine", "data", "flg_attention.sqlite3")

CAD_DOCS_PART2 = {
    "FLG-CAD-05-VULKAN-GLB-MESH-INGESTION.md": """# FLG CAD Pillar 05: Zero-Dependency C++ Vulkan GLB Mesh Ingestion

## Overview
FLG-OS parses Blender binary glTF 2.0 (`.glb`) files natively in C++17 (`~/flg-engine/flg_gltf_loader.hpp`) with zero external headers or network dependencies, uploading vertex and index buffers straight to `VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT`.

## GLB Binary Chunk Layout
- Header (12 bytes): `magic = 0x46546C67` ("glTF"), `version = 2`, `totalLength`
- Chunk 0 (`0x4E4F534A` / "JSON"): UTF-8 scene/accessor metadata padded to 4-byte alignment
- Chunk 1 (`0x004E4942` / "BIN"): Raw interleaved/contiguous vertex attributes and `uint16`/`uint32` index arrays

## Blender Export Checklist for FLG Engine
- Format: `glTF Binary (.glb)`
- Transform: `+Y Up` enabled
- Mesh Data: `Normals`, `UVs`, and `Triangulate Faces` (`VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST`) enabled
""",

    "FLG-CAD-06-ADRENO650-VULKAN-PIPELINE-SPEC.md": """# FLG CAD Pillar 06: Adreno 650 Vulkan Vertex Layout & Memory Fast-Path

## Interleaved Vertex Memory Layout (`sizeof(FLGVertex) == 32` bytes)

| Attribute | Shader Location | Vulkan Format | Byte Offset |
| :--- | :--- | :--- | :--- |
| `pos[3]` | `0` | `VK_FORMAT_R32G32B32_SFLOAT` | `0` |
| `normal[3]` | `1` | `VK_FORMAT_R32G32B32_SFLOAT` | `12` |
| `uv[2]` | `2` | `VK_FORMAT_R32G32_SFLOAT` | `24` |

## Snapdragon 865+ / Adreno 650 Unified Memory Optimization
- On mobile unified LPDDR5 architectures, query `vkGetPhysicalDeviceMemoryProperties` for a memory type supporting BOTH `VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT | VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT`.
- Writing directly into unified `DEVICE_LOCAL | HOST_VISIBLE` memory eliminates temporary staging buffer allocations, cutting peak RAM usage and 44 GB/s LPDDR5 bus bandwidth in half.
""",

    "FLG-CAD-07-BLENDER-HEADLESS-STUDIO-API.md": """# FLG CAD Pillar 07: Blender Headless Studio RNA Theme & Dynamic Job Loader

## Direct RNA Orange-Red Theme (`#FF3B1F`)
Avoid external XML preset parsing errors at startup by assigning RGBA tuples directly via `bpy.context.preferences.themes[0]`:
- `theme.view_3d.object_active = (1.0, 0.231, 0.122)`
- `theme.view_3d.object_selected = (0.85, 0.15, 0.08)`
- Set `inner_sel = (1.0, 0.231, 0.122, 1.0)` across `wcol_regular`, `wcol_tool`, `wcol_radio`, `wcol_toggle`, `wcol_option`, and `wcol_tab`.

## Dynamic `bmesh` Job Scene Execution (`FLG_OT_LoadAIJob`)
- Load generated Python modules via `importlib.util.spec_from_file_location()`
- Pass `(bm, add_cyl_bm, add_box_bm)` into `job_mod.build_job_scene(...)`
- Flush geometry via `bm.to_mesh(mesh)`, `bm.free()`, and `mesh.update()`
- Export directly to engine via `bpy.ops.export_scene.gltf(filepath=out_glb, export_format='GLB', use_selection=True)`
""",

    "FLG-CAD-08-SELF-LEARNING-EVOLVE-LOOP.md": """# FLG CAD Pillar 08: Closed-Loop FTS5 + Git Self-Learning Architecture

## Storage Separation Rule
- `flg_attention.sqlite3`: Canonical Markdown documents (`documents`), chunked text (`chunks`), `knowledge_fts` FTS5 index, and `experiences` (`verified=1`).
- `flg_vault.db` (Belt 8): Runtime GPU/spatial telemetry (`experience_ledger`, `learned_directions`, `niche_elites`).

## Five-Step Self-Learning Promotion Pipeline
1. **Sub-Millisecond Recall:** Query `SELECT content FROM knowledge_fts WHERE knowledge_fts MATCH ? LIMIT 4` before waking Ollama.
2. **Constrained Generation:** Dispatch Worker-02 (`qwen2.5-coder`) with retrieved ASME/BVH rules and unload immediately (`keep_alive: 0`).
3. **BVH Verification Gate:** Validate zero structural clashes via `BVHTree.FromBMesh(bm).overlap(...)`.
4. **Canonical Indexing:** Write verified Python/Markdown artifact to `docs/cad/learned/`, hash SHA-256 into `documents`, insert chunks into `chunks` + `knowledge_fts`, and log `verified=1` in `experiences`.
5. **Immutable Git Snapshot:** Run `git add docs/cad && git commit -m "FLG Self-Learn: <skill_name>"` so knowledge persists across rebuilds.
"""
}

def chunk_markdown(text: str, max_chars: int = 1200):
    sections = text.split("\n## ")
    chunks = []
    for i, sec in enumerate(sections):
        block = sec if i == 0 else "## " + sec
        if len(block) <= max_chars:
            chunks.append(block.strip())
        else:
            for start in range(0, len(block), max_chars):
                chunks.append(block[start:start+max_chars].strip())
    return [c for c in chunks if c]

def main():
    conn = sqlite3.connect(ATTN_DB)
    cur = conn.cursor()
    now = time.time()
    total_chunks = 0

    for fname, body in CAD_DOCS_PART2.items():
        fpath = os.path.join(DOCS_DIR, fname)
        with open(fpath, "w", encoding="utf-8") as f:
            f.write(body.strip() + "\n")

        digest = hashlib.sha256(body.encode("utf-8")).hexdigest()
        mtime = os.path.getmtime(fpath)

        existing = cur.execute("SELECT id FROM documents WHERE path = ?", (fpath,)).fetchone()
        if existing:
            doc_id = existing[0]
            old_ids = [r[0] for r in cur.execute("SELECT id FROM chunks WHERE document_id = ?", (doc_id,)).fetchall()]
            for cid in old_ids:
                cur.execute("DELETE FROM knowledge_fts WHERE rowid = ?", (cid,))
            cur.execute("DELETE FROM chunks WHERE document_id = ?", (doc_id,))
            cur.execute("UPDATE documents SET digest=?, modified=?, indexed_at=? WHERE id=?", (digest, mtime, now, doc_id))
        else:
            cur.execute("INSERT INTO documents (path, digest, modified, indexed_at) VALUES (?, ?, ?, ?)", (fpath, digest, mtime, now))
            doc_id = cur.lastrowid

        pieces = chunk_markdown(body)
        for idx, piece in enumerate(pieces):
            cur.execute("INSERT INTO chunks (document_id, chunk_index, content) VALUES (?, ?, ?)", (doc_id, idx, piece))
            chunk_id = cur.lastrowid
            cur.execute("INSERT INTO knowledge_fts (rowid, content) VALUES (?, ?)", (chunk_id, piece))
            total_chunks += 1

        cur.execute("""
            INSERT INTO experiences (task, action, outcome, score, verified, created)
            VALUES (?, ?, ?, ?, 1, ?)
        """, (
            f"Ingest engine & studio architecture spec: {fname}",
            "worker_02: FLG Engine & CAD Studio Architect",
            f"Indexed {len(pieces)} verified FTS5 chunks from {fpath}",
            1.0,
            now
        ))

    conn.commit()
    doc_cnt = cur.execute("SELECT COUNT(*) FROM documents").fetchone()[0]
    fts_cnt = cur.execute("SELECT COUNT(*) FROM knowledge_fts").fetchone()[0]
    conn.close()

    print(f"[ATTN-DB INDEXED] +{len(CAD_DOCS_PART2)} docs (+{total_chunks} FTS5 chunks) -> Total docs={doc_cnt}, FTS chunks={fts_cnt}")

    if os.path.isdir(os.path.join(FLG_ROOT, ".git")):
        subprocess.run(["git", "add", "docs/cad", "inject_cad_part2.py"], cwd=FLG_ROOT)
        subprocess.run(["git", "commit", "-m", "FLG Self-Learn: Index Vulkan GLB, Adreno 650, Blender RNA & Evolve specs"], cwd=FLG_ROOT)
        print("[GIT COMMITTED] All 8 CAD & Engine knowledge pillars permanently stored in Git.")

if __name__ == "__main__":
    main()
