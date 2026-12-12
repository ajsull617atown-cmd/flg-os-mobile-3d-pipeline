# FLG Vulkan Pillar 03: Meshlet Partitioning & GPU-Driven Indirect Culling
## Meshlet Sizing & Bounding Sphere Culling
- Partition high-poly CAD spools into fixed-size meshlets (`max_vertices = 64`, `max_triangles = 124`) to fit Adreno's post-transform vertex cache.
- Store one tight bounding sphere `(center.xyz, radius)` plus normal cone `(axis.xyz, cutoff)` per meshlet in an SSBO (`std430`).
- Dispatch a compute shader (`local_size_x = 64`) that tests each meshlet sphere against the 6 camera frustum planes and backface cone; visible meshlets atomically append `VkDrawIndexedIndirectCommand` structs (`atomicAdd(drawCount, 1)`), rendered via `vkCmdDrawIndexedIndirectCount`.
