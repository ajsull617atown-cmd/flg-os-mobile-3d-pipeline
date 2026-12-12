import bpy, math, os, random

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.engine = 'BLENDER_EEVEE'
scene.eevee.taa_render_samples = 16
scene.render.resolution_x = 1280
scene.render.resolution_y = 720
scene.view_settings.view_transform = 'Standard'  # Prevents AgX from washing neon colors to white

world = bpy.data.worlds.new("FLG_Dark_Lab")
scene.world = world
world.use_nodes = True
wn = world.node_tree.nodes
wn["Background"].inputs[0].default_value = (0.004, 0.005, 0.008, 1.0)
wn["Background"].inputs[1].default_value = 0.25

def make_liquid_mat(name, col_dark, col_mid, col_hot, scale=6.0, emit_strength=2.4):
    """Builds 3D procedural swirling liquid/magma shader with deep saturated color."""
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    nt.nodes.clear()

    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    bsdf.inputs["Base Color"].default_value = (*col_dark, 1.0)
    bsdf.inputs["Roughness"].default_value = 0.12
    bsdf.inputs["Emission Strength"].default_value = emit_strength

    tex = nt.nodes.new("ShaderNodeTexCoord")
    noise = nt.nodes.new("ShaderNodeTexNoise")
    noise.inputs["Scale"].default_value = scale
    noise.inputs["Detail"].default_value = 8.0
    noise.inputs["Distortion"].default_value = 1.8

    ramp = nt.nodes.new("ShaderNodeValToRGB")
    ramp.color_ramp.elements[0].position = 0.25
    ramp.color_ramp.elements[0].color = (*col_dark, 1.0)
    e_mid = ramp.color_ramp.elements.new(0.55)
    e_mid.color = (*col_mid, 1.0)
    ramp.color_ramp.elements[2].position = 0.82
    ramp.color_ramp.elements[2].color = (*col_hot, 1.0)

    nt.links.new(tex.outputs["Object"], noise.inputs["Vector"])
    nt.links.new(noise.outputs["Fac"], ramp.inputs["Fac"])
    nt.links.new(ramp.outputs["Color"], bsdf.inputs["Emission Color"])
    nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])
    return m

def make_metal(name, base, metallic=0.95, roughness=0.22, emit=None, strength=0.0):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    bsdf = m.node_tree.nodes["Principled BSDF"]
    bsdf.inputs["Base Color"].default_value = (*base, 1.0)
    bsdf.inputs["Metallic"].default_value = metallic
    bsdf.inputs["Roughness"].default_value = roughness
    if emit:
        bsdf.inputs["Emission Color"].default_value = (*emit, 1.0)
        bsdf.inputs["Emission Strength"].default_value = strength
    return m

mat_obsidian = make_metal("Obsidian_Chassis", (0.012, 0.014, 0.02), metallic=0.92, roughness=0.28)
mat_copper   = make_metal("Machined_Copper",  (0.72, 0.30, 0.12),   metallic=0.96, roughness=0.20)
mat_brass    = make_metal("Industrial_Brass", (0.68, 0.48, 0.12),   metallic=0.95, roughness=0.22)
mat_cryo_liq = make_liquid_mat("Cryo_Liquid_40C", (0.0, 0.06, 0.35), (0.0, 0.38, 0.95), (0.25, 0.85, 1.0), scale=5.5, emit_strength=2.2)
mat_lava_liq = make_liquid_mat("Lava_Magma_1248C",(0.22, 0.01, 0.0), (0.95, 0.12, 0.0), (1.0, 0.55, 0.02), scale=6.5, emit_strength=2.6)
mat_ice      = make_metal("Cryo_Frost_Ice",   (0.25, 0.70, 1.0),    metallic=0.1,  roughness=0.35, emit=(0.15, 0.65, 1.0), strength=1.4)
mat_fan_vio  = make_metal("Deep_Purple_Fan",  (0.28, 0.02, 0.65),   metallic=0.3,  roughness=0.25, emit=(0.45, 0.05, 1.0), strength=2.4)
mat_cpu_dark = make_metal("CPU_Block_Dark",   (0.015, 0.02, 0.03),  metallic=0.90, roughness=0.15)
mat_cpu_rim  = make_metal("CPU_Cyan_Gauge",   (0.0, 0.65, 0.95),    metallic=0.2,  roughness=0.2,  emit=(0.0, 0.75, 1.0), strength=2.2)

# Dark Obsidian Chassis Backplate & Frame
bpy.ops.mesh.primitive_cube_add(size=1, location=(0, 0.45, 0))
bp = bpy.context.active_object
bp.scale = (5.8, 0.15, 3.8)
bp.data.materials.append(mat_obsidian)

# Right-Side Triple Deep-Purple Reactor Fans (Hub + 7 Angled Blades + Shroud Ring)
for fz in (-1.08, 0.0, 1.08):
    bpy.ops.mesh.primitive_torus_add(major_radius=0.45, minor_radius=0.04, rotation=(math.radians(90), 0, 0), location=(2.15, 0.24, fz))
    bpy.context.active_object.data.materials.append(mat_fan_vio)

    bpy.ops.mesh.primitive_cylinder_add(radius=0.13, depth=0.12, rotation=(math.radians(90), 0, 0), location=(2.15, 0.24, fz))
    bpy.context.active_object.data.materials.append(mat_obsidian)

    for b in range(7):
        ang = (b / 7.0) * math.tau
        bx = 2.15 + math.cos(ang) * 0.26
        bz = fz + math.sin(ang) * 0.26
        bpy.ops.mesh.primitive_cube_add(size=1, location=(bx, 0.24, bz), rotation=(math.radians(28), ang, 0))
        bl = bpy.context.active_object
        bl.scale = (0.24, 0.02, 0.09)
        bl.data.materials.append(mat_fan_vio)

