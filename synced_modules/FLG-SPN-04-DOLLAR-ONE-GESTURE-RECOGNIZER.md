# FLG S Pen Pillar 04: $1 Unistroke Gesture Recognizer (<0.2ms CAD Commands)
## 4-Step Geometric Gesture Pipeline (Zero Neural Net Overhead)
- Step 1 (Resample): Resample the raw S Pen stroke (from `ACTION_DOWN` or `BUTTON_STYLUS_PRIMARY` hover-gesture start) to `N = 64` equidistant points along path length `L / 63`.
- Step 2 (Indicative Angle Rotation): Rotate points around centroid `C` by `-atan2(P_0.y - C.y, P_0.x - C.x)` for rotation invariance (skip for directional swipes).
- Step 3 (Scale & Translate): Scale non-uniformly into a `[0, 250] x [0, 250]` bounding square and translate centroid to `(0, 0)`.
- Step 4 (Golden-Section Template Match): Compute average Euclidean distance `d` against stored CAD gesture templates (`circle` = flange, `triangle` = valve, `zigzag` = delete/cut, `check` = verify/mate); confidence score `= 1.0 - (d / (0.5 * sqrt(250^2 + 250^2)))`.
