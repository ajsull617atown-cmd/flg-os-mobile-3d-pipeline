#!/usr/bin/env python3
import argparse
import hashlib
import json
import math
import os
import shutil
import statistics
import subprocess
import time
from pathlib import Path

ROOT = Path(os.environ.get("FLG_ROOT", Path.home() / "FLG-OS"))
FORGE = Path(os.environ.get("FLG_VULKAN_FORGE", ROOT / "flg-vulkan-forge"))
RUNTIME = Path(os.environ.get("FLG_VULKAN_RUNTIME",
                              ROOT / "runtime/flg-vulkan"))
SHADERS = FORGE / "assets/shaders"
VAULT = RUNTIME / "shader-vault"
REPORTS = RUNTIME / "reports"
HISTORY = RUNTIME / "shader-experiments.jsonl"
BEST = RUNTIME / "best-shaders.json"

for p in (VAULT, REPORTS, RUNTIME):
    p.mkdir(parents=True, exist_ok=True)

def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def append_json(path, data):
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("a") as f:
        f.write(json.dumps(data, sort_keys=True) + "\n")

def atomic_json(path, data):
    tmp = path.with_suffix(path.suffix + ".tmp")
    tmp.write_text(json.dumps(data, indent=2))
    tmp.replace(path)

def compiler():
    return shutil.which("glslangValidator") or shutil.which("glslc")

def compile_shader(source):
    source = Path(source)
    if not source.exists():
        raise FileNotFoundError(source)

    tool = compiler()
    if not tool:
        return {
            "status": "compiler-unavailable",
            "source": str(source),
            "sha256": digest(source)
        }

    output = VAULT / (source.name + ".spv")
    if Path(tool).name == "glslc":
        cmd = [tool, str(source), "-o", str(output), "-O"]
    else:
        stage = {
            ".vert": "vert",
            ".frag": "frag",
            ".comp": "comp"
        }.get(source.suffix)
        if not stage:
            raise ValueError("Unsupported shader stage: " + source.suffix)
        cmd = [tool, "-V", "-S", stage, str(source), "-o", str(output)]

    start = time.perf_counter()
    p = subprocess.run(cmd, capture_output=True, text=True, timeout=90)
    duration = time.perf_counter() - start

    result = {
        "source": str(source),
        "output": str(output),
        "compiler": tool,
        "compile_seconds": round(duration, 6),
        "returncode": p.returncode,
        "status": "compiled" if p.returncode == 0 else "compile-failed",
        "stdout": p.stdout[-2000:],
        "stderr": p.stderr[-2000:],
        "sha256": digest(source)
    }

    if p.returncode == 0 and shutil.which("spirv-val"):
        val = subprocess.run(
            ["spirv-val", str(output)],
            capture_output=True, text=True, timeout=30
        )
        result["spirv_validation"] = (
            "passed" if val.returncode == 0 else "failed"
        )
        result["spirv_validation_output"] = (
            val.stdout + val.stderr
        )[-2000:]

    append_json(HISTORY, {
        "type": "compile",
        "time": time.time(),
        **result
    })
    return result

def compile_all():
    results = []
    for source in sorted(SHADERS.iterdir()):
        if source.suffix in (".vert", ".frag", ".comp"):
            try:
                results.append(compile_shader(source))
            except Exception as e:
                results.append({
                    "source": str(source),
                    "status": "error",
                    "error": str(e)
                })

    report = {
        "created": time.time(),
        "compiler": compiler(),
        "compiled": sum(x.get("status") == "compiled" for x in results),
        "failed": sum(x.get("status") == "compile-failed" for x in results),
        "unavailable": sum(
            x.get("status") == "compiler-unavailable" for x in results
        ),
        "results": results
    }
    atomic_json(REPORTS / "shader-compile-report.json", report)
    return report

