import json
import statistics
import sys
import time
from pathlib import Path

ROOT = Path.home() / "FLG-OS"
OUT = ROOT / "runtime/flg-vulkan/graphics-benchmarks.jsonl"

def main():
    if len(sys.argv) < 3:
        print("Usage: graphics_benchmark.py VARIANT FRAME_MS [TEMPERATURE_C]")
        raise SystemExit(2)

    variant = sys.argv[1]
    frame_ms = float(sys.argv[2])
    temperature = float(sys.argv[3]) if len(sys.argv) > 3 else None

    if frame_ms <= 0 or frame_ms > 1000:
        raise SystemExit("Frame time must be between 0 and 1000 ms.")

    record = {
        "timestamp": time.time(),
        "variant": variant,
        "frame_ms": frame_ms,
        "temperature_c": temperature,
        "fps_estimate": round(1000 / frame_ms, 2)
    }

    OUT.parent.mkdir(parents=True, exist_ok=True)
    with OUT.open("a") as f:
        f.write(json.dumps(record) + "\n")

    rows = []
    for line in OUT.read_text().splitlines()[-5000:]:
        try:
            rows.append(json.loads(line))
        except Exception:
            pass

    selected = [r for r in rows if r.get("variant") == variant]
    times = [r["frame_ms"] for r in selected]

    print(json.dumps({
        "recorded": record,
        "variant_samples": len(times),
        "mean_frame_ms": round(statistics.mean(times), 3),
        "best_frame_ms": round(min(times), 3),
        "estimated_mean_fps": round(1000 / statistics.mean(times), 2)
    }, indent=2))

if __name__ == "__main__":
    main()
