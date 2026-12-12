#!/usr/bin/env python3
import json, os, time, shutil, subprocess
from pathlib import Path

ROOT = Path(os.environ.get("FLG_ROOT", Path.home() / "FLG-OS"))
RUNTIME = ROOT / "runtime/flg-vulkan"
FORGE = ROOT / "flg-vulkan-forge"

def run(args):
    try:
        p = subprocess.run(args, capture_output=True, text=True, timeout=15)
        return {
            "returncode": p.returncode,
            "output": (p.stdout + p.stderr)[-5000:]
        }
    except Exception as e:
        return {"error": str(e)}

def main():
    report = {
        "created": time.time(),
        "device_query": run(["vulkaninfo", "--summary"])
            if shutil.which("vulkaninfo") else {"status": "unavailable"},
        "vkcube_available": bool(shutil.which("vkcube")),
        "shader_compiler": (
            shutil.which("glslangValidator") or shutil.which("glslc")
        ),
        "spirv_validator": shutil.which("spirv-val"),
        "shader_count": len(list(
            (FORGE / "assets/shaders").glob("*")
        )),
        "spirv_count": len(list(
            (RUNTIME / "shader-vault").glob("*.spv")
        )),
        "renderer_contract": str(
            FORGE / "renderer/renderer_contract.json"
        )
    }
    path = RUNTIME / "reports/renderer-status.json"
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(report, indent=2))
    print(json.dumps(report, indent=2))

if __name__ == "__main__":
    main()
