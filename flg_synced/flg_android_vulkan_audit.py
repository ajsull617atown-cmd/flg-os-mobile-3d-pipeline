#!/usr/bin/env python3
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
CONTRACT = ROOT / "runtime/android/vulkan_surface_contract.json"
SOURCE = ROOT / "runtime/android/host/vulkan_surface_probe.cpp"
JAVA = ROOT / "runtime/android/host/VulkanSurfaceProbe.java"
CMAKE = ROOT / "runtime/android/host/CMakeLists.txt"

def audit():
    contract = json.loads(CONTRACT.read_text())
    source = SOURCE.read_text()
    java = JAVA.read_text()
    cmake = CMAKE.read_text()

    required = [
        "ANativeWindow_fromSurface",
        "ANativeWindow_release",
        "vkCreateInstance",
        "vkCreateAndroidSurfaceKHR",
        "vkGetPhysicalDeviceSurfaceSupportKHR",
        "vkGetPhysicalDeviceSurfaceCapabilitiesKHR",
        "vkGetPhysicalDeviceSurfaceFormatsKHR",
        "vkGetPhysicalDeviceSurfacePresentModesKHR",
        "vkDestroySurfaceKHR",
        "vkDestroyInstance",
        "swapchain_created",
        "gpu_dispatch_enabled"
    ]
    missing = [item for item in required if item not in source]
    assert not missing, f"Missing native implementation markers: {missing}"
    assert "nativeProbeSurface" in java
    assert "flg_android_vulkan" in java
    assert "find_library(VULKAN_LIB vulkan)" in cmake
    assert contract["probe"]["requires_live_android_surface"] is True
    assert contract["probe"]["creates_android_vulkan_surface"] is True
    assert contract["deferred"]["swapchain_creation"] is False
    assert contract["deferred"]["gpu_dispatch"] is False
    assert contract["deferred"]["gpu_workloads"] is False

    return {
        "status": "PASS",
        "contract": contract["contract"],
        "required_markers": len(required),
        "missing_markers": missing,
        "swapchain_creation": "DEFERRED",
        "gpu_dispatch": "DISABLED"
    }

if __name__ == "__main__":
    print(json.dumps(audit(), indent=2))
