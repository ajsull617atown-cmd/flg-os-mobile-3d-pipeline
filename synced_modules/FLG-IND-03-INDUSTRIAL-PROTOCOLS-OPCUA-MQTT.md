# FLG Industrial Pillar 03: Industrial Protocols (OPC UA, Modbus TCP, MQTT) & Edge Bridges
## Protocol Selection Matrix
- Modbus RTU / TCP: Lightweight register polling for legacy sensors, power meters, and pumps; zero built-in encryption (isolate on local OT VLAN).
- OPC UA: Industrial semantic standard with built-in encryption, certificate auth, and structured object metadata (units, limits, machine state).
- MQTT (Pub/Sub): Lightweight decoupled message broker ideal for streaming high-frequency telemetry from edge gateways into SQLite/TimescaleDB historians and Blender/Vulkan digital twins.
## Layered Control Separation Rule
- PLCs (Siemens S7, Allen-Bradley) retain deterministic sub-10ms hard real-time safety and actuation logic; Edge AI sits above as a supervisory optimization, anomaly detection, and digital-twin visualization layer.
