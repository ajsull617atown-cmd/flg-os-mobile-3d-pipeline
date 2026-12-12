# FLG-OS Mobile GPU & Autonomous 3D Pipeline (v0.1 Alpha)

A local-first mobile 3D shader engine, Blender MCP swarm orchestrator, and self-learning SQLite FTS5 telemetry pipeline built for Adreno 650 (Mesa Turnip Vulkan) and constrained on-device AI.

## Architecture Overview
- **`cad/`**: Parametric 12-subsystem diesel engine generator (`build_engine_cad_mcp.py`), headless Blender `bpy` script (`flg_diesel_engine_cad.py`), and exported glTF 2.0 binary (`flg_diesel_engine.glb`).
- **`shaders/`**: GLSL 450 `StudioPBRBaseline` push-constant fragment shader + compiled SPIR-V binary (`studio_pbr_baseline.frag.spv`) enforcing albedo (`<= 0.85`) and emission (`<= 2.17`) energy conservation in hardware.
- **`cpp/`**: Zero-dependency 16-byte `VkPushConstants` loader (`flg_pbr_baseline.hpp`), live Vulkan vertical slice (`vertical_slice_live.cpp`), and thermal governor (`belt9_cooler_gov.cpp`).
- **`python/`**: Blender TCP `9877` MCP swarm director (`mcp_swarm_director.py`), bounded local Qwen agent loop (`qwen_mcp_agent_loop.py`), self-learning 3D media observer (`silent_3d_observer.py`), dataset hygiene filter (`media_filter.py`), and `<5ms` BM25 FTS5 ranker (`flg_fts5_ranker.py`).