def record(args):
    if args.fps <= 0 or args.frame_ms <= 0:
        raise ValueError("FPS and frame time must be positive")
    if args.temperature < 0 or args.temperature > 120:
        raise ValueError("Temperature outside accepted sensor range")

    item = {
        "type": "experiment",
        "time": time.time(),
        "shader": args.shader,
        "variant": args.variant,
        "fps": args.fps,
        "frame_ms": args.frame_ms,
        "temperature": args.temperature,
        "visual_score": max(0.0, min(100.0, args.visual_score)),
        "stutter_count": max(0, args.stutters),
        "notes": args.notes or ""
    }
    append_json(HISTORY, item)
    print(json.dumps(item, indent=2))

def learn():
    rows = []
    if HISTORY.exists():
        for line in HISTORY.read_text().splitlines():
            try:
                item = json.loads(line)
                if item.get("type") == "experiment":
                    rows.append(item)
            except Exception:
                pass

    groups = {}
    for row in rows:
        key = row.get("variant", "unknown")
        groups.setdefault(key, []).append(row)

    results = {}
    for variant, samples in groups.items():
        # Favor smooth frame times, FPS, visual quality and lower heat.
        scores = []
        for s in samples:
            fps = float(s["fps"])
            frame = float(s["frame_ms"])
            heat = float(s["temperature"])
            visual = float(s["visual_score"])
            stutters = float(s["stutter_count"])

            thermal_penalty = max(0.0, heat - 40.0) * 1.8
            frame_penalty = max(0.0, frame - 1000.0 / 35.0) * 0.8
            stutter_penalty = min(30.0, stutters * 1.5)

            score = (
                min(35.0, fps) * 1.0
                + visual * 0.35
                - thermal_penalty
                - frame_penalty
                - stutter_penalty
            )
            scores.append(score)

        results[variant] = {
            "samples": len(samples),
            "mean_score": round(statistics.mean(scores), 3),
            "best_score": round(max(scores), 3),
            "mean_fps": round(statistics.mean(
                float(s["fps"]) for s in samples
            ), 2),
            "mean_frame_ms": round(statistics.mean(
                float(s["frame_ms"]) for s in samples
            ), 3),
            "mean_temperature": round(statistics.mean(
                float(s["temperature"]) for s in samples
            ), 2)
        }

    ranked = sorted(
        results.items(),
        key=lambda x: (x[1]["mean_score"], x[1]["samples"]),
        reverse=True
    )

    best = {
        "updated": time.time(),
        "experiment_count": len(rows),
        "variants": results,
        "ranking": [
            {"variant": k, **v} for k, v in ranked
        ],
        "best_variant": ranked[0][0] if ranked else None,
        "learning_status": (
            "needs-more-real-world-samples" if len(rows) < 3
            else "ranked-from-recorded-measurements"
        )
    }
    atomic_json(BEST, best)
    atomic_json(REPORTS / "shader-learning-report.json", best)
    return best

def status():
    print("FLG VULKAN SHADER FORGE")
    print("Compiler:", compiler() or "not installed")
    print("Shader sources:", len(list(SHADERS.glob("*"))))
    print("SPIR-V artifacts:", len(list(VAULT.glob("*.spv"))))
    print("Experiment records:",
          sum(1 for _ in HISTORY.open()) if HISTORY.exists() else 0)
    if BEST.exists():
        print(json.dumps(json.loads(BEST.read_text()), indent=2))

def main():
    p = argparse.ArgumentParser()
    sub = p.add_subparsers(dest="command", required=True)

    sub.add_parser("compile")
    sub.add_parser("learn")
    sub.add_parser("status")

    r = sub.add_parser("record")
    r.add_argument("--shader", required=True)
    r.add_argument("--variant", required=True)
    r.add_argument("--fps", required=True, type=float)
    r.add_argument("--frame-ms", required=True, type=float)
    r.add_argument("--temperature", required=True, type=float)
    r.add_argument("--visual-score", type=float, default=50)
    r.add_argument("--stutters", type=int, default=0)
    r.add_argument("--notes", default="")

    args = p.parse_args()
    if args.command == "compile":
        print(json.dumps(compile_all(), indent=2))
    elif args.command == "record":
        record(args)
    elif args.command == "learn":
        print(json.dumps(learn(), indent=2))
    elif args.command == "status":
        status()

if __name__ == "__main__":
    main()
