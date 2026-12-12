# FLG Vulkan Pillar 01: Adreno 650 TBDR Render Pass & GMEM Fast-Path
## Zero-Bandwidth Depth & Transient Attachments
- Adreno 650 uses Tile-Based Deferred Rendering (TBDR) with high-speed on-chip tile memory (GMEM).
- Always set `loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR` (never `LOAD_OP_LOAD`, which forces a full-screen RAM-to-GMEM read).
- For Depth/Stencil and transient subpass attachments, set `storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE` and allocate with `VK_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT` + `VK_MEMORY_PROPERTY_LAZILY_ALLOCATED_BIT` so zero bytes are written back to LPDDR5 RAM.
- Subpass Fusion: Chain G-buffer write and lighting passes as subpasses within a SINGLE `VkRenderPass` using `subpassInput` (`subpassLoad()`) rather than breaking into separate render passes.
