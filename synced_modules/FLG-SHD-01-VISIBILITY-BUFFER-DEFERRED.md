# FLG Shader Pillar 01: Visibility Buffer (VisBuffer) Deferred Shading
## PS5 Nanite/Decima Single-Integer G-Buffer Pattern
- Instead of writing multiple heavy `RGBA16F` G-buffer textures, rasterize a single `VK_FORMAT_R32_UINT` Visibility Buffer packing `(drawInstanceID << 16) | primitiveID` alongside a `D32_SFLOAT` depth buffer.
- In a single fullscreen material-resolve pass, fetch the 3 triangle vertices via `gl_PrimitiveID` / SSBO lookup, compute exact perspective-correct barycentric coordinates `(lambda_0, lambda_1, lambda_2)` and analytic screen-space derivatives (`ddx`/`ddy` for mip selection), and evaluate PBR shading once per visible pixel with zero quad overdraw.
- On Adreno 650 TBDR, keep the VisBuffer attachment `TRANSIENT` + `LAZILY_ALLOCATED` inside on-chip GMEM so zero G-buffer bytes touch LPDDR5 RAM.
