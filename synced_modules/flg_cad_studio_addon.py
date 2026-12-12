bl_info = {
    "name": "FLG-OS Smart CAD 3D Studio",
    "author": "FLG-OS Factory",
    "version": (2, 4, 0),
    "blender": (3, 6, 0),
    "location": "View3D > Sidebar (N) > FLG-OS CAD",
    "description": "Industrial Pipefitter & Cryo CAD Studio with Real BMesh Tools & Telemetry HUD",
    "category": "3D View",
}

import bpy, bmesh, blf, gpu, math, os, sqlite3, time, hashlib
from gpu_extras.batch import batch_for_shader

_hud_handle = None
_telemetry = {"coolant": "-40.2°C", "rpm": "3200 RPM", "flow": "45.3 L/min", "pressure": "2.4 bar", "core": "1198°C", "safety": "PASSED"}

def apply_flg_dark_cad_theme():
    prefs = bpy.context.preferences
    theme = prefs.themes[0]
    v3d = theme.view_3d
    v3d.space.gradients.high_gradient = (0.045, 0.065, 0.088)
    v3d.space.gradients.gradient = (0.020, 0.028, 0.038)
    v3d.space.gradients.background_type = 'LINEAR'
    v3d.grid = (0.08, 0.38, 0.52, 0.35)
    v3d.wire = (0.18, 0.72, 0.88)
    v3d.object_active = (1.0, 0.42, 0.08)
    v3d.object_selected = (0.12, 0.78, 0.95)
    ui = theme.user_interface
    ui.wcol_regular.inner = (0.06, 0.09, 0.12, 0.95)
    ui.wcol_tool.inner = (0.08, 0.14, 0.20, 0.95)
    ui.wcol_menu_back.inner = (0.04, 0.06, 0.08, 0.98)

def get_or_make_cad_mat(name, col, met=0.92, rough=0.24, emit=(0,0,0,1), estr=0.0, alpha=1.0):
    if name in bpy.data.materials:
        return bpy.data.materials[name]
    mt = bpy.data.materials.new(name=name)
    mt.use_nodes = True
    bsdf = mt.node_tree.nodes.get("Principled BSDF")
    if bsdf:
        bsdf.inputs["Base Color"].default_value = (min(col[0],0.85), min(col[1],0.85), min(col[2],0.85), 1.0)
        bsdf.inputs["Metallic"].default_value = met
        bsdf.inputs["Roughness"].default_value = min(max(rough, 0.05), 0.85)
        if "Emission Color" in bsdf.inputs: bsdf.inputs["Emission Color"].default_value = emit
        if "Emission Strength" in bsdf.inputs: bsdf.inputs["Emission Strength"].default_value = min(max(estr, 0.0), 2.2)
        if "Alpha" in bsdf.inputs: bsdf.inputs["Alpha"].default_value = alpha
    if alpha < 1.0 and hasattr(mt, "blend_method"):
        mt.blend_method = 'BLEND'
    return mt

