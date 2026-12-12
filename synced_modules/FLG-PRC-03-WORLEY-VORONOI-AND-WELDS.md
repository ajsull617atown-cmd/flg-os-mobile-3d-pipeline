# FLG Procedural Pillar 03: Worley Cellular Noise & Procedural Weld Beads
## Worley `F1` / `F2 - F1` Metal Grain & Cracks
- Evaluate `3x3x3` neighbor cells around `floor(p)`, compute squared Euclidean distance to jittered feature points `cell + hash33(cell)`, and track smallest `F1` and second-smallest `F2`.
- Cell Interior (`F1`): Pitted cast iron / sand-blasted steel roughness variation.
- Cell Borders (`smoothstep(0.0, 0.08, F2 - F1)`): Sharp galvanized zinc spangle boundaries and micro-fractures.
## Procedural Stacked TIG/MIG Weld Bead Heightfield
- Along seam coordinate `s` (circumferential angle) and cross-seam `t` (`[-1, 1]` across bevel):
  `float dime = abs(sin(s * rippleFreq + 0.35 * fbm(vec3(s * 4.0, t * 4.0, 0.0))));`
  `float crown = smoothstep(1.0, 0.0, abs(t)) * (0.65 + 0.35 * pow(dime, 0.6));`
