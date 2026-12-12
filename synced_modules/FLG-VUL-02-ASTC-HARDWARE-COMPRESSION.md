# FLG Vulkan Pillar 02: Native ASTC Texture Compression for Adreno 650
## Format Selection & Bandwidth Savings
- Use `VK_FORMAT_ASTC_4x4_SRGB_BLOCK` (8.0 bpp, 4:1 compression vs RGBA8) for albedo/baseColor maps where sharp pipe markings or weld labels exist.
- Use `VK_FORMAT_ASTC_6x6_UNORM_BLOCK` (3.56 bpp, 9:1 compression) for packed ORM (`Occlusion=R, Roughness=G, Metallic=B`) and tangent-space normal maps (`RG` reconstructed `Z = sqrt(max(0.0, 1.0 - dot(xy, xy)))`).
- Always generate full mipmap chains (`floor(log2(max(w, h))) + 1`) and use `VK_SAMPLER_MIPMAP_MODE_LINEAR` with `maxAnisotropy <= 4.0` to prevent distant pipe aliasing without texture-cache thrashing.
