# FLG-OS Vulkan Compute & 3D S Pen Viewport Build Log

## 1. Headless Compute-to-Graphics Proof
- Directory: `~/flg-vulkan-compute-proof`
- Pipeline: `quad.comp.spv` -> `VkBufferMemoryBarrier` -> `quad.vert.spv` + `quad.frag.spv` -> offscreen `64x64` RGBA8 readback (`RESULT: PASS`).

## 2. 1248C Obsidian Pipe Fragment Shader
- File: `obsidian_pipe.frag` (GLSL 450 analytical cylinder raycast + blackbody thermal emission + S Pen hover cooling push constants).

## 3. X11 / Turnip 3D S Pen Extrusion Viewport
- Source: `~/FLG-OS/core/x11_viewport/spen_viewport_3d.cpp`
- Binary: `~/FLG-OS/core/x11_viewport/spen_viewport_3d`
- Shaders:
  - `~/FLG-OS/core/shaders/spv/spen_extrude.comp.spv`
  - `~/FLG-OS/core/shaders/spv/mesh.vert.spv`
  - `~/FLG-OS/core/shaders/spv/mesh.frag.spv`
- Run Command:
  `DISPLAY=:0 VK_ICD_FILENAMES=$PREFIX/share/vulkan/icd.d/freedreno_icd.aarch64.json ~/FLG-OS/core/x11_viewport/spen_viewport_3d`
