# FLG PLC Pillar 03: Structured Text Finite State Machines (FSM) & Step Watchdogs
## Canonical `CASE` State Machine Pattern
- Number states in increments of 10 (`0=IDLE, 10=PRE_CHECK, 20=FILL_VALVE_OPEN, 30=PRESSURIZE, 40=DRAIN, 900=FAULT`) so intermediate steps can be inserted without renumbering.
- Always default outputs safely at the top of the cycle or assign explicitly per state to prevent unintended latched outputs.
- Pair every active actuator state with an IEC `TON` (On-Delay Timer) step watchdog: if `Step_Timer.Q` triggers before the limit switch confirms motion, jump immediately to `State := 900` (Fault).
## Canonical ST Template
```iecst
Step_Timer(IN := (State <> Last_State) = FALSE AND (State > 0) AND (State < 900), PT := T#10S);
Last_State := State;
CASE State OF
    0: Valve_Cmd := FALSE; IF Start_Trig.Q AND System_Ready THEN State := 10; END_IF;
    10: Valve_Cmd := TRUE; IF Limit_Open THEN State := 20; ELSIF Step_Timer.Q THEN Fault_Code := 101; State := 900; END_IF;
    900: Valve_Cmd := FALSE; Alarm_Active := TRUE; IF Reset_Trig.Q AND Fault_Cleared THEN State := 0; END_IF;
END_CASE;
```