# Left Dual-Chamber Reservoir (Swirling Cryo Liquid Upper + Swirling Lava Magma Lower)
bpy.ops.mesh.primitive_cylinder_add(vertices=48, radius=0.38, depth=1.12, location=(-2.05, 0.05, 0.60))
bpy.context.active_object.data.materials.append(mat_cryo_liq)

bpy.ops.mesh.primitive_cylinder_add(vertices=48, radius=0.38, depth=0.95, location=(-2.05, 0.05, -0.50))
bpy.context.active_object.data.materials.append(mat_lava_liq)

# Center Divider Collar & Frost Crystals
bpy.ops.mesh.primitive_cylinder_add(vertices=32, radius=0.42, depth=0.10, location=(-2.05, 0.05, 0.02))
bpy.context.active_object.data.materials.append(mat_obsidian)

random.seed(9)
for k in range(32):
    ang = random.uniform(0, math.tau)
    cx = -2.05 + math.cos(ang) * 0.40
    cy = 0.05 + math.sin(ang) * 0.40
    cz = random.uniform(0.08, 1.14)
    bpy.ops.mesh.primitive_cone_add(vertices=5, radius1=0.045, depth=0.13, location=(cx, cy, cz),
                                    rotation=(random.uniform(-1, 1), random.uniform(-1, 1), ang))
    bpy.context.active_object.data.materials.append(mat_ice)

# Center Dark CPU Block with Glowing Cyan Gauge Frame (Not white)
bpy.ops.mesh.primitive_cube_add(size=1, location=(-0.15, 0.16, 0.35))
cpu = bpy.context.active_object
cpu.scale = (0.82, 0.22, 0.82)
cpu.data.materials.append(mat_cpu_dark)

bpy.ops.mesh.primitive_cube_add(size=1, location=(-0.15, 0.04, 0.35))
bezel = bpy.context.active_object
bezel.scale = (0.86, 0.03, 0.86)
bezel.data.materials.append(mat_cpu_rim)

bpy.ops.mesh.primitive_cube_add(size=1, location=(-0.15, 0.02, 0.35))
inner = bpy.context.active_object
inner.scale = (0.72, 0.035, 0.72)
inner.data.materials.append(mat_cpu_dark)

# Swirling Cryo & Lava Pipe Spools with Machined Copper/Brass Fittings
def build_pipe_run(name, points, mat_liq, mat_fit, radius=0.068):
    curve_data = bpy.data.curves.new(name, type='CURVE')
    curve_data.dimensions = '3D'
    curve_data.bevel_depth = radius
    curve_data.bevel_resolution = 12
    spline = curve_data.splines.new('POLY')
    spline.points.add(len(points) - 1)
    for i, pt in enumerate(points):
        spline.points[i].co = (*pt, 1.0)
    obj = bpy.data.objects.new(name, curve_data)
    scene.collection.objects.link(obj)
    obj.data.materials.append(mat_liq)

    for pt in points:
        bpy.ops.mesh.primitive_cylinder_add(vertices=24, radius=radius*1.55, depth=0.08, location=pt)
        bpy.context.active_object.data.materials.append(mat_fit)

build_pipe_run("Cryo_A", [(-1.67, 0.05, 0.85), (-0.90, 0.05, 0.85), (-0.90, 0.05, 0.55), (-0.58, 0.05, 0.55)], mat_cryo_liq, mat_copper)
build_pipe_run("Cryo_B", [(-2.05, 0.05, -1.00), (-2.05, 0.05, -1.42), (-0.70, 0.05, -1.42), (-0.70, 0.05, 0.15), (-0.58, 0.05, 0.15)], mat_cryo_liq, mat_copper)
build_pipe_run("Lava_A", [(0.28, 0.05, 0.55), (1.00, 0.05, 0.55), (1.00, 0.05, 0.95), (1.55, 0.05, 0.95)], mat_lava_liq, mat_brass)
build_pipe_run("Lava_B", [(0.28, 0.05, 0.15), (0.80, 0.05, 0.15), (0.80, 0.05, -0.85), (1.45, 0.05, -0.85), (1.45, 0.05, -1.35)], mat_lava_liq, mat_brass)

# Subtle Colored Accent Rim Lights (No white floodlight blowout)
for loc, col, energy in [
    ((-2.5, -2.2, 1.2), (0.05, 0.45, 1.0), 140),
    ((2.0, -2.2, -0.8), (1.0, 0.20, 0.02), 180),
]:
    bpy.ops.object.light_add(type='AREA', location=loc)
    lt = bpy.context.active_object
    lt.data.color = col
    lt.data.energy = energy
    lt.data.size = 2.0

cam_data = bpy.data.cameras.new("Reactor_Cam")
cam_data.lens = 35.0
cam_obj = bpy.data.objects.new("Reactor_Cam", cam_data)
scene.collection.objects.link(cam_obj)
scene.camera = cam_obj
cam_obj.location = (0.0, -5.0, 0.05)
trk = cam_obj.constraints.new(type='TRACK_TO')
trk.target = cpu
trk.track_axis = 'TRACK_NEGATIVE_Z'
trk.up_axis = 'UP_Y'

out_dir = os.path.expanduser("~/flg-os/renders/dual_loop_reactor")
scene.render.filepath = os.path.join(out_dir, "fixed_preview.png")
bpy.ops.render.render(write_still=True)
