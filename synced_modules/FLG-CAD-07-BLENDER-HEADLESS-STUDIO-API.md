# FLG CAD Pillar 07: Blender Headless Studio RNA Theme & Dynamic Job Loader

## Direct RNA Orange-Red Theme (`#FF3B1F`)
Avoid external XML preset parsing errors at startup by assigning RGBA tuples directly via `bpy.context.preferences.themes[0]`:
- `theme.view_3d.object_active = (1.0, 0.231, 0.122)`
- `theme.view_3d.object_selected = (0.85, 0.15, 0.08)`
- Set `inner_sel = (1.0, 0.231, 0.122, 1.0)` across `wcol_regular`, `wcol_tool`, `wcol_radio`, `wcol_toggle`, `wcol_option`, and `wcol_tab`.

## Dynamic `bmesh` Job Scene Execution (`FLG_OT_LoadAIJob`)
- Load generated Python modules via `importlib.util.spec_from_file_location()`
- Pass `(bm, add_cyl_bm, add_box_bm)` into `job_mod.build_job_scene(...)`
- Flush geometry via `bm.to_mesh(mesh)`, `bm.free()`, and `mesh.update()`
- Export directly to engine via `bpy.ops.export_scene.gltf(filepath=out_glb, export_format='GLB', use_selection=True)`
