# FLG Vulkan Renderer Integration Contract

The Forge shader assets use Vulkan GLSL 450.

## Graphics descriptor set

Set 0, binding 0:
- Scene uniform buffer
- model, view, projection matrices
- camera position and elapsed time
- light position
- render options

Set 0, binding 1:
- combined image sampler for material albedo

## Vertex inputs

- location 0: vec3 position
- location 1: vec3 normal
- location 2: vec2 UV

## Fragment outputs

- location 0: vec4 color

## Compute particle interface

- set 0, binding 0: std430 particle storage buffer
- push constants: delta time, elapsed time, particle count, gravity
- local workgroup size: 64

## Renderer responsibilities

The host renderer must:
1. Create Vulkan shader modules from validated SPIR-V.
2. Create descriptor set layouts matching the shader declarations.
3. Create graphics and compute pipeline layouts.
4. Supply the vertex input formats above.
5. Update scene matrices and camera/time uniforms.
6. Dispatch the particle compute shader only when supported.
7. Synchronize compute writes before graphics reads.
8. Present through the existing Vulkan surface/swapchain.
9. Record actual frame timings and thermal readings.

The Forge does not pretend to create a swapchain or present frames by itself.
The game renderer owns those Vulkan operations.
