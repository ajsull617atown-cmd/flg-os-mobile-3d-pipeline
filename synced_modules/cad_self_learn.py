import hashlib, os, re, sqlite3, subprocess, time
from typing import List

FLG_ROOT = os.path.expanduser("~/FLG-OS")
ATTN_DB = os.path.join(FLG_ROOT, "flg-attention-engine", "data", "flg_attention.sqlite3")
LEARNED_DIR = os.path.join(FLG_ROOT, "docs", "cad", "learned")
ANTI_MD = os.path.join(LEARNED_DIR, "LEARNED-ANTI-PATTERNS.md")
os.makedirs(LEARNED_DIR, exist_ok=True)

STOPWORDS = {"a","an","the","and","or","for","to","with","in","on","of","create","generate","build","make","cad","script","python","pipe"}
LAST_RECALLED_IDS: List[int] = []

def _ensure_telemetry(conn: sqlite3.Connection):
    conn.execute("CREATE TABLE IF NOT EXISTS doc_telemetry (doc_id INTEGER PRIMARY KEY, uses INTEGER DEFAULT 1, wins INTEGER DEFAULT 1, losses INTEGER DEFAULT 0, score REAL DEFAULT 1.0, updated REAL)")

def build_fts5_query(prompt: str, max_terms: int = 12) -> str:
    tokens = re.findall(r"[a-zA-Z0-9_]+", prompt.lower())
    out, seen = [], set()
    for t in tokens:
        if len(t) >= 2 and t not in STOPWORDS and t not in seen:
            seen.add(t); out.append(f'"{t}"')
            if len(out) >= max_terms: break
    return " OR ".join(out)

def recall_cad_knowledge(prompt: str, top_k: int = 3, max_chars: int = 6000) -> str:
    global LAST_RECALLED_IDS
    LAST_RECALLED_IDS = []
    if not os.path.isfile(ATTN_DB): return "None."
    q = build_fts5_query(prompt)
    if not q: return "None."
    conn = sqlite3.connect(ATTN_DB, timeout=10.0)
    _ensure_telemetry(conn)
    try:
        rows = conn.execute("""
            SELECT d.id, d.path, c.content, bm25(knowledge_fts) AS rank, COALESCE(t.score, 1.0) AS w
            FROM knowledge_fts
            JOIN chunks c ON knowledge_fts.rowid = c.id
            JOIN documents d ON c.document_id = d.id
            LEFT JOIN doc_telemetry t ON d.id = t.doc_id
            WHERE knowledge_fts MATCH ?
            GROUP BY d.id
            ORDER BY (rank * w) ASC
            LIMIT ?
        """, (q, top_k)).fetchall()
    except sqlite3.OperationalError:
        rows = []
    now = time.time()
    blocks, used = [], 0
    for doc_id, path, content, _rank, _w in rows:
        LAST_RECALLED_IDS.append(doc_id)
        conn.execute("INSERT INTO doc_telemetry (doc_id, uses, wins, losses, score, updated) VALUES (?,1,1,0,1.0,?) ON CONFLICT(doc_id) DO UPDATE SET uses=uses+1, updated=?", (doc_id, now, now))
        snip = content.strip()
        if used + len(snip) > max_chars: break
        blocks.append(f"--- SOURCE: {os.path.basename(path)} ---\n{snip}")
        used += len(snip)
    if os.path.isfile(ANTI_MD):
        with open(ANTI_MD, "r", encoding="utf-8") as f:
            anti = f.read().strip()[-1200:]
        if anti: blocks.append(f"--- KNOWN FAILURE MODES TO AVOID ---\n{anti}")
    conn.commit(); conn.close()
    return "\n\n".join(blocks) if blocks else "None."

