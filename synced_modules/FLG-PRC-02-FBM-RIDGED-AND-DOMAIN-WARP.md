# FLG Procedural Pillar 02: fBm Octaves, Ridged Noise & Domain Warping
## Multi-Octave fBm & Ridged Weld/Rust Math
- Standard fBm Loop (4 octaves for Adreno 650 real-time):
  `float val = 0.0, amp = 0.5; for (int i = 0; i < 4; i++) { val += amp * noise(p); p = rotMat * p * 2.03; amp *= 0.5; }`
- Ridged Multifractal (sharp weld beads & slag ridges): Invert absolute noise `n = 1.0 - abs(snoise(p)); n = n * n;` before summing octaves.
- Domain Warping (organic rust & fluid swirls): `float pattern = fbm(p + 1.8 * vec3(fbm(p + vec3(0.0, 1.7, 3.2)), fbm(p + vec3(5.2, 1.3, 2.8)), 0.0));`
