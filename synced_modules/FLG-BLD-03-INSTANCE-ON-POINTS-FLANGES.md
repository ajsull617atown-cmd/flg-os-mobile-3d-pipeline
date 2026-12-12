# FLG Blender Pillar 03: Geometry Nodes Flange & Bolt Instancing
## Tangent-Aligned Flange Instancing
- Extract start and end vertices of any pipe curve using `Endpoint Selection` (`Start Size = 1`, `End Size = 1`).
- Feed curve `Tangent` into `Align Rotation to Vector` (`Axis = 'Z'`, `Pivot = 'AUTO'`); flip start tangent by `-1.0` so outward flange faces always point away from the pipe barrel.
- Feed aligned rotation into `Instance on Points` referencing pre-built ASME B16.5 flange collections (`FLG_FLANGE_150_4IN`), and apply two-hole clock offset (`Rotate Instances` around local `Z` by `180.0 / bolt_count` degrees).
- Before `.glb` export for Vulkan, run `Realize Instances` only on merged static spools or keep shared mesh datablocks so `flg_gltf_loader.hpp` reuses `VkBuffer` handles.
