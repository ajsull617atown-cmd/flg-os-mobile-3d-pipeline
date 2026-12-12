# FLG Blender Pillar 01: Zero-`bpy.ops` Direct Data & `bmesh` Construction
## High-Speed Headless `bpy` Rules
- NEVER call `bpy.ops.*` inside loops or background headless compilers (`blender -b`); `bpy.ops` triggers full depsgraph updates and fails with `RuntimeError: Operator context incorrect` when no 3D viewport is active.
- Always construct meshes directly via `bmesh`:
  `bm = bmesh.new(); ...; mesh = bpy.data.meshes.new(name); bm.to_mesh(mesh); bm.free()`
  `obj = bpy.data.objects.new(name, mesh); bpy.context.scene.collection.objects.link(obj)`
- Batch updates: Modify transforms (`obj.matrix_world`), custom properties (`obj["nps"] = "4"`), and materials (`mesh.materials.append(mat)`) before calling `bpy.context.view_layer.update()` once at the end.
