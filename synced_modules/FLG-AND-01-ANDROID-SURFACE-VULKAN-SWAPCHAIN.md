# FLG Android Pillar 01: ANativeWindow Lifecycle & Vulkan Pre-Transform
## Zero-Overhead Swapchain & Rotation Rules
- Acquire `ANativeWindow*` via `ANativeWindow_fromSurface(env, surface)` on `surfaceCreated`, and call `vkDeviceWaitIdle()` + destroy `VkSwapchainKHR` / `VkSurfaceKHR` BEFORE calling `ANativeWindow_release()` on `surfaceDestroyed`.
- Apply `VkSurfaceCapabilitiesKHR::currentTransform` directly in the vertex shader MVP matrix and pass `preTransform = capabilities.currentTransform` to `VkSwapchainCreateInfoKHR` so Adreno 650 DPU skips hardware compositor rotation.
- Use `VK_PRESENT_MODE_FIFO_KHR` (V-Sync locked, zero tearing, lowest thermal draw) on phone screen and `VK_PRESENT_MODE_MAILBOX_KHR` when tethered to a high-refresh studio monitor.
