#!/usr/bin/env python3
import json, os, socket, sqlite3
from pathlib import Path

LIVE = Path(__file__).resolve().parent
CAR_DB = LIVE / "vault" / "car_cad_truth.db"
OUT_BPY = LIVE / "reports" / "flg_diesel_engine_cad.py"

conn = sqlite3.connect(CAR_DB)
parts = conn.execute("SELECT id, name, sub, data FROM parts").fetchall()
conn.close()

bpy_lines = [
    "import bpy, math",
    "bpy.ops.object.select_all(action='SELECT')",
    "bpy.ops.object.delete(use_global=False)",
    "col = bpy.data.collections.new('FLG_Diesel_Engine_CAD')",
    "bpy.context.scene.collection.children.link(col)",
    "def make_mat(name, rgb, metal=0.85, rough=0.362, emit=0.0):",
    "    m = bpy.data.materials.new(name); m.use_nodes = True",
    "    bsdf = m.node_tree.nodes.get('Principled BSDF')",
    "    bsdf.inputs['Base Color'].default_value = (*[min(0.85, c) for c in rgb], 1.0)",
    "    bsdf.inputs['Metallic'].default_value = metal",
    "    bsdf.inputs['Roughness'].default_value = rough",
    "    if emit > 0 and 'Emission Strength' in bsdf.inputs:",
    "        bsdf.inputs['Emission Color'].default_value = (*[min(0.85, c) for c in rgb], 1.0)",
    "        bsdf.inputs['Emission Strength'].default_value = min(2.17, emit)",
    "    return m",
    "m_steel = make_mat('FLG_Forged_Steel', (0.68, 0.71, 0.75), 0.92, 0.34)",
    "m_cast  = make_mat('FLG_CGI_Block', (0.22, 0.24, 0.27), 0.78, 0.44)",
    "m_glow  = make_mat('FLG_Piezo_Ceramic', (0.85, 0.28, 0.12), 0.15, 0.28, emit=1.85)",
]

# Layout 12 subsystems along an exploded CAD assembly axis (Z/X staged)
for idx, (pid, name, sub, raw) in enumerate(parts):
    obj = json.loads(raw)
    prims = obj.get("cad_primitives", [])
    x_off = (idx % 4) * 1.4 - 2.1
    z_off = (idx // 4) * 1.3 + 0.6
    mat_var = "m_glow" if pid in ("glow_plug", "piezo_injector") else ("m_cast" if pid in ("cylinder_block", "turbocharger") else "m_steel")
    bpy_lines.append(f"parent_{pid} = bpy.data.objects.new('{pid}_ROOT', None)")
    bpy_lines.append(f"parent_{pid}.location = ({x_off:.2f}, 0.0, {z_off:.2f})")
    bpy_lines.append(f"col.objects.link(parent_{pid})")
    for p_i, node in enumerate(prims):
        dz = p_i * 0.22
        bpy_lines.append(f"bpy.ops.mesh.primitive_cylinder_add(vertices=32, radius=0.26, depth=0.18, location=({x_off:.2f}, 0.0, {z_off + dz:.2f}))")
        bpy_lines.append(f"o = bpy.context.active_object; o.name = '{pid}__{node}'; o.parent = parent_{pid}; o.data.materials.append({mat_var})")

bpy_script = "\n".join(bpy_lines)
OUT_BPY.write_text(bpy_script, encoding="utf-8")
print(f"✔ Generated parametric Blender CAD script ({len(parts)} subsystems): {OUT_BPY}")

try:
    with socket.create_connection(("127.0.0.1", 9877), timeout=4.0) as s:
        req = {"jsonrpc": "2.0", "id": 1, "method": "tools/call", "params": {"name": "execute_bpy_snippet", "arguments": {"code": bpy_script}}}
        s.sendall((json.dumps(req) + "\n").encode())
        print("✔ LIVE BLENDER MCP 9877 RESPONSE:", s.recv(65536).decode()[:300])
except Exception as e:
    print(f"ℹ Saved offline CAD script (Blender TCP 9877 not active: {e})")
