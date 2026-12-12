# FLG Telemetry Pillar 04: Deadband & Swinging Door Trending Compression
## Exception-Based Historian Compression
- Deadband Gate: Only persist a new sample if `abs(current_val - last_stored_val) >= tag_deadband` OR `(ts_ms - last_stored_ts) >= max_heartbeat_ms` (e.g. `5000 ms`).
- Swinging Door Trending (SDT): Track upper and lower pivot slopes from the last archived point; archive the prior point whenever a new sample opens the slope corridor wider than `compression_deviation`, preserving sharp peaks and inflection points linearly.
