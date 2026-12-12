# FLG Telemetry Pillar 05: Real-Time WebSocket Streaming & Backpressure Control
## Low-Latency Twin Streaming Architecture (Port 8808)
- Decouple Ingestion from Broadcast: Collector loop pushes latest tag snapshot into an in-memory `LatestValueTable` (`dict[tag_id] -> (ts_ms, val, quality)`); WebSocket broadcaster ticks at fixed `30 Hz` (`33.3 ms`) sending only changed tags (`delta frame`).
- Backpressure Drop-Oldest Policy: Assign each connected WebSocket client a bounded `asyncio.Queue(maxsize=4)`; if `QueueFull`, drop the stale frame and enqueue the newest telemetry frame so a slow browser tab never stalls the PLC/Vulkan loop.
- Compact Frame Format: Send flat arrays `[tag_id, ts_ms, val, quality]` or binary `struct.pack('<Iqfi', ...)` instead of verbose nested JSON objects.
