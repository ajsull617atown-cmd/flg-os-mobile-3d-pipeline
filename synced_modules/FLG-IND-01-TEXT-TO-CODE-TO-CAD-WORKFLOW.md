# FLG Industrial Pillar 01: Text-to-Code-to-CAD & Automated DFM Review
## Core Engineering Principle
- Never generate raw uneditable triangle meshes directly from text prompts when parametric precision is required; always generate deterministic CAD code (CadQuery, build123d, Blender Python).
- Text-to-Code-to-CAD preserves feature trees, exact ASME tolerances, port mates, and instant BOM/weight recalculation when a single parameter changes.
## 5-Stage AI CAD Pipeline
- 1. Requirements & Constraints: Lock material, pressure class, weight limit, and clearance envelope first.
- 2. Parametric Code Synthesis: Generate modular feature scripts grounded in verified lookup tables.
- 3. Automated DFM & Interference Gate: Check minimum wall thickness, weld access gaps, and BVH bounding-box collisions before export.
- 4. Simulation & Physics Validation: Verify pressure drop, hoop stress, and thermal expansion prior to physical build.
- 5. Automated 2D Isometric & BOM Generation: Extract cut lengths, weld counts, and spool drawings directly from the B-Rep/scene graph.
