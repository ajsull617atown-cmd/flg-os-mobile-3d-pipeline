# FLG Procedural Pillar 01: Sine-Free GPU Hashes & Quintic Gradient Noise
## Precision-Safe Mobile GPU Hashing (No `sin()`)
- NEVER use `fract(sin(x) * 43758.5453)` on Adreno 650; `sin()` loses mantissa precision at large world coordinates and creates repeating grid artifacts.
- Use integer PCG / bit-shift hashing (`uvec3`) or Dave Hoskins sine-free float hash:
  `float hash13(vec3 p3) { p3 = fract(p3 * 0.1031); p3 += dot(p3, p3.zyx + 31.32); return fract((p3.x + p3.y) * p3.z); }`
- Smooth Quintic Interpolation Curve: `vec3 u = f * f * f * (f * (f * 6.0 - 15.0) + 10.0);` (C2-continuous zero second derivative eliminates grid crease lighting artifacts).
