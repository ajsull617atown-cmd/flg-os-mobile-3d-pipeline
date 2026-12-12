import os, glob, sqlite3, hashlib

FLG = os.path.expanduser("~/FLG-OS")
STUDIO_DB = f"{FLG}/memory/studio_state.db"

def sync_to_obsidian():
    if not os.path.exists(STUDIO_DB):
        return 0
    conn = sqlite3.connect(f"file:{STUDIO_DB}?mode=ro", uri=True)
    rows = conn.execute("SELECT sig, domain, title, payload FROM recipes_fts").fetchall()
    conn.close()

    targets = [f"{FLG}/docs/obsidian_vault/Evidence_Hooks"]
    live = glob.glob("/storage/emulated/0/**/.obsidian/workspace-mobile.json", recursive=True)
    if live:
        vault_root = os.path.dirname(os.path.dirname(live[0]))
        targets.append(os.path.join(vault_root, "FLG-KNOWLEDGE", "Research", "Evidence_Hooks"))

    for t in targets:
        os.makedirs(t, exist_ok=True)
        for sig, domain, title, payload in rows:
            h = hashlib.sha256(f"{sig}|{domain}|{title}|{payload}".encode()).hexdigest()
            with open(os.path.join(t, f"{sig}_{domain}.md"), "w", encoding="utf-8") as f:
                f.write(f"---\nsig: {sig}\ndomain: {domain}\nevidence_sha256: {h}\nbelts: [Belt-1-Vault, Belt-9-Self-Learning]\n---\n\n# {title} (`{sig}`)\n\n- **Domain:** #{domain}\n- **Links:** [[FLG System Overview]] | [[Obsidian Integration]]\n- **Payload:** `{payload}`\n")
    return len(rows)

if __name__ == "__main__":
    print("Obsidian Synced Records:", sync_to_obsidian())
