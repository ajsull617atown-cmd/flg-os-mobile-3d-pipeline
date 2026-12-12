# FLG PLC Pillar 01: IEC 61131-3 Scan Cycle & Language Selection
## Deterministic Scan Cycle Rules
- Every PLC scan executes sequentially: `1. Read Physical Inputs -> 2. Solve Logic -> 3. Write Physical Outputs -> 4. Diagnostics`.
- NEVER write unbounded `WHILE` or `REPEAT` loops inside cyclic PLC tasks; unbounded loops exceed the Watchdog Timer (`10 ms - 100 ms`) and halt the CPU.
## Ladder Diagram (LD) vs. Structured Text (ST)
- Use Ladder Diagram (LD) for boolean safety interlocks, permissive chains, and physical E-Stop/relay visualization that maintenance technicians troubleshoot on the floor.
- Use Structured Text (ST) for finite state machines (`CASE`), PID/analog scaling math, array indexing, string/recipe parsing, and complex kinematic calculations.
