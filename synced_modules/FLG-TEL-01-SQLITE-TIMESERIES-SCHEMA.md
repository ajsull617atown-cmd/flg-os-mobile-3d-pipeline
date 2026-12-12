# FLG Telemetry Pillar 01: High-Throughput SQLite Time-Series Schema
## Clustered Time-Series Table Design
- Use `WITHOUT ROWID` and `STRICT` typing on `(tag_id, ts_ms)` primary keys so sequential sensor samples write to contiguous B-tree pages without secondary index overhead.
- Schema template:
  `CREATE TABLE telemetry_raw (tag_id INTEGER NOT NULL, ts_ms INTEGER NOT NULL, val REAL NOT NULL, quality INTEGER DEFAULT 192, PRIMARY KEY (tag_id, ts_ms)) WITHOUT ROWID, STRICT;`
- Integer Tag Dictionary: Map ISA-5.1 string tags (`PT_101`, `FV_101`, `GPU_TEMP`) to compact `INTEGER` `tag_id` keys in a `tags` lookup table to cut storage by >70%.
