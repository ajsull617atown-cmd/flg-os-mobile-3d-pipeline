# FLG Governor Pillar 02: Software Thermal Reduction & Virtual Fan Profiles
## Physics of Passively Cooled Silicon (P = C * V^2 * f)
- Cutting GPU shader frequency/pixel count and migrating CPU threads off Cortex-A77 Prime cores onto Cortex-A55 efficiency cores reduces dynamic power quadratically (50-65% wattage reduction without a physical fan).
## 4-Gear Virtual Fan Profile Mapping
- FAN_AUTO: Dynamic thermal zone governor (<42C Low, 42-48C Med, >48C Max).
- FAN_LOW (Whisper): 60 FPS Vulkan, 0.75 TSR scale, 2 AI workers, bloom enabled.
- FAN_MED (Active Cool): 30 FPS Vulkan cap, 0.60 TSR scale, 1 AI worker, bloom/SSR off, 45% OLED brightness.
- FAN_MAX (Cryo Cooldown): Event-driven dirty-rect GPU redraw (0 FPS when idle), 0.50 TSR scale, 0 LLM workers (Tier 0/1 vault-only), 5 Hz HUD, 20% OLED brightness.
