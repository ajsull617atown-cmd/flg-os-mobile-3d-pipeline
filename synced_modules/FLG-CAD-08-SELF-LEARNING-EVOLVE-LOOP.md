# FLG CAD Pillar 08: Closed-Loop FTS5 + Git Self-Learning Architecture

## Storage Separation Rule
- `flg_attention.sqlite3`: Canonical Markdown documents (`documents`), chunked text (`chunks`), `knowledge_fts` FTS5 index, and `experiences` (`verified=1`).
- `flg_vault.db` (Belt 8): Runtime GPU/spatial telemetry (`experience_ledger`, `learned_directions`, `niche_elites`).

## Five-Step Self-Learning Promotion Pipeline
1. **Sub-Millisecond Recall:** Query `SELECT content FROM knowledge_fts WHERE knowledge_fts MATCH ? LIMIT 4` before waking Ollama.
2. **Constrained Generation:** Dispatch Worker-02 (`qwen2.5-coder`) with retrieved ASME/BVH rules and unload immediately (`keep_alive: 0`).
3. **BVH Verification Gate:** Validate zero structural clashes via `BVHTree.FromBMesh(bm).overlap(...)`.
4. **Canonical Indexing:** Write verified Python/Markdown artifact to `docs/cad/learned/`, hash SHA-256 into `documents`, insert chunks into `chunks` + `knowledge_fts`, and log `verified=1` in `experiences`.
5. **Immutable Git Snapshot:** Run `git add docs/cad && git commit -m "FLG Self-Learn: <skill_name>"` so knowledge persists across rebuilds.
