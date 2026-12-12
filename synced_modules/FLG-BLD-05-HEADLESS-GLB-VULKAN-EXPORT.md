# FLG Blender Pillar 05: Headless Mesh Normalization & Vulkan `.glb` Export
## Deterministic Headless Export Pipeline
- Before exporting any procedural or imported `.STL`/`.STEP` mesh to `.glb`:
  1. Bake world scale into mesh vertices (`mesh.transform(obj.matrix_world); obj.matrix_world.identity()`) so Vulkan never sees non-uniform scale matrices.
  2. Enforce outward face winding via `bmesh.ops.recalc_face_normals(bm, faces=bm.faces)`.
  3. Export with exact Vulkan-ready flags:
     `bpy.ops.export_scene.gltf(filepath=out_glb, export_format='GLB', export_yup=True, export_apply=True, export_normals=True, export_tangents=True, export_texcoords=True, export_materials='EXPORT')`
