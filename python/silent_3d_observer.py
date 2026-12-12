from flg_delta_distill import compute_dhash64, hamming_dist_hex
from media_filter import IGNORE_PATTERNS, VALID_PREFIXES
import hashlib
import json
import math
import os
import shutil
import sqlite3
import subprocess
import sys
import time
from PIL import Image, ImageFilter, ImageStat

HOME = os.path.expanduser("~")
DB_PATH = os.path.join(HOME, "flg-os/memory/studio_state.db")
TMP_FRAMES = os.path.join(os.environ.get("PREFIX", "/data/data/com.termux/files/usr"), "tmp/flg_observer_frames")
STOP_FLAG = os.path.join(HOME, "flg-os/memory/STOP_3D_OBSERVER")

WATCH_DIRS = [
    "/sdcard/DCIM",
    "/sdcard/Pictures",
    "/sdcard/Download",
    "/sdcard/Movies",
    "/sdcard/ScreenRecorder",
]

IMG_EXTS = {".png", ".jpg", ".jpeg", ".webp"}
VID_EXTS = {".mp4", ".mkv", ".webm", ".mov"}
BLEND_EXTS = {".blend"}

def init_db():
    os.makedirs(os.path.dirname(DB_PATH), exist_ok=True)
    conn = sqlite3.connect(DB_PATH)
    conn.execute("""
        CREATE TABLE IF NOT EXISTS knowledge_vault (
            module_key TEXT PRIMARY KEY,
            domain TEXT,
            file_path TEXT,
            summary TEXT,
            tags TEXT,
            sha256 TEXT,
            byte_size INTEGER,
            content TEXT,
            updated_at REAL
        )
    """)
    conn.execute("""
        CREATE TABLE IF NOT EXISTS observer_seen (
            file_hash TEXT PRIMARY KEY,
            file_path TEXT,
            is_3d INTEGER,
            confidence REAL,
            processed_at REAL
        )
    """)
    conn.commit()
    conn.close()

def sha256_file(path: str) -> str:
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(65536), b""):
            h.update(chunk)
    return h.hexdigest()

def extract_video_keyframes(vid_path: str) -> list:
    for fn in os.listdir(TMP_FRAMES):
        try:
            os.remove(os.path.join(TMP_FRAMES, fn))
        except OSError:
            pass
    out_pat = os.path.join(TMP_FRAMES, "kf_%03d.jpg")
    # Sample up to 5 distinct scene-change frames (or 1 frame every 2s fallback)
    subprocess.run(
        ["ffmpeg", "-y", "-i", vid_path, "-vf", "select='gt(scene,0.30)',scale=640:-1", "-vsync", "vfr", "-frames:v", "5", out_pat],
        stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL
    )
    frames = sorted([os.path.join(TMP_FRAMES, f) for f in os.listdir(TMP_FRAMES) if f.endswith(".jpg")])
    if not frames:
        subprocess.run(
            ["ffmpeg", "-y", "-i", vid_path, "-vf", "fps=0.5,scale=640:-1", "-frames:v", "3", out_pat],
            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL
        )
        frames = sorted([os.path.join(TMP_FRAMES, f) for f in os.listdir(TMP_FRAMES) if f.endswith(".jpg")])
    return frames

