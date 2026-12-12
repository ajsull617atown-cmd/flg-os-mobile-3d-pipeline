import json
import math
import os
import re
import sqlite3
import subprocess
import sys
import time

HOME = os.path.expanduser("~")
DB_PATH = os.path.join(HOME, "flg-os/memory/studio_state.db")
STUDIO_BLEND = os.path.join(HOME, "flg-os/renders/real_car_studio/real_car_studio.blend")
BASE_IMPORT_SCRIPT = os.path.join(HOME, "flg-os/renders/real_car_studio/import_and_render.py")
MCP_OUT_DIR = os.path.join(HOME, "flg-os/renders/mcp_shots")
os.makedirs(MCP_OUT_DIR, exist_ok=True)

def build_bpy_action_script(command: str, shot_dir: str, render_video: bool) -> str:
    cmd = command.lower()
    frames = 90 if render_video else 1

    # Detect camera behavior from plain English
    if "fpv" in cmd or "drone" in cmd:
        cam_block = """
# FPV Drone Swoop & Dive Orbit around Hero Subject
for f, loc, roll in [
    (1,  (-7.5, -8.5, 4.2), math.radians(-18)),
    (30, (-2.8, -3.6, 0.75), math.radians(22)),
    (60, (4.8,  -1.8, 1.35), math.radians(-15)),
    (90, (5.5,   6.2, 3.4), math.radians(12)),
]:
    cam.location = loc
    cam.keyframe_insert(data_path="location", frame=f)
    cam.data.lens = 24.0
"""
    elif "orbit" in cmd or "360" in cmd or "spin around" in cmd:
        cam_block = """
# Smooth 360-Degree Cinema Turntable Orbit
for f in range(1, 91, 10):
    ang = math.radians((f - 1) * 4.0)
    cam.location = (math.cos(ang) * 6.2, math.sin(ang) * 6.2, 1.45)
    cam.keyframe_insert(data_path="location", frame=f)
"""
    elif "roll" in cmd or "highway" in cmd or "chase" in cmd or "low" in cmd:
        cam_block = """
# Low-Angle Rolling Wheel-Level Tracking Shot
for f, loc in [
    (1,  (-3.2, -5.2, 0.55)),
    (45, (-3.6, -2.5, 0.48)),
    (90, (-3.1,  3.8, 0.65)),
]:
    cam.location = loc
    cam.keyframe_insert(data_path="location", frame=f)
    cam.data.lens = 35.0
"""
    else:
        cam_block = """
# Dynamic Three-Quarter Hero Push-In
for f, loc in [
    (1,  (-5.4, -7.0, 1.45)),
    (90, (-3.8, -4.6, 1.15)),
]:
    cam.location = loc
    cam.keyframe_insert(data_path="location", frame=f)
"""

    # Detect mechanical part animations (wheels, rotors, doors, hood)
    mech_block = """
# Auto-detect named car sub-parts (wheels, rotors, doors, hood) in imported .glb
for obj in bpy.context.scene.objects:
    nm = obj.name.lower()
"""
    if "wheel" in cmd or "spin" in cmd or "rotor" in cmd or "drive" in cmd:
        mech_block += """
    if any(k in nm for k in ("wheel", "tire", "rim", "rotor", "brake")):
        obj.rotation_mode = 'XYZ'
        obj.keyframe_insert(data_path="rotation_euler", frame=1)
        obj.rotation_euler.x += math.radians(-2880)
        obj.keyframe_insert(data_path="rotation_euler", frame=90)
"""
    if "door" in cmd or "bounce" in cmd:
        mech_block += """
    if "door" in nm:
        obj.rotation_mode = 'XYZ'
        base_z = obj.rotation_euler.z
        for f, off in [(1, 0.0), (25, 0.65), (45, 0.45), (65, 0.68), (90, 0.0)]:
            obj.rotation_euler.z = base_z + off
            obj.keyframe_insert(data_path="rotation_euler", frame=f)
"""
    if "hood" in cmd or "bonnet" in cmd or "engine" in cmd:
        mech_block += """
    if any(k in nm for k in ("hood", "bonnet")):
        obj.rotation_mode = 'XYZ'
        base_x = obj.rotation_euler.x
        for f, off in [(1, 0.0), (30, -0.55), (70, -0.55), (90, 0.0)]:
            obj.rotation_euler.x = base_x + off
            obj.keyframe_insert(data_path="rotation_euler", frame=f)
"""

    render_block = f"""
scene.frame_start = 1
scene.frame_end = {frames}
scene.render.fps = 60
scene.eevee.taa_render_samples = 16
scene.render.use_motion_blur = True
scene.render.motion_blur_shutter = 0.45
scene.render.filepath = "{shot_dir}/frames/"
bpy.ops.wm.save_as_mainfile(filepath="{shot_dir}/mcp_scene.blend")
bpy.ops.render.render(animation={str(render_video)})
if not {str(render_video)}:
    scene.frame_set(1)
    scene.render.filepath = "{shot_dir}/mcp_hero.png"
    bpy.ops.render.render(write_still=True)
"""

    return f"""import bpy, math, os

# Load existing real_car_studio.blend if built, otherwise run importer first
studio_blend = "{STUDIO_BLEND}"
if os.path.exists(studio_blend):
    bpy.ops.wm.open_mainfile(filepath=studio_blend)
else:
    exec(open("{BASE_IMPORT_SCRIPT}").read())

scene = bpy.context.scene
cam = scene.camera

# Focus target on center of imported 3D hero model
meshes = [o for o in scene.objects if o.type == 'MESH' and 'Plane' not in o.name]
target_obj = meshes[0] if meshes else scene.objects.get("Plane")
if cam and target_obj:
    for c in list(cam.constraints):
        cam.constraints.remove(c)
    trk = cam.constraints.new(type='TRACK_TO')
    trk.target = target_obj
    trk.track_axis = 'TRACK_NEGATIVE_Z'
    trk.up_axis = 'UP_Y'

{cam_block}
{mech_block}
{render_block}
print("✔ FLG-OS MCP Execution Complete for: {command}")
"""

