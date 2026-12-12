# FLG Android Pillar 05: Android Thermal Governor & Termux Gradle APK Pipeline
## Dynamic Thermal & Frame-Pacing Governor
- Monitor `PowerManager.getCurrentThermalStatus()` (API 29+) and `/sys/class/thermal/thermal_zone*/temp`:
  - `THERMAL_STATUS_NONE / LIGHT`: Full 60–120 FPS, `ASTC 4x4`, full meshlet LOD 0.
  - `THERMAL_STATUS_MODERATE`: Cap swapchain present interval to 60 FPS and bias meshlet LOD +1.
  - `THERMAL_STATUS_SEVERE`: Pause background AI worker batch jobs and switch Vulkan viewport to on-demand dirty-rect redraw.
## Termux Headless Gradle APK Build Flags
- Build `flg-forge` APKs reliably on mobile RAM using:
  `./gradlew assembleDebug --no-daemon --max-workers=2 -Dorg.gradle.jvmargs="-Xmx1536m -XX:+UseG1GC"`
