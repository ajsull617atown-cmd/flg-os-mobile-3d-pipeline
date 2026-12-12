# FLG Governor Pillar 01: 4-Tier Cognitive Routing & Thermal Load Governance
## 4-Tier Escalation Hierarchy (Fastest & Lowest-Heat First)
- Tier 0 (Deterministic Math/Lookup, 0ms LLM): Route ASME pipe dimensions, rolling offsets, Darcy head loss, Barlow hoop stress, and CNC feeds/speeds straight to `flg_cad_standards.py` with zero model spin-up.
- Tier 1 (Direct FTS5 Vault Hit, <8ms): If BM25 + telemetry score resolves reference specs or formulas directly, return the verified vault chunk without waking an LLM.
- Tier 2 (Single-Worker Focused Synthesis): Route single-domain codegen (CAD, PLC, or GLSL) to 1 specialist worker with <= 2,200 chars of injected context to minimize KV-cache RAM and heat.
- Tier 3 (Multi-Worker Swarm): Allow 2-4 concurrent workers ONLY when a prompt spans multiple domains AND SoC temperature < 48C with > 2.0 GB available RAM.
## Thermal & Memory Protection Thresholds (Note 20 Ultra / Adreno 650)
- COOL (< 42C): Max 4 workers, 4,500-char context budget.
- WARM (42C - 48C): Max 2 workers, 2,500-char context budget.
- HOT (48C - 54C): Max 1 worker, 1,200-char context budget; pause background compaction.
- CRITICAL (> 54C or < 1.5 GB available RAM): Suspend LLM execution; serve Tier 0 deterministic solvers + Tier 1 FTS5 vault lookups only.
