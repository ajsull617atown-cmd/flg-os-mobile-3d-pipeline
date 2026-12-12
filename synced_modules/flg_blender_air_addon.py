import blf
import bpy
import json
import math
import os
import socket

UDP_PORT = 9876
MCP_PORT = 9877

udp_sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
udp_sock.bind(("127.0.0.1", UDP_PORT))
udp_sock.setblocking(False)

mcp_srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
mcp_srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
mcp_srv.bind(("127.0.0.1", MCP_PORT))
mcp_srv.listen(8)
mcp_srv.setblocking(False)

_cut_accum = 0.0
_smooth_accum = 0.0
_hud_state = {
    "mode": "MCP + AIR LIVE",
    "cuts": 12,
    "smoothness": 0.85,
    "last_gesture": "READY",
    "active_part": "Pipe_Spool_Assembly",
    "mcp_calls": 0
}
_draw_handle = None

def load_flg_pbr_baseline():
    p = os.path.expanduser("~/flg-os/memory/studio_pbr_baseline.json")
    defaults = {"target_roughness": 0.362, "safe_max_emission": 2.17, "max_albedo": 0.85}
    try:
        import json as _json
        if os.path.exists(p):
            with open(p, "r", encoding="utf-8") as _f:
                defaults.update(_json.load(_f))
    except Exception:
        pass
    return defaults

MCP_TOOLS = [
    {"name": "get_scene_info", "description": "List scene objects, active render engine, and current frame."},
    {"name": "inspect_object", "description": "Return location, rotation, scale, and materials of an object."},
    {"name": "transform_object", "description": "Move, rotate (degrees), or scale a named 3D object."},
    {"name": "set_pbr_material", "description": "Update Base Color, Metallic, Roughness, and Emission on a material."},
    {"name": "set_camera_rig", "description": "Position camera, set lens (mm), and lock TRACK_TO target."},
    {"name": "add_studio_light", "description": "Create an AREA/POINT light with energy and RGB color."},
    {"name": "import_glb_asset", "description": "Import a .glb/.gltf model into the active scene."},
    {"name": "export_glb_asset", "description": "Export the current scene as a .glb binary for Three.js / Godot."},
    {"name": "render_preview", "description": "Render a verification frame to PNG for fidelity review."},
    {"name": "execute_bpy_snippet", "description": "Run custom bpy Python code inside Blender."}
]

