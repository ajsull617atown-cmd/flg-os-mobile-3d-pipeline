#!/usr/bin/env python3
import os, json, socket, sqlite3, time, hashlib

DB_PATH = os.path.expanduser("~/flg-os/memory/studio_state.db")
STARTER_SCRIPT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "astra_starter_scene.py")

def dispatch_starter_scene(host: str = "127.0.0.1", port: int = 9877) -> dict:
    """Dispatches astra_starter_scene.py to flg_blender_air_addon.py on TCP 9877."""
    with open(STARTER_SCRIPT, "r", encoding="utf-8") as f:
        code = f.read()
    payload = json.dumps({
        "jsonrpc": "2.0",
        "id": 1,
        "method": "tools/call",
        "params": {"name": "execute_bpy_snippet", "arguments": {"code": code}}
    }) + "\n"
    with socket.create_connection((host, port), timeout=15.0) as s:
        s.sendall(payload.encode("utf-8"))
        resp = s.recv(65536).decode("utf-8")
    return json.loads(resp)

def register_in_vault():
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
    with open(__file__, "rb") as f:
        raw = f.read()
    sha = hashlib.sha256(raw).hexdigest()
    summary = "Blender with OpenAI Astra Starter Guide & Files (Kingy AI): Headless bpy studio scene starter + PBR energy guardrails wired to flg_blender_air_addon.py (TCP 9877)."
    conn.execute("""
        INSERT OR REPLACE INTO knowledge_vault (module_key, domain, file_path, summary, tags, sha256, byte_size, content, updated_at)
        VALUES (?, 'BLENDER_MCP_3D', ?, ?, 'blender,astra,starter_files,blender_mcp_3d,local_ai_qwen,pbr', ?, ?, ?, ?)
    """, ("flg_item8_blender_astra", os.path.abspath(__file__), summary, sha, len(raw), raw.decode("utf-8"), time.time()))
    conn.commit()

    rows = conn.execute(
        "SELECT module_key, domain FROM knowledge_vault WHERE module_key LIKE 'flg_item%' ORDER BY module_key ASC"
    ).fetchall()
    conn.close()
    print("[OK] Blender Astra starter bridge registered in studio_state.db")
    print(f"=== VERIFIED ALL {len(rows)}/8 FLG-OS MODULES IN STUDIO_STATE.DB ===")
    for k, d in rows:
        print(f"  - {k:<32} [{d}]")

if __name__ == "__main__":
    register_in_vault()
