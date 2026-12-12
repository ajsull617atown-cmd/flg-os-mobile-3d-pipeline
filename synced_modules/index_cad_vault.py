import hashlib, os, re, sqlite3, subprocess, time

FLG_ROOT = os.path.expanduser("~/FLG-OS")
DOCS_DIR = os.path.join(FLG_ROOT, "docs", "cad")
ATTN_DB = os.path.join(FLG_ROOT, "flg-attention-engine", "data", "flg_attention.sqlite3")
os.makedirs(DOCS_DIR, exist_ok=True)

def index_pillar(fname: str, body: str):
    fpath = os.path.join(DOCS_DIR, fname)
    with open(fpath, "w", encoding="utf-8") as f:
        f.write(body.strip() + "\n")

    conn = sqlite3.connect(ATTN_DB, timeout=10.0)
    cur = conn.cursor()
    now = time.time()
    digest = hashlib.sha256(body.encode("utf-8")).hexdigest()
    mtime = os.path.getmtime(fpath)

    existing = cur.execute("SELECT id FROM documents WHERE path = ?", (fpath,)).fetchone()
    if existing:
        doc_id = existing[0]
        for (cid,) in cur.execute("SELECT id FROM chunks WHERE document_id = ?", (doc_id,)).fetchall():
            cur.execute("DELETE FROM knowledge_fts WHERE rowid = ?", (cid,))
        cur.execute("DELETE FROM chunks WHERE document_id = ?", (doc_id,))
        cur.execute("UPDATE documents SET digest=?, modified=?, indexed_at=? WHERE id=?", (digest, mtime, now, doc_id))
    else:
        cur.execute("INSERT INTO documents (path, digest, modified, indexed_at) VALUES (?, ?, ?, ?)", (fpath, digest, mtime, now))
        doc_id = cur.lastrowid

    sections = [s.strip() for s in re.split(r"(?=\n## )", body.strip()) if s.strip()]
    for idx, piece in enumerate(sections):
        cur.execute("INSERT INTO chunks (document_id, chunk_index, content) VALUES (?, ?, ?)", (doc_id, idx, piece))
        cid = cur.lastrowid
        cur.execute("INSERT INTO knowledge_fts (rowid, content) VALUES (?, ?)", (cid, piece))

    cur.execute(
        "INSERT INTO experiences (task, action, outcome, score, verified, created) VALUES (?, ?, ?, 1.0, 1, ?)",
        (f"Ingest CAD pillar: {fname}", "worker_02: Industrial Pipefitter CAD Architect", f"Indexed {len(sections)} FTS5 chunks from {fpath}", now)
    )
    conn.commit()
    conn.close()
    print(f"[INDEXED] {fname} (+{len(sections)} chunks)")
