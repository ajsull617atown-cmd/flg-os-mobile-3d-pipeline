# FLG Math Pillar 13: 3D Spatial Transforms, Quaternions & Raycasting
## Rodrigues Rotation & Minimum-Arc Quaternion
- Rodrigues' Formula (rotate `v` around unit axis `k` by `theta`): `v_rot = v*cos(theta) + cross(k, v)*sin(theta) + k*dot(k, v)*(1 - cos(theta))`.
- Minimum-Arc Port Alignment Quaternion (`n1` to `-n2`): `q = [cross(n1, -n2), 1.0 + dot(n1, -n2)]` (normalized).
## Parallel Transport Frames & Ray-Cylinder Intersection
- Use Bishop (Parallel Transport) frames instead of Frenet-Serret along 3D pipe splines to prevent zero-curvature twist flips.
- Ray-AABB slab intersection (`t_enter <= t_exit`) provides fast BVH broad-phase clash culling for S Pen raycasting.
