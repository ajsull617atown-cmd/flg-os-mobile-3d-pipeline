# FLG PLC Pillar 05: Virtual Commissioning & AI Structured Text Verification
## AI-to-PLC Verification Checklist
- 1. Static Guardrails: Reject dynamic memory allocation, unbounded loops, and direct writes to physical `%Q` outputs from multiple rungs/blocks (double-coil hazard).
- 2. Simulation Plant Coupling: Connect simulated PLC tags (`Valve_Cmd`, `Pump_Cmd`) to a first-principles plant model (`Tank_Level`, `Line_PSI`) to test normal cycles and injected sensor faults before deployment.
- 3. Deterministic Tag Naming: Enforce ISA-5.1 tag conventions (`PT_101` Pressure Transmitter, `FV_101` Flow Valve, `P_101A` Pump) across both PLC code and Blender/Vulkan 3D digital twin objects.
