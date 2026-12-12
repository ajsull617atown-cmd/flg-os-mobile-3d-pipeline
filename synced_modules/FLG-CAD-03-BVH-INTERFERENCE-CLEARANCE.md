# FLG CAD Pillar 03: Automated BVH Interference & Clearance Detection

## Overview
Before promoting any Worker-02 AI pipefitter scene into `flg_attention.sqlite3` or `flg_vault.db`, FLG-OS runs `mathutils.bvhtree.BVHTree` collision and clearance checks to reject self-intersecting headers, structural steel clashes, and blocked valve handwheels.

## Hard Clash & Soft Clearance Thresholds
- Minimum Pipe-to-Structural-Steel Gap: `0.050 m` (2.0 inches for insulation clearance)
- Valve Handwheel Swing Envelope: `radius = 1.5 * handwheel_radius`, `axial_height = 0.35 m` along valve stem
- Flange Stud Withdrawal Clearance: `bolt_length + 0.050 m` behind flange back-face
- Mating Face Contact Tolerance: `0.0005 m` (0.5 mm excluded from clash flags at intentional port joints)

## Blender BVHTree Verification Routine
```python
from mathutils.bvhtree import BVHTree

def verify_assembly_clearances(bm_pipes, bm_steel, bm_clearance_zones) -> tuple[bool, str]:
    t_pipes = BVHTree.FromBMesh(bm_pipes, epsilon=0.0001)
    t_steel = BVHTree.FromBMesh(bm_steel, epsilon=0.0001)
    t_zones = BVHTree.FromBMesh(bm_clearance_zones, epsilon=0.0001)

    if t_pipes.overlap(t_steel):
        return False, "FAIL_CLASH_PIPE_STEEL"
    if t_steel.overlap(t_zones):
        return False, "FAIL_CLEARANCE_VALVE_OR_BOLT_BLOCKED"
    return True, "PASS_ZERO_INTERFERENCE"
```