def analyze_3d_visual_math(img_path: str, filename: str) -> dict:
    """Two-stage 3D sensor + mathematical PBR/lighting verification."""
    im = Image.open(img_path).convert("RGB").resize((320, 180))
    gray = im.convert("L")
    edges = gray.filter(ImageFilter.FIND_EDGES)

    mean_luma = ImageStat.Stat(gray).mean[0]
    edge_energy = ImageStat.Stat(edges).mean[0]
    hist = gray.histogram()
    total = sum(hist) or 1
    clipped_pct = (sum(hist[248:]) / total) * 100.0
    dark_ratio = sum(hist[:45]) / total

    # Stage A: Filename / UI / 3D Visual Signature Scoring
    fn_low = filename.lower()
    kw_hits = [k for k in ("blender", "3d", "cad", "render", "glb", "mesh", "shader", "vulkan", "ue5", "unreal", "car", "reactor", "pipe", "mcp", "studio") if k in fn_low]

    # Dark-mode 3D viewport / high-contrast rim-lit render signature
    score = 0.0
    if kw_hits:
        score += 0.45
    if dark_ratio >= 0.38 and edge_energy >= 18.0:
        score += 0.35  # Dark viewport/studio backdrop with crisp geometric edges
    if 24.0 <= mean_luma <= 155.0 and clipped_pct < 8.0:
        score += 0.20  # Balanced studio dynamic range

    # Stage B: Optional Local Vision LLM verification via Ollama if running
    vlm_notes = ""
    if score >= 0.45 and shutil.which("ollama"):
        vlm = subprocess.getoutput("ollama list 2>/dev/null | awk 'NR>1 && tolower($1) ~ /(vl|llava|minicpm)/ {print $1; exit}'").strip()
        if vlm:
            prompt = f"Analyze this image ({img_path}) strictly for 3D modeling, Blender shaders, lighting, or CAD principles. Reply JSON: {{\"is_3d\": true/false, \"principle\": \"...\", \"recommended_roughness\": 0.2, \"recommended_emit\": 1.4}}"
            raw = subprocess.getoutput(f"ollama run {vlm} {json.dumps(prompt)} 2>/dev/null")
            if "true" in raw.lower():
                score = min(1.0, score + 0.25)
                vlm_notes = raw[:400]

    # Stage C: Mathematical Physics & PBR Sanity Check
    est_roughness = round(max(0.05, min(0.85, 0.45 - (edge_energy / 160.0))), 3)
    est_emit = round(max(0.8, min(2.4, 2.2 - (clipped_pct * 0.15))), 2)
    math_valid = (0.0 <= est_roughness <= 1.0) and (0.5 <= est_emit <= 3.0) and (clipped_pct < 12.0)

    is_3d = (score >= 0.60) and (dark_ratio > 0.01) and math_valid
    return {
        "is_3d": is_3d,
        "confidence": round(score, 2),
        "mean_luma": round(mean_luma, 1),
        "edge_energy": round(edge_energy, 1),
        "dark_ratio": round(dark_ratio, 2),
        "clipped_white_pct": round(clipped_pct, 2),
        "verified_pbr_math": {
            "target_roughness": est_roughness,
            "safe_max_emission": est_emit,
            "dark_studio_contrast": round(dark_ratio, 2),
            "math_check": "PASSED" if math_valid else "REJECTED"
        },
        "keywords": kw_hits,
        "vlm_notes": vlm_notes
    }

