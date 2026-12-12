# FLG CNC Pillar 02: Feeds & Speeds, Chip Load & 4-Axis Rotary Pipe Cutting
## Spindle RPM & Linear Feed Equations
- Spindle Speed (RPM): `RPM = (SFM * 3.8197) / Tool_Dia_in` (Metric: `RPM = (Vc_m_min * 1000.0) / (pi * Tool_Dia_mm)`).
- Linear Feed Rate (`IPM` or `mm/min`): `Feed = RPM * Flutes * Chip_Load_Per_Tooth`.
- Baseline Carbide SFM: Carbon Steel (`A106/A105`) = `250-350 SFM`; 316L Stainless = `120-180 SFM`; 6061 Aluminum = `600-1000 SFM`.
## 4-Axis Rotary Pipe Bevel & Saddle Cutting (`X-Z-A`)
- Convert circumferential surface velocity `V_surf` (mm/min) on pipe `OD` into rotary `A`-axis angular feed (deg/min):
  `Feed_A_deg_min = (V_surf / (pi * OD_mm)) * 360.0`.
- Plasma / Laser Torch Bevel Compensation: Offset torch `Z` and tilt angle `B` by `37.5 deg` while maintaining constant standoff height (`1.5 mm` laser, `3.0 mm` plasma) along the saddle curve `y(beta)`.
