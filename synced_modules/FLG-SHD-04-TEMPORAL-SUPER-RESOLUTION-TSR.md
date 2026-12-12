# FLG Shader Pillar 04: Temporal Super Resolution (TSR) & Ghost-Free Reprojection
## Sub-Pixel Jitter & History Rejection Rules
- Apply an 8-phase or 16-phase Halton `(2, 3)` sub-pixel jitter offset (`jitter * (2.0 / renderResolution)`) to the projection matrix (`proj[2][0]`, `proj[2][1]`) every frame.
- Generate per-pixel screen-space motion vectors (`velocity = currNDC.xy - prevNDC.xy`) from current and previous View-Projection matrices (including rigid-body transform deltas for moving pipes/robots).
- Reproject history using 5-tap Catmull-Rom bicubic sampling (prevents temporal blur) and clamp history color in **YCoCg** color space against the `3x3` neighborhood mean +/- `1.25 * sigma` (variance clipping) to eliminate ghosting on fast camera orbits.
- Follow TSR with a lightweight RCAS (Robust Contrast-Adaptive Sharpening) pass (`sharpness = 0.25`) to restore crisp metallic edge highlights.