def process_media_file(fp: str):
    base_fn = os.path.basename(fp)
    if IGNORE_PATTERNS.match(base_fn) or not base_fn.startswith(VALID_PREFIXES):
        return
    ext = os.path.splitext(fp)[1].lower()
    if ext not in IMG_EXTS and ext not in VID_EXTS and ext not in BLEND_EXTS:
        return
    try:
        if os.path.getsize(fp) < 8192:
            return
        fhash = sha256_file(fp)
    except OSError:
        return

    conn = sqlite3.connect(DB_PATH)
    already = conn.execute("SELECT 1 FROM observer_seen WHERE file_hash = ?", (fhash,)).fetchone()
    if already:
        conn.close()
        return

    try:
        if ext in BLEND_EXTS:
            dna_json = os.path.join(TMP_FRAMES, "blend_dna.json")
            if os.path.exists(dna_json):
                os.remove(dna_json)
            subprocess.run([
                "proot-distro", "login", "ubuntu",
                "--bind", "/data/data/com.termux/files/home:/root/termux_home",
                "--", "bash", "-c",
                f"ln -sfn /root/termux_home/flg-os ~/flg-os && blender -b '{fp}' --python ~/flg-os/spen/extract_blend_recipe.py -- '{dna_json}'"
            ], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            if os.path.exists(dna_json):
                dna = json.load(open(dna_json))
                mod_key = f"learned_bpy__{fhash[:12]}"
                summary = f"Learned .blend Recipe from {os.path.basename(fp)}: {len(dna.get('materials',[]))} PBR mats, {len(dna.get('lights',[]))} lights, engine={dna.get('engine')}"
                payload = json.dumps({"source_blend": fp, "sha256": fhash, "recipe": dna}, indent=2)
                conn.execute("INSERT OR REPLACE INTO observer_seen (file_hash, file_path, is_3d, confidence, processed_at) VALUES (?, ?, 1, 1.0, ?)", (fhash, fp, time.time()))
                conn.execute("INSERT OR REPLACE INTO knowledge_vault (module_key, domain, file_path, summary, tags, sha256, byte_size, content, updated_at) VALUES (?, 'LEARNED_BPY_RECIPE', ?, ?, 'blend,bpy,recipe,shader,nodes,modifiers,learned', ?, ?, ?, ?)",
                             (mod_key, fp, summary, fhash, len(payload), payload, time.time()))
                print(f"[FLG-3D-OBSERVER] ✔ EXTRACTED .BLEND RECIPE: {summary}", flush=True)
            conn.commit()
            conn.close()
            return
        if ext in IMG_EXTS:
            dh = compute_dhash64(fp)
            prev_dh = [r[0] for r in conn.execute('SELECT file_hash FROM observer_seen WHERE file_hash LIKE "dh:%"').fetchall()]
            if any(hamming_dist_hex(dh, p.split(':')[1]) <= 4 for p in prev_dh):
                conn.execute('INSERT OR IGNORE INTO observer_seen VALUES (?, ?, 0, 0.0, ?)', (fhash, fp, time.time()))
                return
            conn.execute('INSERT OR IGNORE INTO observer_seen VALUES (?, ?, 1, 1.0, ?)', (f'dh:{dh}', fp, time.time()))
            res = analyze_3d_visual_math(fp, os.path.basename(fp))
        else:
            kfs = extract_video_keyframes(fp)
            if not kfs:
                return
            evals = [analyze_3d_visual_math(k, os.path.basename(fp)) for k in kfs]
            res = max(evals, key=lambda x: x["confidence"])

        conn.execute(
            "INSERT OR REPLACE INTO observer_seen (file_hash, file_path, is_3d, confidence, processed_at) VALUES (?, ?, ?, ?, ?)",
            (fhash, fp, 1 if res["is_3d"] else 0, res["confidence"], time.time())
        )

        if res["is_3d"]:
            mod_key = f"learned_3d__{fhash[:12]}"
            summary = (
                f"Learned 3D Method from {os.path.basename(fp)} (conf={res['confidence']}): "
                f"roughness={res['verified_pbr_math']['target_roughness']}, "
                f"max_emit={res['verified_pbr_math']['safe_max_emission']}, "
                f"dark_contrast={res['verified_pbr_math']['dark_studio_contrast']}"
            )
            payload = json.dumps({"source_file": fp, "sha256": fhash, "analysis": res}, indent=2)
            conn.execute("""
                INSERT OR REPLACE INTO knowledge_vault (module_key, domain, file_path, summary, tags, sha256, byte_size, content, updated_at)
                VALUES (?, 'LEARNED_3D_METHOD', ?, ?, 'learned,3d,pbr,lighting,observer,autonomous,math-verified', ?, ?, ?, ?)
            """, (mod_key, fp, summary, fhash, len(payload), payload, time.time()))
            sync_learned_to_master_vault(mod_key, fp, summary, payload, fhash)
            os.system("bash ~/open_media_memory_sheet.sh --no-open >/dev/null 2>&1 &")
            print(f"[FLG-3D-OBSERVER] ✔ FLAGGED & LEARNED: {os.path.basename(fp)} -> {summary}", flush=True)
    except Exception as e:
        print(f"[FLG-3D-OBSERVER] Skip {os.path.basename(fp)}: {e}", flush=True)
    finally:
        try:
            conn.commit()
            conn.close()
        except Exception:
            pass


def sync_learned_to_master_vault(mod_key, fp, summary, payload, fhash):
    import sqlite3, time, zlib
    master_db = os.path.expanduser("~/flg_vault.db")
    if not os.path.exists(master_db):
        return
    try:
        raw = payload.encode("utf-8")
        comp = zlib.compress(raw, level=6)
        ts_str = time.strftime("%Y-%m-%dT%H:%M:%S", time.localtime())
        mconn = sqlite3.connect(master_db, timeout=5.0)
        exists = mconn.execute("SELECT 1 FROM forge_vault WHERE title = ?", (mod_key,)).fetchone()
        if not exists:
            cur = mconn.execute("""
                INSERT INTO forge_vault (ts, category, title, prompt, verified, code_zlib, raw_bytes, stored_bytes)
                VALUES (?, 'LEARNED_3D_METHOD', ?, ?, 1, ?, ?, ?)
            """, (ts_str, mod_key, summary, comp, len(raw), len(comp)))
            rid = cur.lastrowid
            mconn.execute("""
                INSERT INTO forge_fts (title, category, prompt, content_id)
                VALUES (?, 'LEARNED_3D_METHOD', ?, ?)
            """, (mod_key, f"{summary}\n{fp}", str(rid)))
            mconn.execute("INSERT OR IGNORE INTO ingested_hashes (sha256, rel_path) VALUES (?, ?)", (fhash, f"studio_state.db:{mod_key}"))
            mconn.commit()
        mconn.close()
    except Exception as se:
        print(f"[FLG-3D-OBSERVER] Master vault sync warning: {se}", flush=True)

def run_forever():
    init_db()
    if os.path.exists(STOP_FLAG):
        os.remove(STOP_FLAG)
    print("[FLG-3D-OBSERVER] Continuous Forever-Monitor ONLINE. Watching all photos, screenshots & videos...", flush=True)
    while True:
        if os.path.exists(STOP_FLAG):
            print("[FLG-3D-OBSERVER] Stop signal received. Exiting cleanly.", flush=True)
            break
        for root_dir in WATCH_DIRS:
            if not os.path.isdir(root_dir):
                continue
            for r, dirs, files in os.walk(root_dir):
                dirs[:] = [d for d in dirs if not d.startswith(".") and d != "Android"]
                for fn in files:
                    if os.path.exists(STOP_FLAG):
                        break
                    process_media_file(os.path.join(r, fn)); time.sleep(0.15)
        time.sleep(30.0)

if __name__ == "__main__":
    run_forever()
