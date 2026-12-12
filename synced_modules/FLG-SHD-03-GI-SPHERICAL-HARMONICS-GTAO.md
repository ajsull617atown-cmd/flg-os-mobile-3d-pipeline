# FLG Shader Pillar 03: Spherical Harmonics GI, GTAO & Hi-Z Reflections
## Console-Grade Indirect Lighting Without Ray-Tracing Overhead
- Diffuse Global Irradiance (L2 Spherical Harmonics): Evaluate 3-band (9-coefficient) SH irradiance in `mediump` (`float16_t`) from a 3D probe grid or environment sky/bounce dome—costs only ~18 MAD instructions per pixel with smooth multi-bounce color bleeding.
- Ground-Truth Ambient Occlusion (GTAO): Perform 2-direction horizon-angle integration (`4 steps` per direction) on a half-resolution (`1/2 x 1/2`) linear depth pyramid using interleaved gradient noise (`IGN`) rotation, followed by a bilateral depth-aware spatial filter.
- Specular Reflections: Fall back cleanly from Hi-Z depth-buffer ray-marched SSR (sampling a Gaussian mip-pyramid of the previous lit frame based on `roughness`) to parallax-corrected box-projected cubemap IBL probes.
