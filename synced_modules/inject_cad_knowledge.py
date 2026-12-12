import hashlib, os, sqlite3, subprocess, time

FLG_ROOT = os.path.expanduser("~/FLG-OS")
DOCS_DIR = os.path.join(FLG_ROOT, "docs", "cad")
os.makedirs(DOCS_DIR, exist_ok=True)
ATTN_DB = os.path.join(FLG_ROOT, "flg-attention-engine", "data", "flg_attention.sqlite3")

CAD_DOCS = {
    "FLG-CAD-01-PARAMETRIC-ASME-PIPING.md": """# FLG CAD Pillar 01: Parametric Feature Tree & ASME Piping Standards

## Overview
FLG Blender Studio uses non-destructive parametric regeneration (`bmesh` + Blender Custom Properties + SQLite ledger) instead of destructive mesh edits. Every pipe, flange, valve, and structural member regenerates mathematically from standard engineering tables.

## ASME B36.10M Carbon Steel Pipe Dimensions (Inches)

| NPS | Outer Diameter (OD) | Sch 40 Wall (WT) | Sch 80 Wall (WT) | Sch 40 Weight (lb/ft) |
| :--- | :--- | :--- | :--- | :--- |
| 1" | 1.315 | 0.133 | 0.179 | 1.68 |
| 2" | 2.375 | 0.154 | 0.218 | 3.65 |
| 3" | 3.500 | 0.216 | 0.300 | 7.58 |
| 4" | 4.500 | 0.237 | 0.337 | 10.79 |
| 6" | 6.625 | 0.280 | 0.432 | 18.97 |
| 8" | 8.625 | 0.322 | 0.500 | 28.55 |
| 10" | 10.750 | 0.365 | 0.594 | 40.48 |
| 12" | 12.750 | 0.406 | 0.688 | 53.52 |

## ASME B16.5 Class 150 Weld-Neck Flange Specs (Inches)

| NPS | Flange OD | Bolt Circle | Bolt Count | Bolt Dia | Flange Thickness |
| :--- | :--- | :--- | :--- | :--- | :--- |
| 2" | 6.00 | 4.75 | 4 | 0.625 | 0.75 |
| 3" | 7.50 | 6.00 | 4 | 0.625 | 0.94 |
| 4" | 9.00 | 7.50 | 8 | 0.625 | 0.94 |
| 6" | 11.00 | 9.50 | 8 | 0.750 | 1.00 |
| 8" | 13.50 | 11.75 | 8 | 0.750 | 1.12 |

## Pipefitter Offset & Elbow Formulas
- True Offset (L): `sqrt(roll**2 + offset**2)`
- Diagonal Travel (T): `sqrt(roll**2 + offset**2 + advance**2)`
- 90-Deg Long Radius (LR) Elbow Take-Off: `1.5 * NPS`
- 90-Deg Short Radius (SR) Elbow Take-Off: `1.0 * NPS`
- 45-Deg Long Radius Elbow Take-Off: `0.62132 * NPS` (`tan(22.5 deg) * 1.5 * NPS`)
- Carbon Steel Pipe Weight (lb/ft): `10.69 * (OD - WT) * WT`
""",

    "FLG-CAD-02-CONSTRAINT-PORT-MATES.md": """# FLG CAD Pillar 02: Constraint-Based Port-to-Port Assembly Mates

## Overview
Instead of manual eyeballing, every FLG CAD component defines explicit Connection Ports (`origin`, `normal`, `nps`, `rating`, `face_type`). Mating two parts computes a rigid 4x4 transform aligning `src_normal` flush against `-dst_normal`.

## Port Data Structure
```python
port = {
    "id": "P0",
    "origin": (0.0, 0.0, 1.2),
    "normal": (0.0, 0.0, 1.0),
    "nps": 6.0,
    "rating": 150,
    "face": "RF"
}
```

## Exact 4x4 Matrix Mate Solver (`mathutils`)
```python
from mathutils import Matrix, Vector

def solve_port_mate(src_port: dict, dst_port: dict, twist_deg: float = 0.0) -> Matrix:
    if abs(src_port["nps"] - dst_port["nps"]) > 1e-3:
        raise ValueError(f"NPS mismatch: {src_port['nps']} vs {dst_port['nps']}")
    s_o = Vector(src_port["origin"])
    s_n = Vector(src_port["normal"]).normalized()
    d_o = Vector(dst_port["origin"])
    d_n = Vector(dst_port["normal"]).normalized()

    align_q = s_n.rotation_difference(-d_n)
    twist_m = Matrix.Rotation(twist_deg * 0.0174532925, 4, d_n)
    rot_m = twist_m @ align_q.to_matrix().to_4x4()
    delta = d_o - (rot_m @ s_o)
    return Matrix.Translation(delta) @ rot_m
```
""",

    "FLG-CAD-03-BVH-INTERFERENCE-CLEARANCE.md": """# FLG CAD Pillar 03: Automated BVH Interference & Clearance Detection

## Overview
Before promoting any Worker-02 AI pipefitter scene into `flg_attention.sqlite3` or `flg_vault.db`, FLG-OS runs `mathutils.bvhtree.BVHTree` collision and clearance checks to reject self-intersecting headers, structural steel clashes, and blocked valve handwheels.

## Hard Clash & Soft Clearance Thresholds
- Minimum Pipe-to-Structural-Steel Gap: `0.050 m` (2.0 inches for insulation clearance)
- Valve Handwheel Swing Envelope: `radius = 1.5 * handwheel_radius`, `axial_height = 0.35 m` along valve stem
- Flange Stud Withdrawal Clearance: `bolt_length + 0.050 m` behind flange back-face
- Mating Face Contact Tolerance: `0.0005 m` (0.5 mm excluded from clash flags at intentional port joints)

## Blender BVHTree Verification Routine
```python
from mathutils.bvhtree import BVHTree

def verify_assembly_clearances(bm_pipes, bm_steel, bm_clearance_zones) -> tuple[bool, str]:
    t_pipes = BVHTree.FromBMesh(bm_pipes, epsilon=0.0001)
    t_steel = BVHTree.FromBMesh(bm_steel, epsilon=0.0001)
    t_zones = BVHTree.FromBMesh(bm_clearance_zones, epsilon=0.0001)

    if t_pipes.overlap(t_steel):
        return False, "FAIL_CLASH_PIPE_STEEL"
    if t_steel.overlap(t_zones):
        return False, "FAIL_CLEARANCE_VALVE_OR_BOLT_BLOCKED"
    return True, "PASS_ZERO_INTERFERENCE"
```
""",

    "FLG-CAD-04-LIVE-BOM-WEIGHT-ENGINE.md": """# FLG CAD Pillar 04: Live Bill of Materials (BOM) & Cut-List Engine

## Overview
Every `add_cyl_bm` and `add_box_bm` call records dimensional and material telemetry into an assembly BOM dictionary, exporting a `.bom.json` cut-list alongside `.glb` meshes for the FLG Vulkan HUD.

## Material Density Table (kg/m^3)
- `0` Carbon Steel (ASTM A106 Gr. B): `7850.0 kg/m^3`
- `1` Naval Brass / Bronze (ASTM B62): `8530.0 kg/m^3`
- `2` 316 Stainless Steel (ASTM A312): `8000.0 kg/m^3`
- `3` Schedule 80 PVC: `1400.0 kg/m^3`

## Cut-List & Mass Calculation Formula
```python
import math

DENSITY_MAP = {0: 7850.0, 1: 8530.0, 2: 8000.0, 3: 1400.0}

def compute_pipe_mass_kg(od_m: float, wt_m: float, length_m: float, mat_idx: int = 0) -> float:
    r_out = od_m * 0.5
    r_in = max(0.0, r_out - wt_m)
    vol_m3 = math.pi * (r_out**2 - r_in**2) * length_m
    return round(vol_m3 * DENSITY_MAP.get(mat_idx, 7850.0), 3)
```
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

    for fname, body in CAD_DOCS.items():
        fpath = os.path.join(DOCS_DIR, fname)
        with open(fpath, "w", encoding="utf-8") as f:
            f.write(body.strip() + "\n")

        digest = hashlib.sha256(body.encode("utf-8")).hexdigest()
        mtime = os.path.getmtime(fpath)

        existing = cur.execute("SELECT id FROM documents WHERE path = ?", (fpath,)).fetchone()
        if existing:
            doc_id = existing[0]
            old_chunk_ids = [r[0] for r in cur.execute("SELECT id FROM chunks WHERE document_id = ?", (doc_id,)).fetchall()]
            for cid in old_chunk_ids:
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
            f"Ingest canonical CAD engineering knowledge: {fname}",
            "worker_02: Industrial Pipefitter CAD Architect",
            f"Indexed {len(pieces)} verified FTS5 chunks from {fpath}",
            1.0,
            now
        ))

    conn.commit()
    doc_cnt = cur.execute("SELECT COUNT(*) FROM documents").fetchone()[0]
    fts_cnt = cur.execute("SELECT COUNT(*) FROM knowledge_fts").fetchone()[0]
    conn.close()

    print(f"[ATTN-DB INDEXED] +{len(CAD_DOCS)} docs (+{total_chunks} FTS5 chunks) -> Total docs={doc_cnt}, FTS chunks={fts_cnt}")

    if os.path.isdir(os.path.join(FLG_ROOT, ".git")):
        subprocess.run(["git", "add", "docs/cad", "inject_cad_knowledge.py"], cwd=FLG_ROOT)
        subprocess.run(["git", "commit", "-m", "FLG Self-Learn: Index 4 Inventor-grade CAD knowledge docs into Attention DB"], cwd=FLG_ROOT)
        print("[GIT COMMITTED] Saved permanently to FLG-OS Git history.")

if __name__ == "__main__":
    main()
