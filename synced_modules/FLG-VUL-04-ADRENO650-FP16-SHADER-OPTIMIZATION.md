# FLG Vulkan Pillar 04: Adreno 650 FP16 (`mediump`) ALU & Subgroup Optimization
## FP32 vs. FP16 Precision Split
- Keep `highp` (`float` / `vec3`) strictly for world-space vertex positions, MVP matrix transforms, depth calculations, and UV coordinates to prevent Z-fighting or vertex jitter.
- Use `mediump` (or `GL_EXT_shader_16bit_storage` / `float16_t`) for PBR lighting math, surface normals, roughness/metallic shading, fresnel terms, and color grading—doubling Adreno 650 ALU throughput and halving register footprint.
- Prefer `subgroupAdd` / `subgroupBallot` (`GL_KHR_shader_subgroup_arithmetic`) over `shared` workgroup memory barriers for fast prefix sums and culling reductions.
