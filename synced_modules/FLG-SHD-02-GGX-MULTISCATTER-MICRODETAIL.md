# FLG Shader Pillar 02: Multi-Scattering GGX PBR & Procedural Micro-Detail
## Physical Metal & Rough-Surface Realism
- Use Frostbite/Filament Cook-Torrance BRDF: `D_GGX` (Trowbridge-Reitz NDF), `V_SmithGGXCorrelated` (height-correlated masking-shadowing), and `F_Schlick` (`F0 = mix(vec3(0.04), baseColor, metallic)`).
- Multi-Scattering Energy Compensation (Turquin): Scale specular lobe by `1.0 + F0 * ((1.0 / dfg.y) - 1.0)` using a precomputed `64x64` `RG16F` DFG LUT so rough metals (cast iron, brushed stainless, galvanized pipe) preserve bright metallic reflections instead of darkening.
- Specular Occlusion from AO: `specAO = clamp(pow(NdotV + ao, exp2(-16.0 * roughness - 1.0)) - 1.0 + ao, 0.0, 1.0)` to eliminate light leaks inside pipe crevices and bolt recesses.
- Distance-Faded Micro-Detail: Blend high-frequency tiled grain/machining normal maps (`uv * 24.0`) faded smoothly via `smoothstep(3.0, 0.3, cameraDist)` to deliver razor-sharp close-up inspection without far-field Moire aliasing.
