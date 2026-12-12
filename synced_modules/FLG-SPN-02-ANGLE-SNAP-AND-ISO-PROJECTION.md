# FLG S Pen Pillar 02: Fitting Angle Quantization & Isometric Axis Snapping
## Snapping Freehand Vertices to ASME Elbow Angles
- At each RDP interior vertex `B` between segments `AB` and `BC`, compute bend deflection angle `theta = acos(clamp(dot(normalize(B - A), normalize(C - B)), -1.0, 1.0))`.
- Snap `theta` within `+/- 12 deg` tolerance to canonical ASME fitting angles: `0 deg` (straight run), `22.5 deg`, `30 deg`, `45 deg`, `60 deg`, or `90 deg` elbow.
- Isometric Sketch Mode Snapping: Snap segment azimuths within `+/- 10 deg` to the 6 canonical isometric axes (`30 deg, 90 deg, 150 deg, 210 deg, 270 deg, 330 deg`) so freehand S Pen isometric sketches reconstruct exact 3D `(X, Y, Z)` coordinates.
