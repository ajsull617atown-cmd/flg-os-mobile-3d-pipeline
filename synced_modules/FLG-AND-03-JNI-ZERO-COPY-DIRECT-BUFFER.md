# FLG Android Pillar 03: Zero-Allocation JNI & Direct ByteBuffer Shared Memory
## Zero-GC Real-Time JNI Rules
- NEVER allocate Java objects (`NewObject`, `NewStringUTF`) or look up `FindClass` / `GetMethodID` inside per-frame render or 240 Hz S Pen callbacks; cache `jclass` (via `NewGlobalRef`) and `jmethodID` once inside `JNI_OnLoad`.
- Use `ByteBuffer.allocateDirect(64)` in Kotlin/Java and `float* shm = (float*)env->GetDirectBufferAddress(buf)` in C++ NDK to stream `[x, y, hover_dist, tilt, orientation, pressure, buttons, timestamp]` across JNI with zero heap allocations.
- Use `std::atomic` flags or lock-free ring buffers between the Android UI thread (input) and the C++ `pthread` Vulkan render loop.