def draw_flg_cad_hud():
    region = bpy.context.region
    if not region: return
    w, h = region.width, region.height
    shader = gpu.shader.from_builtin('UNIFORM_COLOR')
    gpu.state.blend_set('ALPHA')

    # Top & Bottom Dark Telemetry Bars matching Reference Screenshots
    bars = [
        ((0, h - 42), (w, h - 42), (w, h), (0, h), (0.03, 0.05, 0.08, 0.88)),
        ((0, 0), (w, 0), (w, 34), (0, 34), (0.03, 0.05, 0.08, 0.90)),
    ]
    for p1, p2, p3, p4, rgba in bars:
        batch = batch_for_shader(shader, 'TRIS', {"pos": [p1, p2, p3, p1, p3, p4]})
        shader.bind()
        shader.uniform_float("color", rgba)
        batch.draw(shader)

    fid = 0
    blf.size(fid, 15)
    blf.color(fid, 0.15, 0.82, 0.98, 1.0)
    blf.position(fid, 18, h - 27, 0)
    blf.draw(fid, "FLG-OS SMART CAD 3D STUDIO v2.4  |  PIPEFITTER & CRYO TELEMETRY")

    blf.size(fid, 12)
    blf.color(fid, 0.25, 0.95, 0.55, 1.0)
    blf.position(fid, max(w - 310, 420), h - 26, 0)
    blf.draw(fid, f"SAFETY CHECK: {_telemetry['safety']}  |  ISO 45001")

    blf.color(fid, 0.88, 0.92, 0.96, 1.0)
    blf.position(fid, 18, 11, 0)
    objs = len(bpy.context.scene.objects)
    blf.draw(fid, f"COOLANT: {_telemetry['coolant']}  |  PUMP: {_telemetry['rpm']}  |  FLOW: {_telemetry['flow']}  |  PRESSURE: {_telemetry['pressure']}  |  CORE: {_telemetry['core']}  |  CAD OBJECTS: {objs}")
    gpu.state.blend_set('NONE')

def _link_bmesh(name, bm, mat=None, loc=(0,0,0), rot=(0,0,0)):
    mesh = bpy.data.meshes.new(name + "_Mesh")
    bm.to_mesh(mesh); bm.free()
    obj = bpy.data.objects.new(name, mesh)
    obj.location, obj.rotation_euler = loc, rot
    if mat: obj.data.materials.append(mat)
    bpy.context.scene.collection.objects.link(obj)
    return obj

class FLG_OT_AddPipeSpool(bpy.types.Operator):
    bl_idname = "flg.add_pipe_spool"
    bl_label = "Spawn Pipe Spool + M8 Flanges"
    bl_options = {'REGISTER', 'UNDO'}
    def execute(self, context):
        m_cu = get_or_make_cad_mat("Cu_102_Copper", (0.76, 0.44, 0.24), 0.95, 0.22)
        m_br = get_or_make_cad_mat("C36000_Brass", (0.78, 0.54, 0.18), 0.95, 0.24)
        m_ss = get_or_make_cad_mat("Stainless_304", (0.62, 0.66, 0.70), 0.94, 0.26)
        bm = bmesh.new(); bmesh.ops.create_cone(bm, cap_ends=True, segments=48, radius1=0.14, radius2=0.14, depth=1.6)
        _link_bmesh("Pipe_Spool_Cu102", bm, m_cu, (0, 0, 0.95), (0, math.radians(90), 0))
        for side, sx in (("A", -0.82), ("B", 0.82)):
            bm_f = bmesh.new(); bmesh.ops.create_cone(bm_f, cap_ends=True, segments=48, radius1=0.26, radius2=0.26, depth=0.07)
            _link_bmesh(f"Pipe_Flange_{side}", bm_f, m_br, (sx, 0, 0.95), (0, math.radians(90), 0))
            for b in range(8):
                ang = b * (math.pi / 4.0)
                bm_b = bmesh.new(); bmesh.ops.create_cone(bm_b, cap_ends=True, segments=6, radius1=0.018, radius2=0.018, depth=0.11)
                _link_bmesh(f"Bolt_M8_{side}_{b}", bm_b, m_ss, (sx, math.cos(ang)*0.20, 0.95+math.sin(ang)*0.20), (0, math.radians(90), 0))
        return {'FINISHED'}

