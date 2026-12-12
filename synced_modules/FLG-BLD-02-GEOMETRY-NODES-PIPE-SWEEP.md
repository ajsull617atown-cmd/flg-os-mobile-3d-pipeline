# FLG Blender Pillar 02: Geometry Nodes Procedural Pipe Sweep Architecture
## Reusable `FLG_Pipe_Sweep_GN` Node Graph
- Input Geometry: Polyline `Curve` representing pipe centerline waypoints (sharp vertices at elbow intersections).
- Node Chain:
  1. `Fillet Curve` (`Mode = POLY`, `Radius = 1.5 * NPS` for 90° LR elbows, `Count = 12` segments): Automatically rounds every sharp corner into an exact ASME B16.9 bend radius.
  2. `Curve to Mesh`: Sweeps an outer `Curve Circle` (`Radius = OD / 2`, `Resolution = 32`) and inner bore `Curve Circle` (`Radius = ID / 2`) with `Fill Caps = True` so cut pipe ends show true wall thickness.
  3. `Set Shade Smooth` + `Edge Angle` split (`> 35 deg`): Keeps cylindrical barrels smooth while preserving crisp beveled end faces.
