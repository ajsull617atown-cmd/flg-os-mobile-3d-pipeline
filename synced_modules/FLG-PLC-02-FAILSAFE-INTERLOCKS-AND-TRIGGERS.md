# FLG PLC Pillar 02: Fail-Safe Interlocking, Seal-In Logic & Edge Triggers
## Fail-Safe Boolean & Physical Wiring Rules
- Hardware E-Stops, low-level switches, and high-pressure trips MUST be Normally Closed (NC = `TRUE` when healthy) so wire breaks or power loss immediately de-energize outputs.
- Standard Seal-In (Start/Stop) Pattern in ST:
  `Motor_Run := (Start_PB OR Motor_Run) AND Stop_PB_NC AND Overload_OK AND Interlock_OK;`
## Edge Detection (`R_TRIG` / `F_TRIG`) & Anti-Restart
- Never trigger state transitions or fault resets on a sustained `TRUE` level; always use rising-edge detection (`R_TRIG`) so a stuck push-button cannot continuously clear faults or cycle actuators.