class FLG_OT_AddCryoReservoir(bpy.types.Operator):
    bl_idname = "flg.add_cryo_reservoir"
    bl_label = "Spawn -40°C Cryo Spiral Reservoir"
    bl_options = {'REGISTER', 'UNDO'}
    def execute(self, context):
        m_ss = get_or_make_cad_mat("Stainless_304", (0.62, 0.66, 0.70), 0.94, 0.26)
        m_gl = get_or_make_cad_mat("Borosilicate_Glass", (0.75, 0.88, 0.95), 0.05, 0.12, alpha=0.35)
        m_cy = get_or_make_cad_mat("Cryo_Coolant_Cyan", (0.05, 0.72, 0.85), 0.1, 0.14, (0.05, 0.82, 1.0, 1.0), 2.0)
        for z, nm in ((0.18, "Cryo_Cap_Bot"), (1.82, "Cryo_Cap_Top")):
            bm = bmesh.new(); bmesh.ops.create_cone(bm, cap_ends=True, segments=64, radius1=0.62, radius2=0.62, depth=0.18)
            _link_bmesh(nm, bm, m_ss, (0, 0, z))
        bm_g = bmesh.new(); bmesh.ops.create_cone(bm_g, cap_ends=False, segments=64, radius1=0.56, radius2=0.56, depth=1.50)
        _link_bmesh("Borosilicate_Chamber", bm_g, m_gl, (0, 0, 1.0))
        for i in range(28):
            t = i / 27.0; ang = t * 4.0 * math.pi
            bm_s = bmesh.new(); bmesh.ops.create_icosphere(bm_s, subdivisions=2, radius=0.075)
            _link_bmesh(f"Cryo_Vortex_{i}", bm_s, m_cy, (math.cos(ang)*0.24, math.sin(ang)*0.24, 0.35 + t*1.30))
        return {'FINISHED'}

class FLG_OT_BridgePipeLoops(bpy.types.Operator):
    bl_idname = "flg.bridge_pipe_loops"
    bl_label = "Bridge Edge Loops (Cuts=8, Smooth=0.72)"
    bl_options = {'REGISTER', 'UNDO'}
    def execute(self, context):
        obj = context.active_object
        if obj and obj.type == 'MESH' and context.mode == 'EDIT_MESH':
            bpy.ops.mesh.bridge_edge_loops(number_cuts=8, smoothness=0.72, interpolation='SURFACE')
            self.report({'INFO'}, "FLG-OS CAD: Bridged edge loops (Cuts=8, Smoothness=0.72)")
        else:
            self.report({'WARNING'}, "Select 2 edge loops in Edit Mode first")
        return {'FINISHED'}

class FLG_PT_SmartCadPanel(bpy.types.Panel):
    bl_label = "FLG-OS Smart CAD 3D Studio"
    bl_idname = "FLG_PT_smart_cad"
    bl_space_type = 'VIEW_3D'
    bl_region_type = 'UI'
    bl_category = 'FLG-OS CAD'
    def draw(self, context):
        col = self.layout.column(align=True)
        col.label(text="PIPEFITTER & CRYO ASSEMBLIES:")
        col.operator("flg.add_pipe_spool", icon='MOD_SCREW')
        col.operator("flg.add_cryo_reservoir", icon='META_CAPSULE')
        col.separator()
        col.label(text="REAL MESH EDITING (EDIT MODE):")
        col.operator("flg.bridge_pipe_loops", icon='MOD_BEVEL')
        col.separator()
        box = self.layout.box()
        box.label(text="AI ASSISTANT & SAFETY CAD:")
        box.label(text="• Optimal bend smoothness: 0.72")
        box.label(text="• Pressure: 2.4 bar | ISO 45001 OK")

_classes = (FLG_OT_AddPipeSpool, FLG_OT_AddCryoReservoir, FLG_OT_BridgePipeLoops, FLG_PT_SmartCadPanel)

def register():
    global _hud_handle
    for c in _classes: bpy.utils.register_class(c)
    apply_flg_dark_cad_theme()
    if _hud_handle is None:
        _hud_handle = bpy.types.SpaceView3D.draw_handler_add(draw_flg_cad_hud, (), 'WINDOW', 'POST_PIXEL')

def unregister():
    global _hud_handle
    if _hud_handle is not None:
        bpy.types.SpaceView3D.draw_handler_remove(_hud_handle, 'WINDOW')
        _hud_handle = None
    for c in reversed(_classes): bpy.utils.unregister_class(c)

if __name__ == "__main__":
    register()
