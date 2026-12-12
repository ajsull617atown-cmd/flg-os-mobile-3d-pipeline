# FLG Blender Pillar 04: S Pen Hover Raycasting & Live Fitment Shader Attributes
## Microsecond Viewport Raycast & GPU Highlighting
- Convert S Pen 2D screen coordinates `(x, y)` to 3D world ray via `bpy_extras.view3d_utils.region_2d_to_origin_3d` and `region_2d_to_vector_3d`.
- Call `hit, loc, norm, idx, obj, mat = bpy.context.scene.ray_cast(bpy.context.evaluated_depsgraph_get(), origin, direction)`.
- Zero-Material-Swap Highlighting: Drive emissive hover/pass/clash highlights using an `Attribute` shader node (`Attribute Type = OBJECT`, `Name = "flg_state"`) so setting `obj["flg_state"] = 1.0` (hover), `2.0` (valid mate), or `-1.0` (BVH clash) updates viewport color instantaneously without duplicating materials.
