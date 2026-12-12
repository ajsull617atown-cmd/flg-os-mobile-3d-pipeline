# FLG Math Pillar 17: Parametric Elbow Sweeps, Analytical SDFs & Mesh Volume
## Parametric Elbow Surface & Outward Normal
- Bend radius `R`, pipe radius `r`, sweep angle `u`, cross-section angle `v`:
  `P(u,v) = [(R + r*cos(v))*cos(u), (R + r*cos(v))*sin(u), r*sin(v)]`, `N(u,v) = [cos(v)*cos(u), cos(v)*sin(u), sin(v)]`.
## Analytical SDFs & Watertight Mesh Mass
- Torus SDF: `length(vec2(length(p.xz) - R, p.y)) - r`.
- Exact Triangulated Volume: `V = abs(sum(dot(v0, cross(v1, v2)))) / 6.0` (verifies closed manifold & BOM mass).
