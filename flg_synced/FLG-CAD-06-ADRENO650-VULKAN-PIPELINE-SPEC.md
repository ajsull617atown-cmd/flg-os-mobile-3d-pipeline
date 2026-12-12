# FLG CAD Pillar 06: Adreno 650 Vulkan Vertex Layout & Memory Fast-Path

## Interleaved Vertex Memory Layout (`sizeof(FLGVertex) == 32` bytes)

| Attribute | Shader Location | Vulkan Format | Byte Offset |
| :--- | :--- | :--- | :--- |
| `pos[3]` | `0` | `VK_FORMAT_R32G32B32_SFLOAT` | `0` |
| `normal[3]` | `1` | `VK_FORMAT_R32G32B32_SFLOAT` | `12` |
| `uv[2]` | `2` | `VK_FORMAT_R32G32_SFLOAT` | `24` |

## Snapdragon 865+ / Adreno 650 Unified Memory Optimization
- On mobile unified LPDDR5 architectures, query `vkGetPhysicalDeviceMemoryProperties` for a memory type supporting BOTH `VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT | VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT`.
- Writing directly into unified `DEVICE_LOCAL | HOST_VISIBLE` memory eliminates temporary staging buffer allocations, cutting peak RAM usage and 44 GB/s LPDDR5 bus bandwidth in half.
