# FLG S Pen Pillar 05: 10mm Hover Dwell, 1€ Velocity Filter & Magnetic Port Snap
## Jitter-Free Hover & Snap Rules
- 1€ (One-Euro) Adaptive Low-Pass Filter: Apply low cutoff (`fc_min = 1.5 Hz`) when S Pen velocity is near zero (eliminates hand tremor during mid-air hover inspection) and raise cutoff (`beta = 0.05`) during fast strokes for zero lag.
- Magnetic Port Snap Radius: When the S Pen 3D ray passes within `15.0 mm` (world space) or `24 px` (screen space) of an open fitting port, snap the cursor onto `port.origin` and align preview fitting normal to `-port.normal`.
- Hover Dwell Trigger: Holding S Pen hover (`AXIS_DISTANCE <= 10 mm`) steady within a `6 px` radius for `350 ms` opens the radial ASME NPS/Fitting quick-wheel without touching the glass.