def record_cad_failure(prompt: str, error_reason: str):
    if not os.path.isfile(ATTN_DB): return
    conn = sqlite3.connect(ATTN_DB, timeout=10.0)
    _ensure_telemetry(conn)
    now = time.time()
    for did in LAST_RECALLED_IDS:
        conn.execute("UPDATE doc_telemetry SET losses=losses+1, score=MAX(0.1, score*0.85), updated=? WHERE doc_id=?", (now, did))
    conn.execute("INSERT INTO experiences (task, action, outcome, score, verified, created) VALUES (?, ?, ?, 0.0, 0, ?)",
                 (f"Failed CAD job: {prompt[:80]}", "worker_02: Anti-Pattern Logger", error_reason[:300], now))
    conn.commit(); conn.close()
    entry = f"- **{prompt[:60]}**: `{error_reason.strip().splitlines()[-1][:140]}`\n"
    existing = open(ANTI_MD, "r", encoding="utf-8").read() if os.path.isfile(ANTI_MD) else "# Learned CAD Anti-Patterns\n"
    if entry not in existing:
        lines = (existing + entry).splitlines()[-25:]
        with open(ANTI_MD, "w", encoding="utf-8") as f: f.write("\n".join(lines) + "\n")

def learn_and_commit_cad(prompt: str, code_file: str) -> bool:
    if not os.path.isfile(code_file) or not os.path.isfile(ATTN_DB): return False
    code = open(code_file, "r", encoding="utf-8").read()
    slug = re.sub(r"[^a-zA-Z0-9_]+", "_", prompt.lower()).strip("_")[:40]
    shash = hashlib.sha1(prompt.encode("utf-8")).hexdigest()[:6]
    md_path = os.path.join(LEARNED_DIR, f"LEARNED-{slug}-{shash}.md")
    md_body = f"# Learned Pipefitter CAD Skill: {prompt}\n\n```python\n{code.strip()}\n```\n"
    with open(md_path, "w", encoding="utf-8") as f: f.write(md_body)
    now = time.time()
    digest = hashlib.sha256(md_body.encode("utf-8")).hexdigest()
    conn = sqlite3.connect(ATTN_DB, timeout=10.0)
    _ensure_telemetry(conn)
    for did in LAST_RECALLED_IDS:
        conn.execute("UPDATE doc_telemetry SET wins=wins+1, score=MIN(2.5, score*1.12), updated=? WHERE doc_id=?", (now, did))
    cur = conn.cursor()
    ex = cur.execute("SELECT id FROM documents WHERE path = ?", (md_path,)).fetchone()
    if ex:
        doc_id = ex[0]
        for (cid,) in cur.execute("SELECT id FROM chunks WHERE document_id = ?", (doc_id,)).fetchall():
            cur.execute("DELETE FROM knowledge_fts WHERE rowid = ?", (cid,))
        cur.execute("DELETE FROM chunks WHERE document_id = ?", (doc_id,))
        cur.execute("UPDATE documents SET digest=?, modified=?, indexed_at=? WHERE id=?", (digest, now, now, doc_id))
    else:
        cur.execute("INSERT INTO documents (path, digest, modified, indexed_at) VALUES (?, ?, ?, ?)", (md_path, digest, now, now))
        doc_id = cur.lastrowid
    cur.execute("INSERT INTO chunks (document_id, chunk_index, content) VALUES (?, 0, ?)", (doc_id, md_body))
    cur.execute("INSERT INTO knowledge_fts (rowid, content) VALUES (?, ?)", (cur.lastrowid, md_body))
    cur.execute("INSERT INTO doc_telemetry (doc_id, uses, wins, losses, score, updated) VALUES (?,1,1,0,1.15,?) ON CONFLICT(doc_id) DO UPDATE SET wins=wins+1, score=MIN(2.5, score*1.12), updated=?", (doc_id, now, now))
    cur.execute("INSERT INTO experiences (task, action, outcome, score, verified, created) VALUES (?, ?, ?, 1.0, 1, ?)", (f"Self-learn CAD job: {prompt}", "worker_02: Industrial Pipefitter CAD Architect", f"Indexed & committed {md_path}", now))
    conn.commit(); conn.close()
    if os.path.isdir(os.path.join(FLG_ROOT, ".git")):
        subprocess.run(["git", "add", "docs/cad/learned"], cwd=FLG_ROOT, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        subprocess.run(["git", "commit", "-m", f"FLG Self-Learn CAD: {prompt[:48]}", "--", "docs/cad/learned"], cwd=FLG_ROOT, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    return True
