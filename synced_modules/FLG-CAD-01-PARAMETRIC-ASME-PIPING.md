# FLG CAD Pillar 01: Parametric Feature Tree & ASME Piping Standards

## Overview
FLG Blender Studio uses non-destructive parametric regeneration (`bmesh` + Blender Custom Properties + SQLite ledger) instead of destructive mesh edits. Every pipe, flange, valve, and structural member regenerates mathematically from standard engineering tables.

## ASME B36.10M Carbon Steel Pipe Dimensions (Inches)

| NPS | Outer Diameter (OD) | Sch 40 Wall (WT) | Sch 80 Wall (WT) | Sch 40 Weight (lb/ft) |
| :--- | :--- | :--- | :--- | :--- |
| 1" | 1.315 | 0.133 | 0.179 | 1.68 |
| 2" | 2.375 | 0.154 | 0.218 | 3.65 |
| 3" | 3.500 | 0.216 | 0.300 | 7.58 |
| 4" | 4.500 | 0.237 | 0.337 | 10.79 |
| 6" | 6.625 | 0.280 | 0.432 | 18.97 |
| 8" | 8.625 | 0.322 | 0.500 | 28.55 |
| 10" | 10.750 | 0.365 | 0.594 | 40.48 |
| 12" | 12.750 | 0.406 | 0.688 | 53.52 |

## ASME B16.5 Class 150 Weld-Neck Flange Specs (Inches)

| NPS | Flange OD | Bolt Circle | Bolt Count | Bolt Dia | Flange Thickness |
| :--- | :--- | :--- | :--- | :--- | :--- |
| 2" | 6.00 | 4.75 | 4 | 0.625 | 0.75 |
| 3" | 7.50 | 6.00 | 4 | 0.625 | 0.94 |
| 4" | 9.00 | 7.50 | 8 | 0.625 | 0.94 |
| 6" | 11.00 | 9.50 | 8 | 0.750 | 1.00 |
| 8" | 13.50 | 11.75 | 8 | 0.750 | 1.12 |

## Pipefitter Offset & Elbow Formulas
- True Offset (L): `sqrt(roll**2 + offset**2)`
- Diagonal Travel (T): `sqrt(roll**2 + offset**2 + advance**2)`
- 90-Deg Long Radius (LR) Elbow Take-Off: `1.5 * NPS`
- 90-Deg Short Radius (SR) Elbow Take-Off: `1.0 * NPS`
- 45-Deg Long Radius Elbow Take-Off: `0.62132 * NPS` (`tan(22.5 deg) * 1.5 * NPS`)
- Carbon Steel Pipe Weight (lb/ft): `10.69 * (OD - WT) * WT`
