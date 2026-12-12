# FLG CAD Pillar 05: Zero-Dependency C++ Vulkan GLB Mesh Ingestion

## Overview
FLG-OS parses Blender binary glTF 2.0 (`.glb`) files natively in C++17 (`~/flg-engine/flg_gltf_loader.hpp`) with zero external headers or network dependencies, uploading vertex and index buffers straight to `VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT`.

## GLB Binary Chunk Layout
- Header (12 bytes): `magic = 0x46546C67` ("glTF"), `version = 2`, `totalLength`
- Chunk 0 (`0x4E4F534A` / "JSON"): UTF-8 scene/accessor metadata padded to 4-byte alignment
- Chunk 1 (`0x004E4942` / "BIN"): Raw interleaved/contiguous vertex attributes and `uint16`/`uint32` index arrays

## Blender Export Checklist for FLG Engine
- Format: `glTF Binary (.glb)`
- Transform: `+Y Up` enabled
- Mesh Data: `Normals`, `UVs`, and `Triangulate Faces` (`VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST`) enabled
