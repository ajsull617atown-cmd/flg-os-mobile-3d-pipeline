# FLG PLC Pillar 04: 4-20 mA Analog Scaling, Wire-Break Faults & PID Control
## Linear Engineering Unit Scaling Formula
- `Eng_Val := ((Raw - Raw_Min) / (Raw_Max - Raw_Min)) * (Eng_Max - Eng_Min) + Eng_Min;`
- NAMUR NE43 4-20 mA Fault Detection: Flag sensor open-circuit (`< 3.6 mA`) or short-circuit (`> 21.0 mA`) immediately and force PID loop to safe manual/hold output (`0%`).
## PID Loop & Anti-Windup Rules
- Always clamp integral windup (`0.0% to 100.0%`) when the actuator saturates, and apply a deadband (`+/- 0.5%`) on valve positioners to prevent mechanical hunting and seal wear.
