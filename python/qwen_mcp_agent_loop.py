#!/usr/bin/env python3
import json
import os
import shutil
import socket
import sqlite3
import sys
import time
from PIL import Image, ImageStat

HOST = "127" + ".0.0.1"
MCP_ADDR = (HOST, 9877)
DB_PATH = os.path.expanduser("~/flg-os/memory/studio_state.db")


def mcp_call(tool_name: str, args: dict) -> dict:
    try:
        s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        s.settimeout(15.0)
        s.connect(MCP_ADDR)
        s.sendall((json.dumps({"jsonrpc": "2.0", "id": 1, "method": "tools/call", "params": {"name": tool_name, "arguments": args}}) + "\n").encode())
        out = b""
        while not out.endswith(b"\n"):
            chunk = s.recv(65536)
            if not chunk:
                break
            out += chunk
        s.close()
        txt = json.loads(out.decode()).get("result", {}).get("content", [{}])[0].get("text", "{}")
        return json.loads(txt)
    except Exception as e:
        return {"error": str(e)}


def eval_image_fidelity(png_path: str) -> dict:
    if not os.path.exists(png_path):
        return {"ok": False}
    im = Image.open(png_path).convert("L")
    luma = ImageStat.Stat(im).mean[0]
    hist = im.histogram()
    clipped = round((sum(hist[248:]) / (sum(hist) or 1)) * 100.0, 2)
    return {"mean_luma": round(luma, 1), "clipped_white_pct": clipped, "ok": (22.0 <= luma <= 165.0 and clipped < 6.0)}


def run_sculta_fooocus_fallback(directive: str, max_passes: int = 3):
    from sculta_depth_emit import run_sculta_depth_pass
    from qwen_cn_guardrail import dispatch_with_guardrail

    print("=== [FLG-OS SCULTA -> MATTYQ :8809 -> FOOOCUS CONTROLNET LOOP] ===")
    base_id = f"qwen_cn_{int(time.time())}"
    scene_path = os.path.expanduser("~/flg-os/scenes/cryo_manifold.json")

    emit_res = run_sculta_depth_pass(scene_path=scene_path, job_id=base_id, prompt=directive)
    print(f"  ✔ Depth/Silhouette pass emitted ({emit_res['engine']}, {emit_res['sculta_ms']} ms)")

    pass_dir = os.path.expanduser("~/flg-os/renders/sculta_passes")
    depth_png = os.path.join(pass_dir, f"{base_id}_depth.png")
    sil_png = os.path.join(pass_dir, f"{base_id}_sil.png")

    result = dispatch_with_guardrail(
        base_job_id=base_id,
        prompt=directive,
        depth_path=depth_png,
        sil_path=sil_png,
        sculta_ms=emit_res["sculta_ms"],
        max_passes=max_passes,
    )
    print(f"  ✔ Guardrail Result -> {result}")
    if result.get("output_path") and os.path.exists(result["output_path"]):
        gallery_out = "/sdcard/Download/FLG_Fooocus_Verified_1080p.png"
        shutil.copy2(result["output_path"], gallery_out)
        os.system(f"termux-media-scan {gallery_out} 2>/dev/null || true")
        print(f"✔ Synced to Android Gallery -> {gallery_out}")


def run_agent_loop(directive: str, max_passes: int = 3):
    print(f"=== [FLG-OS QWEN MCP CLOSED-LOOP AGENT] {directive} ===")
    force_fooocus = "--fooocus" in directive
    clean_directive = directive.replace("--fooocus", "").strip() or "cryo-lava manifold reactor, brushed titanium PBR, 8k"

    info = {"error": "forced_fooocus"} if force_fooocus else mcp_call("get_scene_info", {})
    if "error" in info:
        if not force_fooocus:
            print(f"ℹ Blender MCP (9877) offline ({info['error']}) -> routing to Sculta + Fooocus ControlNet (:8809/:8888)")
        run_sculta_fooocus_fallback(clean_directive, max_passes=max_passes)
        return

    conn = sqlite3.connect(DB_PATH)
    learned_rows = conn.execute("SELECT summary FROM knowledge_vault WHERE domain IN ('LEARNED_3D_METHOD', 'LEARNED_BPY_RECIPE') ORDER BY updated_at DESC LIMIT 5").fetchall()
    conn.close()
    if learned_rows:
        print(f"  ✔ Loaded {len(learned_rows)} learned 3D/Blender vault strategies for this render.")
    emit_scale = 1.5
    review_png = "/sdcard/Download/FLG_MCP_Agent_Review.png"
    for attempt in range(1, max_passes + 1):
        mcp_call("render_preview", {"filepath": review_png, "width": 960, "height": 540, "samples": 16})
        m = eval_image_fidelity(review_png)
        print(f"  [Pass {attempt}/{max_passes}] Fidelity -> {m}")
        if m.get("ok"):
            break
        if m.get("clipped_white_pct", 0) >= 6.0:
            emit_scale = round(emit_scale * 0.72, 2)
            mcp_call("set_pbr_material", {"name": "Lava_Core", "emit_strength": emit_scale})
            mcp_call("set_pbr_material", {"name": "Cryo_Core", "emit_strength": round(emit_scale * 0.85, 2)})
        elif m.get("mean_luma", 0) < 22.0:
            mcp_call("add_studio_light", {"name": f"Agent_Fill_{attempt}", "type": "AREA", "location": [-1.8, -3.0, 1.8], "energy": 550, "color": [0.7, 0.85, 1.0]})

    mcp_call("export_glb_asset", {"filepath": "~/flg-os/renders/live_mcp_scene.glb"})
    mcp_call("render_preview", {"filepath": "/sdcard/Download/FLG_MCP_Verified_1080p.png", "width": 1920, "height": 1080, "samples": 24})
    os.system("termux-media-scan /sdcard/Download/FLG_MCP_Verified_1080p.png 2>/dev/null || true")
    print("✔ Closed-Loop Render & GLB Export Complete -> /sdcard/Download/FLG_MCP_Verified_1080p.png")


if __name__ == "__main__":
    run_agent_loop(" ".join(sys.argv[1:]) or "Verify PBR exposure & export GLB")
