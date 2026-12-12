# FLG Telemetry Pillar 03: Time-Bucket Rollups & Tiered Retention
## SQLite `time_bucket` Rollup Query Pattern
- Group raw millisecond timestamps into fixed intervals (`bucket_ms = 1000` for 1s, `60000` for 1m):
  `SELECT tag_id, (ts_ms / 60000) * 60000 AS bucket_ms, MIN(val), MAX(val), AVG(val), COUNT(*) FROM telemetry_raw WHERE ts_ms >= ? AND ts_ms < ? GROUP BY tag_id, bucket_ms;`
## 3-Tier Retention Policy
- Tier 1 (`telemetry_raw`): High-rate `10 Hz - 100 Hz` samples, retained `24 hours`.
- Tier 2 (`telemetry_1m`): `1-minute` min/max/avg rollups, retained `30 days`.
- Tier 3 (`telemetry_1h`): `1-hour` summaries + fault/alarm events, retained permanently in Git/Vault snapshots.
