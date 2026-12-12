# FLG CAD Pillar 11: B-Rep to Blender & Vulkan Mesh Conditioning
## Tessellation & Export Rules
- Deflection: `tolerance=0.05 mm` (`<= 2"`), `0.15 mm` (`>= 3"`), `angularTolerance=0.10 rad`.
- Export `.glb` with `+Y Up`, `Triangulate Faces`, split normals `> 35 deg`, packed ORM textures, and `>= 25.4 mm` (`1.0"`) minimum pipe-to-pipe clearance.
