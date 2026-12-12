# FLG Industrial Pillar 05: Industrial AI Guardrails, Determinism & OT Security
## Hard Verification & Human-in-the-Loop Gates
- Never allow an LLM to write directly to live PLC actuators or unverified production CNC/weld files without passing deterministic physics, collision, and bounds validators.
- Keep AI code generation sandboxed with strict timeouts, read-only reference vaults, and versioned Git audit trails.
## OT / Edge Cybersecurity Essentials
- Enforce VLAN segmentation between OT control networks (PLCs/Modbus) and IT/AI analytics nodes, paired with encrypted OPC UA/TLS transport and anomaly logging.
