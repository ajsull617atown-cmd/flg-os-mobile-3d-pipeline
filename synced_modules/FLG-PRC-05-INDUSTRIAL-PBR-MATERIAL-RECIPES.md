# FLG Procedural Pillar 05: Industrial Alloy PBR Recipes & Weld Heat-Tint
## Linear-Space PBR Material Constants
- Brushed 316L Stainless Steel: `BaseColor = vec3(0.67, 0.69, 0.71)`, `Metallic = 1.0`, `Roughness = clamp(0.22 + 0.12 * directionalNoise(p * vec3(40.0, 2.0, 40.0)), 0.14, 0.38)`.
- Mill-Scale Carbon Steel (`A106`): `BaseColor = mix(vec3(0.18, 0.19, 0.21), vec3(0.36, 0.37, 0.39), fbmMask)`, `Metallic = 0.92`, `Roughness = mix(0.58, 0.34, fbmMask)`.
- Machined Flange Face: Concentric lathe tool-mark rings `sin(radius * 180.0)` modulating roughness `0.18 - 0.28` and radial micro-normal.
- TIG Weld Heat-Affected Zone (HAZ) Oxide Tint: Map distance from weld centerline `d` through straw (`vec3(0.85, 0.68, 0.28)`), violet (`vec3(0.45, 0.22, 0.62)`), and blue (`vec3(0.18, 0.38, 0.72)`) thin-film interference bands.