def handle_mcp_tool(name: str, args: dict) -> dict:
    scene = bpy.context.scene
    _hud_state["mcp_calls"] += 1
    _hud_state["last_gesture"] = f"MCP:{name}"

    if name == "get_scene_info":
        objs = [{"name": o.name, "type": o.type, "loc": [round(v, 3) for v in o.location]} for o in scene.objects]
        return {"engine": scene.render.engine, "frame": scene.frame_current, "objects": objs}

    elif name == "inspect_object":
        obj = bpy.data.objects.get(args.get("name", ""))
        if not obj:
            return {"error": "Object not found"}
        return {
            "name": obj.name,
            "type": obj.type,
            "location": [round(v, 4) for v in obj.location],
            "rotation_deg": [round(math.degrees(v), 2) for v in obj.rotation_euler],
            "scale": [round(v, 4) for v in obj.scale],
            "materials": [m.name for m in getattr(obj.data, "materials", []) if m]
        }

    elif name == "transform_object":
        obj = bpy.data.objects.get(args.get("name", ""))
        if not obj:
            return {"error": "Object not found"}
        if "location" in args:
            obj.location = tuple(args["location"])
        if "rotation_deg" in args:
            obj.rotation_euler = tuple(math.radians(a) for a in args["rotation_deg"])
        if "scale" in args:
            obj.scale = tuple(args["scale"])
        bpy.context.view_layer.update()
        return {"ok": True, "name": obj.name}

    elif name == "set_pbr_material":
        pbr = load_flg_pbr_baseline()
        max_alb = float(pbr.get("max_albedo", 0.85))
        max_emit = float(pbr.get("safe_max_emission", 2.17))
        def_rough = float(pbr.get("target_roughness", 0.362))
        mat = bpy.data.materials.get(args.get("name", ""))
        if not mat:
            mat = bpy.data.materials.new(args.get("name", "FLG_Mat"))
            mat.use_nodes = True
        bsdf = mat.node_tree.nodes.get("Principled BSDF")
        if bsdf:
            if "base_color" in args:
                clamped_rgb = [min(max_alb, max(0.0, float(c))) for c in args["base_color"][:3]]
                bsdf.inputs["Base Color"].default_value = (*clamped_rgb, 1.0)
            if "metallic" in args:
                bsdf.inputs["Metallic"].default_value = float(args["metallic"])
            if "roughness" in args:
                bsdf.inputs["Roughness"].default_value = float(args["roughness"])
            elif mat.name not in bpy.data.materials or args.get("use_baseline", True):
                bsdf.inputs["Roughness"].default_value = def_rough
            if "emit_color" in args and "Emission Color" in bsdf.inputs:
                bsdf.inputs["Emission Color"].default_value = (*args["emit_color"][:3], 1.0)
            if "emit_strength" in args and "Emission Strength" in bsdf.inputs:
                bsdf.inputs["Emission Strength"].default_value = min(max_emit, max(0.0, float(args["emit_strength"])))
        return {"ok": True, "material": mat.name, "baseline_applied": pbr}

    elif name == "set_camera_rig":
        cam = scene.camera
        if not cam:
            cd = bpy.data.cameras.new("MCP_Cam")
            cam = bpy.objects.new("MCP_Cam", cd)
            scene.collection.objects.link(cam)
            scene.camera = cam
        if "location" in args:
            cam.location = tuple(args["location"])
        if "lens" in args:
            cam.data.lens = float(args["lens"])
        target = bpy.data.objects.get(args.get("target", ""))
        if target:
            for c in list(cam.constraints):
                cam.constraints.remove(c)
            trk = cam.constraints.new(type="TRACK_TO")
            trk.target = target
            trk.track_axis = "TRACK_NEGATIVE_Z"
            trk.up_axis = "UP_Y"
        return {"ok": True, "camera": cam.name}

    elif name == "add_studio_light":
        bpy.ops.object.light_add(type=args.get("type", "AREA"), location=tuple(args.get("location", (0.0, -3.0, 2.5))))
        lt = bpy.context.active_object
        lt.name = args.get("name", "MCP_Light")
        lt.data.energy = float(args.get("energy", 500.0))
        if "color" in args:
            lt.data.color = tuple(args["color"][:3])
        return {"ok": True, "light": lt.name}

    elif name == "import_glb_asset":
        fp = os.path.expanduser(args.get("filepath", ""))
        if not os.path.exists(fp):
            return {"error": "File not found"}
        bpy.ops.import_scene.gltf(filepath=fp)
        return {"ok": True, "imported": fp}

    elif name == "export_glb_asset":
        out = os.path.expanduser(args.get("filepath", "~/flg-os/renders/mcp_export.glb"))
        os.makedirs(os.path.dirname(out), exist_ok=True)
        bpy.ops.export_scene.gltf(filepath=out, export_format="GLB")
        return {"ok": True, "exported": out}

    elif name == "render_preview":
        out = os.path.expanduser(args.get("filepath", "/sdcard/Download/FLG_MCP_Review.png"))
        scene.render.resolution_x = int(args.get("width", 1280))
        scene.render.resolution_y = int(args.get("height", 720))
        scene.eevee.taa_render_samples = int(args.get("samples", 16))
        scene.render.filepath = out
        bpy.ops.render.render(write_still=True)
        return {"ok": True, "rendered": out}

    elif name == "execute_bpy_snippet":
        ns = {"bpy": bpy, "math": math, "os": os, "result": None}
        exec(args.get("code", ""), ns)
        return {"ok": True, "result": str(ns.get("result"))}

    return {"error": f"Unknown tool: {name}"}

