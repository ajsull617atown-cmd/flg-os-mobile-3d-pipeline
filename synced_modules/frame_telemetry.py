#!/usr/bin/env python3
import json, time, statistics, os
from pathlib import Path

ROOT = Path.home() / "FLG-OS"
RUNTIME = ROOT / "runtime/flg-vulkan"
HISTORY = RUNTIME / "game-frame-history.jsonl"
REPORT = RUNTIME / "reports/frame-telemetry.json"

def record(frame_ms, temperature=None, variant="mobile",
           visual_score=50, stutters=0):
    if not 0 < frame_ms < 10000:
        raise ValueError("Invalid frame time")
    if temperature is not None and not 0 <= temperature <= 120:
        raise ValueError("Invalid temperature")

    row = {
        "time": time.time(),
        "frame_ms": float(frame_ms),
        "fps": 1000.0 / float(frame_ms),
        "temperature": temperature,
        "variant": variant,
        "visual_score": max(0, min(100, float(visual_score))),
        "stutters": max(0, int(stutters))
    }
    HISTORY.parent.mkdir(parents=True, exist_ok=True)
    with HISTORY.open("a") as f:
        f.write(json.dumps(row) + "\n")
    return row

def summarize():
    rows = []
    if HISTORY.exists():
        for line in HISTORY.read_text().splitlines()[-1000:]:
            try:
                rows.append(json.loads(line))
            except Exception:
                pass

    frames = [float(x["frame_ms"]) for x in rows if x.get("frame_ms")]
    frames.sort()
    result = {
        "created": time.time(),
        "samples": len(frames),
        "mean_frame_ms": statistics.mean(frames) if frames else None,
        "median_frame_ms": statistics.median(frames) if frames else None,
        "p95_frame_ms": (
            frames[min(len(frames)-1, int(len(frames)*0.95))]
            if frames else None
        ),
        "mean_fps": (
            statistics.mean(1000.0/x for x in frames) if frames else None
        ),
        "stutters": sum(int(x.get("stutters", 0)) for x in rows)
    }
    REPORT.parent.mkdir(parents=True, exist_ok=True)
    REPORT.write_text(json.dumps(result, indent=2))
    print(json.dumps(result, indent=2))

if __name__ == "__main__":
    import argparse
    p = argparse.ArgumentParser()
    sub = p.add_subparsers(dest="cmd", required=True)
    r = sub.add_parser("record")
    r.add_argument("--frame-ms", type=float, required=True)
    r.add_argument("--temperature", type=float)
    r.add_argument("--variant", default="mobile")
    r.add_argument("--visual-score", type=float, default=50)
    r.add_argument("--stutters", type=int, default=0)
    sub.add_parser("summary")
    a = p.parse_args()
    if a.cmd == "record":
        print(json.dumps(record(
            a.frame_ms, a.temperature, a.variant,
            a.visual_score, a.stutters
        ), indent=2))
    else:
        summarize()
