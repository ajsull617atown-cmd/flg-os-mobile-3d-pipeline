# FLG S Pen Pillar 03: 2D S Pen Stroke to 3D CAD Working-Plane Unprojection
## Ray-Plane Intersection for 3D Pipe Routing
- Cast a 3D ray `R(t) = O + t * D` from the camera through the normalized S Pen screen coordinate `(ndc_x, ndc_y)` using `inverse(ViewProj)`.
- Intersect `R(t)` against the active CAD construction plane `(P_plane, N_plane)` anchored at the currently hovered or snapped pipe port:
  `t = dot(P_plane - O, N_plane) / dot(D, N_plane)` -> `P_world = O + t * D`.
- Barrel-Button Plane Lock (`BUTTON_STYLUS_PRIMARY`): Pressing the S Pen side button toggles the active routing plane between `XZ` (horizontal floor plan), `XY` (front elevation), and `YZ` (side elevation) while preserving the current port anchor.
