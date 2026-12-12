# FLG CAD Pillar 02: Constraint-Based Port-to-Port Assembly Mates

## Overview
Instead of manual eyeballing, every FLG CAD component defines explicit Connection Ports (`origin`, `normal`, `nps`, `rating`, `face_type`). Mating two parts computes a rigid 4x4 transform aligning `src_normal` flush against `-dst_normal`.

## Port Data Structure
```python
port = {
    "id": "P0",
    "origin": (0.0, 0.0, 1.2),
    "normal": (0.0, 0.0, 1.0),
    "nps": 6.0,
    "rating": 150,
    "face": "RF"
}
```

## Exact 4x4 Matrix Mate Solver (`mathutils`)
```python
from mathutils import Matrix, Vector

def solve_port_mate(src_port: dict, dst_port: dict, twist_deg: float = 0.0) -> Matrix:
    if abs(src_port["nps"] - dst_port["nps"]) > 1e-3:
        raise ValueError(f"NPS mismatch: {src_port['nps']} vs {dst_port['nps']}")
    s_o = Vector(src_port["origin"])
    s_n = Vector(src_port["normal"]).normalized()
    d_o = Vector(dst_port["origin"])
    d_n = Vector(dst_port["normal"]).normalized()

    align_q = s_n.rotation_difference(-d_n)
    twist_m = Matrix.Rotation(twist_deg * 0.0174532925, 4, d_n)
    rot_m = twist_m @ align_q.to_matrix().to_4x4()
    delta = d_o - (rot_m @ s_o)
    return Matrix.Translation(delta) @ rot_m
```
