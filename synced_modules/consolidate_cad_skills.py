import hashlib, os, sqlite3, subprocess

FLG_ROOT = os.path.expanduser("~/FLG-OS")
ATTN_DB = os.path.join(FLG_ROOT, "flg-attention-engine", "data", "flg_attention.sqlite3")
LEARNED_DIR = os.path.join(FLG_ROOT, "docs", "cad", "learned")
ARCHIVE_DIR = os.path.join(LEARNED_DIR, "archive")
os.makedirs(ARCHIVE_DIR, exist_ok=True)

def consolidate():
    conn = sqlite3.connect(ATTN_DB, timeout=10.0)
    cur = conn.cursor()
    seen_code_hashes = {}
    pruned = 0

    for fname in sorted(os.listdir(LEARNED_DIR)):
        if not fname.startswith("LEARNED-") or fname == "LEARNED-ANTI-PATTERNS.md" or not fname.endswith(".md"):
            continue
        fpath = os.path.join(LEARNED_DIR, fname)
        body = open(fpath, "r", encoding="utf-8").read()
        code_only = body.split("```python")[-1]
        chash = hashlib.sha256(code_only.strip().encode("utf-8")).hexdigest()

        row = cur.execute("SELECT d.id, COALESCE(t.score, 1.0) FROM documents d LEFT JOIN doc_telemetry t ON d.id = t.doc_id WHERE d.path = ?", (fpath,)).fetchone()
        doc_id, score = row if row else (None, 1.0)

        if chash in seen_code_hashes or score < 0.25:
            os.replace(fpath, os.path.join(ARCHIVE_DIR, fname))
            if doc_id:
                for (cid,) in cur.execute("SELECT id FROM chunks WHERE document_id = ?", (doc_id,)).fetchall():
                    cur.execute("DELETE FROM knowledge_fts WHERE rowid = ?", (cid,))
                cur.execute("DELETE FROM chunks WHERE document_id = ?", (doc_id,))
                cur.execute("DELETE FROM documents WHERE id = ?", (doc_id,))
                cur.execute("DELETE FROM doc_telemetry WHERE doc_id = ?", (doc_id,))
            pruned += 1
        else:
            seen_code_hashes[chash] = fpath

    conn.commit()
    cur.execute("VACUUM")
    conn.close()
    print(f"[SLEEP CYCLE COMPLETE] Active unique skills={len(seen_code_hashes)}, Archived/pruned={pruned}")

    if pruned > 0 and os.path.isdir(os.path.join(FLG_ROOT, ".git")):
        subprocess.run(["git", "add", "docs/cad/learned"], cwd=FLG_ROOT, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        subprocess.run(["git", "commit", "-m", f"FLG Sleep Cycle: Consolidated CAD skills (-{pruned} redundant/low-score)", "--", "docs/cad/learned"], cwd=FLG_ROOT, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

if __name__ == "__main__":
    consolidate()
