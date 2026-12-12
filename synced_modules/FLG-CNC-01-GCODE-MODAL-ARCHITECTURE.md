# FLG CNC Pillar 01: RS-274D G-Code & M-Code Modal Safety Architecture
## Mandatory Safe-Start Header & Coordinate Frames
- Always begin every CNC program with an explicit modal reset line:
  `G90 G94 G17 G40 G49 G80` (Absolute coords, Feed/min, XY plane, Cancel cutter comp, Cancel tool length offset, Cancel canned cycles) followed by `G21` (mm) or `G20` (inch) and `G54` (Work Coordinate System).
- Core Motion & Arc Codes:
  - `G00`: Rapid non-cutting positioning (always retract `Z` to safe clearance plane BEFORE rapid `X/Y` moves).
  - `G01`: Linear feed interpolation (`F` mm/min or IPM).
  - `G02` / `G03`: Clockwise / Counter-Clockwise helical/circular interpolation using signed incremental center offsets `I, J, K` (safer than `R` for arcs `> 180 deg`).
- Spindle & Coolant M-Codes: `M03 S<rpm>` (Spindle CW), `M05` (Spindle Stop), `M08`/`M09` (Flood Coolant On/Off), `M06 T<n>` (Tool Change), `M30` (Program End & Rewind).
