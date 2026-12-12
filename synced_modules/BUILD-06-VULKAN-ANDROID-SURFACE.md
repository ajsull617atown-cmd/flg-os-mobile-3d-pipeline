# Build 06 — Vulkan Android Surface Integration

## Delivered source
- Native Vulkan surface probe for Android.
- JNI entry point accepting a live Android `Surface`.
- `ANativeWindow` acquisition and release.
- Vulkan instance creation with Android surface extensions.
- Android `VkSurfaceKHR` creation.
- Physical-device enumeration.
- Presentation queue support checks.
- Surface capability, format, and present-mode queries.
- Explicit Vulkan object cleanup.

## Safety and execution gates
The probe does not create a swapchain, acquire swapchain images,
submit command buffers, present frames, enable GPU dispatch, or
submit GPU workloads.

A passing static audit verifies source structure and contracts.
A passing NDK build verifies compilation only. Physical Android
execution is required to verify a live surface and presentation support.
