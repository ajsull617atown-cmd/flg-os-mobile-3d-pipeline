# FLG Telemetry Pillar 02: SQLite WAL Pragmas & Batched Ring-Buffer Ingestion
## Production Mobile Historian Pragmas
- Always initialize historian connections with:
  `PRAGMA journal_mode=WAL; PRAGMA synchronous=NORMAL; PRAGMA temp_store=MEMORY; PRAGMA mmap_size=67108864; PRAGMA cache_size=-16000;`
- Batched Micro-Flush Rule: Buffer incoming MQTT/WebSocket samples in RAM and flush via `executemany()` every `100 ms - 250 ms` (or `500` rows) in a single transaction—never commit per single sample.
- Quality Codes (OPC UA / IEC): `192` = Good, `64` = Uncertain/Stale, `0` = Bad/Sensor Fault.