def main():
    if len(sys.argv) < 2:
        print('Usage: python3 blender_mcp_director.py "<plain english command>" [--video]')
        sys.exit(1)

    render_video = "--video" in sys.argv
    words = [a for a in sys.argv[1:] if a != "--video"]
    command = " ".join(words)

    slug = re.sub(r"[^a-z0-9]+", "_", command.lower()).strip("_")[:32] or "shot"
    shot_dir = os.path.join(MCP_OUT_DIR, f"{slug}_{int(time.time())}")
    os.makedirs(os.path.join(shot_dir, "frames"), exist_ok=True)

    script_path = os.path.join(shot_dir, "mcp_action.py")
    bpy_code = build_bpy_action_script(command, shot_dir, render_video)
    with open(script_path, "w") as f:
        f.write(bpy_code)

    print(f"[FLG-OS MCP] Directive: '{command}'")
    print(f"[FLG-OS MCP] Generated bpy script -> {script_path}")

    # Sync any newly downloaded .glb from Android Downloads into hero_car.glb slot automatically
    dl_dir = "/sdcard/Download"
    if os.path.isdir(dl_dir):
        glbs = sorted([os.path.join(dl_dir, fn) for fn in os.listdir(dl_dir) if fn.lower().endswith((".glb", ".gltf", ".fbx", ".obj"))],
                      key=os.path.getmtime, reverse=True)
        if glbs:
            import shutil
            shutil.copy2(glbs[0], os.path.join(HOME, "flg-os/assets/models/hero_car.glb"))
            print(f"[FLG-OS MCP] Auto-loaded latest 3D model from Downloads: {os.path.basename(glbs[0])}")

    # Execute inside Ubuntu proot Blender 4.0.2
    subprocess.run([
        "proot-distro", "login", "ubuntu",
        "--bind", "/data/data/com.termux/files/home:/root/termux_home",
        "--", "bash", "-c",
        f"ln -sfn /root/termux_home/flg-os ~/flg-os && blender -b --python {script_path}"
    ])

    if render_video and any(fn.endswith(".png") for fn in os.listdir(os.path.join(shot_dir, "frames"))):
        mp4_out = f"/sdcard/Download/FLG_MCP_{slug}.mp4"
        subprocess.run([
            "ffmpeg", "-y", "-framerate", "60",
            "-i", os.path.join(shot_dir, "frames/%04d.png"),
            "-c:v", "libx264", "-pix_fmt", "yuv420p", "-crf", "18", mp4_out
        ])
        print(f"✔ Final 60FPS Video exported to Gallery: {mp4_out}")
    elif os.path.exists(os.path.join(shot_dir, "mcp_hero.png")):
        import shutil
        png_out = f"/sdcard/Download/FLG_MCP_{slug}.png"
        shutil.copy2(os.path.join(shot_dir, "mcp_hero.png"), png_out)
        print(f"✔ Rendered Hero Frame exported to Gallery: {png_out}")

if __name__ == "__main__":
    main()
