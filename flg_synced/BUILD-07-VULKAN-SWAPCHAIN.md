# Build 07 — Vulkan Swapchain

Adds an Android JNI entry point that accepts a live Surface and attempts to:
- create a Vulkan instance and Android surface
- select a queue supporting presentation and VK_KHR_swapchain
- create a logical device
- query surface capabilities, formats and present modes
- create a swapchain and enumerate its images
- create an acquisition semaphore and acquire one image
- release all Vulkan and native-window resources

This probe does not submit rendering commands or present a frame.
Physical-device execution is required to verify runtime behavior.
