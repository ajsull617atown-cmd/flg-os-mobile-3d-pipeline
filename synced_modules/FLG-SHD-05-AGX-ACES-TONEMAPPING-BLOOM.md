# FLG Shader Pillar 05: Dual-Kawase Bloom, AgX/ACES Tone Mapping & Blue-Noise Dither
## HDR-to-OLED Cinema Pipeline
- Dual-Kawase Mip-Chain Bloom: Downsample HDR buffer through 5 half-res mip levels using a 5-tap cross/box tent filter with Karis averaging on Mip 0 (prevents single-pixel specular fireflies), then upsample with additive tent weights (`bloomIntensity = 0.04`).
- AgX / ACES Filmic Tone Mapping: Apply AgX (inset matrix + sigmoid contrast curve + outset matrix) or Narkowicz ACES approximation in linear space before sRGB OETF gamma conversion so bright specular highlights roll off smoothly without hue skew.
- Blue-Noise Triangular Dithering: Add `(blueNoise - 0.5) / 255.0` immediately before final `RGBA8` swapchain output to eliminate dark-gradient color banding on OLED panels.
