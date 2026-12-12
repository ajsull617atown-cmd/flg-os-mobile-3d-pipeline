import bpy
import bmesh
import math

def build_flg_starter_studio():
    scene = bpy.context.scene
    # Clear existing objects safely without wiping scene context
    for obj in list(bpy.data.objects):
        bpy.data.objects.remove(obj, do_unlink=True)
    for mesh in list(bpy.data.meshes):
        bpy.data.meshes.remove(mesh)
    for light in list(bpy.data.lights):
        bpy.data.lights.remove(light)
    for cam in list(bpy.data.cameras):
        bpy.data.cameras.remove(cam)

    # 1. Create FLG_Studio_Floor via bmesh + bpy.data
    mesh = bpy.data.meshes.new("FLG_Studio_Floor_Mesh")
    bm = bmesh.new()
    bmesh.ops.create_grid(bm, x_segments=1, y_segments=1, size=6.0)
    bm.to_mesh(mesh)
    bm.free()

    floor = bpy.data.objects.new("FLG_Studio_Floor", mesh)
    scene.collection.objects.link(floor)

    mat = bpy.data.materials.new(name="FLG_Dark_Studio_Mat")
    mat.use_nodes = True
    bsdf = mat.node_tree.nodes.get("Principled BSDF")
    if bsdf:
        bsdf.inputs["Base Color"].default_value = (0.08, 0.08, 0.09, 1.0)
        bsdf.inputs["Roughness"].default_value = 0.65
        if "Emission Strength" in bsdf.inputs:
            bsdf.inputs["Emission Strength"].default_value = 0.0
    floor.data.materials.append(mat)

    # 2. Create FLG_Key_Light via bpy.data
    light_data = bpy.data.lights.new(name="FLG_Key_Light_Data", type="AREA")
    light_data.energy = 180.0
    key = bpy.data.objects.new("FLG_Key_Light", light_data)
    key.location = (3.0, -3.0, 4.5)
    key.rotation_euler = (math.radians(48.0), 0.0, math.radians(45.0))
    scene.collection.objects.link(key)

    # 3. Create FLG_Main_Cam via bpy.data
    cam_data = bpy.data.cameras.new(name="FLG_Main_Cam_Data")
    cam = bpy.data.objects.new("FLG_Main_Cam", cam_data)
    cam.location = (0.0, -5.5, 2.2)
    cam.rotation_euler = (math.radians(72.0), 0.0, 0.0)
    scene.collection.objects.link(cam)
    scene.camera = cam

    return {"status": "ok", "objects": [o.name for o in scene.objects]}

result = build_flg_starter_studio()
