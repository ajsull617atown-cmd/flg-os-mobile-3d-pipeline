# FLG CAD Pillar 04: Live Bill of Materials (BOM) & Cut-List Engine

## Overview
Every `add_cyl_bm` and `add_box_bm` call records dimensional and material telemetry into an assembly BOM dictionary, exporting a `.bom.json` cut-list alongside `.glb` meshes for the FLG Vulkan HUD.

## Material Density Table (kg/m^3)
- `0` Carbon Steel (ASTM A106 Gr. B): `7850.0 kg/m^3`
- `1` Naval Brass / Bronze (ASTM B62): `8530.0 kg/m^3`
- `2` 316 Stainless Steel (ASTM A312): `8000.0 kg/m^3`
- `3` Schedule 80 PVC: `1400.0 kg/m^3`

## Cut-List & Mass Calculation Formula
```python
import math

DENSITY_MAP = {0: 7850.0, 1: 8530.0, 2: 8000.0, 3: 1400.0}

def compute_pipe_mass_kg(od_m: float, wt_m: float, length_m: float, mat_idx: int = 0) -> float:
    r_out = od_m * 0.5
    r_in = max(0.0, r_out - wt_m)
    vol_m3 = math.pi * (r_out**2 - r_in**2) * length_m
    return round(vol_m3 * DENSITY_MAP.get(mat_idx, 7850.0), 3)
```
