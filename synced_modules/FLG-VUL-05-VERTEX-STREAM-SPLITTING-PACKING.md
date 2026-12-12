# FLG Vulkan Pillar 05: Split Vertex Streams & Quantized Attribute Packing
## Adreno TBDR Binning-Pass Stream Layout
- Split vertex attributes into two separate `VkBuffer` bindings:
  - Binding 0 (Position-Only for Binning & Depth Pre-Pass): `vec3 pos` (`12 bytes`) or `f16vec4 pos` (`8 bytes`).
  - Binding 1 (Shading Attributes, fetched ONLY for visible fragments): octahedral-encoded `snorm16x2` normal (`4 bytes`) + `unorm16x2` UV (`4 bytes`) = `8 bytes`.
- Pipeline Cache Persistence: Always serialize `VkPipelineCache` (`vkGetPipelineCacheData`) to disk so subsequent FLG-OS launches compile SPIR-V pipelines in `< 5 ms`.
