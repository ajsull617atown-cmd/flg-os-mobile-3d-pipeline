import hashlib
import os
import sqlite3
import time

HOME = os.path.expanduser("~")
DB_PATH = os.path.join(HOME, "flg-os/memory/studio_state.db")

SEARCH_ROOTS = [
    os.path.join(HOME, "flg-os"),
    os.path.join(HOME, "flg-cad-studio"),
    os.path.join(HOME, "flg-vulkan-compute-proof"),
    HOME
]

VULKAN_EXTS = (".c", ".cpp", ".h", ".hpp", ".vert", ".frag", ".comp", ".glsl", ".spv", ".py", ".sh", ".json", ".flgmesh")
VULKAN_KEYS = ("vulkan", "vk", "spv", "spirv", "shader", "flg_input", "flgmesh", "render", "compute", "mmap", "offscreen")

seen_paths = set()
found_files = []

for root_dir in SEARCH_ROOTS:
    if not os.path.isdir(root_dir):
        continue
    max_depth = 2 if root_dir == HOME else 5
    base_depth = root_dir.rstrip(os.sep).count(os.sep)

    for r, dirs, files in os.walk(root_dir):
        if r.rstrip(os.sep).count(os.sep) - base_depth >= max_depth:
            dirs[:] = []
            continue
        # Skip heavy cache/git folders
        dirs[:] = [d for d in dirs if d not in (".git", "__pycache__", "node_modules", ".cache")]

        for fn in files:
            full = os.path.join(r, fn)
            if full in seen_paths:
                continue
            low = fn.lower()
            if low.endswith(VULKAN_EXTS) and (root_dir != HOME or any(k in low for k in VULKAN_KEYS)):
                seen_paths.add(full)
                found_files.append(full)

os.makedirs(os.path.dirname(DB_PATH), exist_ok=True)
conn = sqlite3.connect(DB_PATH)
cur = conn.cursor()

cur.execute("""
    CREATE TABLE IF NOT EXISTS knowledge_vault (
        id INTEGER PRIMARY KEY AUTOINCREMENT,
        module_key TEXT UNIQUE NOT NULL,
        domain TEXT NOT NULL,
        file_path TEXT NOT NULL,
        summary TEXT NOT NULL,
        tags TEXT NOT NULL,
        sha256 TEXT NOT NULL,
        byte_size INTEGER NOT NULL,
        content TEXT NOT NULL,
        updated_at REAL NOT NULL
    )
""")

print(f"=== [FLG-OS VULKAN & GRAPHICS INVENTORY] Found {len(found_files)} files ===\n")

indexed = 0
for fpath in sorted(found_files):
    size = os.path.getsize(fpath)
    rel_key = os.path.relpath(fpath, HOME).replace("/", "__")
    ext = os.path.splitext(fpath)[1].lower()

    if ext == ".spv":
        with open(fpath, "rb") as f:
            raw = f.read()
        digest = hashlib.sha256(raw).hexdigest()
        content = f"[BINARY_SPIRV_MODULE | {size} bytes | sha256:{digest}]"
        summary = f"Compiled Vulkan SPIR-V binary ({size}B)"
    else:
        with open(fpath, "r", encoding="utf-8", errors="replace") as f:
            content = f.read()
        digest = hashlib.sha256(content.encode("utf-8")).hexdigest()
        first_line = next((ln.strip() for ln in content.splitlines() if ln.strip()), os.path.basename(fpath))
        summary = f"Vulkan/FLG-OS asset: {first_line[:70]}"

    tags = f"vulkan,graphics,flg-os,{ext.lstrip('.')},{os.path.basename(fpath)}"
    cur.execute("""
        INSERT INTO knowledge_vault (module_key, domain, file_path, summary, tags, sha256, byte_size, content, updated_at)
        VALUES (?, 'VULKAN_GRAPHICS', ?, ?, ?, ?, ?, ?, ?)
        ON CONFLICT(module_key) DO UPDATE SET
            file_path=excluded.file_path,
            summary=excluded.summary,
            tags=excluded.tags,
            sha256=excluded.sha256,
            byte_size=excluded.byte_size,
            content=excluded.content,
            updated_at=excluded.updated_at
    """, (rel_key, fpath, summary, tags, digest, size, content, time.time()))
    indexed += 1
    print(f"  ✔ {os.path.relpath(fpath, HOME):<48} ({size:>6}B) -> key: {rel_key}")

conn.commit()
conn.close()
print(f"\n✔ Indexed all {indexed} Vulkan data files & shaders into SQLite Vault ({DB_PATH})")
print("  Auto-fetch any Vulkan file anytime with:")
print("    python3 ~/flg-os/spen/fetch_vault.py \"vulkan\"")
print("    python3 ~/flg-os/spen/fetch_vault.py <module_key> --full")