def process_mcp_rpc(raw_bytes: bytes) -> bytes:
    try:
        req = json.loads(raw_bytes.decode("utf-8"))
        rpc_id = req.get("id", 1)
        method = req.get("method", "")
        params = req.get("params", {})
        if method == "initialize":
            res = {"protocolVersion": "2024-11-05", "serverInfo": {"name": "flg-blender-mcp", "version": "8.1"}, "capabilities": {"tools": {}}}
        elif method == "tools/list":
            res = {"tools": MCP_TOOLS}
        elif method == "tools/call":
            res = {"content": [{"type": "text", "text": json.dumps(handle_mcp_tool(params.get("name", ""), params.get("arguments", {})))}]}
        else:
            res = {"error": f"Unsupported method {method}"}
        return (json.dumps({"jsonrpc": "2.0", "id": rpc_id, "result": res}) + "\n").encode("utf-8")
    except Exception as e:
        return (json.dumps({"jsonrpc": "2.0", "id": None, "error": {"code": -32000, "message": str(e)}}) + "\n").encode("utf-8")

def draw_flg_hud_callback():
    font_id = 0
    x, y = 28, 72
    blf.position(font_id, x, y + 48, 0)
    blf.size(font_id, 16)
    blf.color(font_id, 0.86, 0.08, 0.24, 1.0)
    blf.draw(font_id, f"FLG-OS // MCP-9877 + S PEN AIR-9876 (CALLS: {_hud_state['mcp_calls']})")
    blf.position(font_id, x, y + 24, 0)
    blf.size(font_id, 13)
    blf.color(font_id, 1.0, 0.27, 0.0, 0.95)
    blf.draw(font_id, f"MODE: {_hud_state['mode']}  |  LAST: {_hud_state['last_gesture']}")
    blf.position(font_id, x, y, 0)
    blf.color(font_id, 0.95, 0.85, 0.82, 0.92)
    blf.draw(font_id, f"CUTS: {_hud_state['cuts']}  |  SMOOTH: {_hud_state['smoothness']:.2f}  |  PART: {_hud_state['active_part']}")

def tag_redraw():
    if bpy.context.screen:
        for area in bpy.context.screen.areas:
            if area.type == "VIEW_3D":
                area.tag_redraw()

def flg_air_and_mcp_timer():
    global _cut_accum, _smooth_accum
    dirty = False
    try:
        while True:
            raw, _ = udp_sock.recvfrom(4096)
            msg = json.loads(raw.decode("utf-8"))
            target = msg.get("target")
            if target == "BLENDER_PIPE_SCRUB":
                _hud_state["mode"] = "CLUTCH SCRUB"
                _cut_accum += float(msg.get("delta_cuts", 0.0)) * 8.0
                op = bpy.context.active_operator
                if op and hasattr(op, "number_cuts") and abs(_cut_accum) >= 1.0:
                    step = int(_cut_accum)
                    _cut_accum -= step
                    op.number_cuts = max(1, min(64, op.number_cuts + step))
                    _hud_state["cuts"] = op.number_cuts
                dirty = True
            elif target == "BLENDER_AIR_CMD":
                _hud_state["last_gesture"] = msg.get("gesture", "AIR_CMD")
                dirty = True
    except BlockingIOError:
        pass

    try:
        while True:
            conn, _ = mcp_srv.accept()
            conn.settimeout(0.5)
            data = conn.recv(65536)
            if data:
                conn.sendall(process_mcp_rpc(data))
                dirty = True
            conn.close()
    except BlockingIOError:
        pass

    if dirty:
        tag_redraw()
    return 0.016

if _draw_handle is None and hasattr(bpy.types, "SpaceView3D"):
    _draw_handle = bpy.types.SpaceView3D.draw_handler_add(draw_flg_hud_callback, (), "WINDOW", "POST_PIXEL")

if not bpy.app.timers.is_registered(flg_air_and_mcp_timer):
    bpy.app.timers.register(flg_air_and_mcp_timer)
    print(f"[FLG-OS Blender] Dual Server Active: UDP {UDP_PORT} + TCP {MCP_PORT}")
