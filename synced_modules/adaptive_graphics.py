#!/usr/bin/env python3
import json, time, os, statistics
from pathlib import Path

ROOT = Path.home() / "FLG-OS"
RUNTIME = ROOT / "runtime/flg-vulkan"
HISTORY = RUNTIME / "game-frame-history.jsonl"
REPORT = RUNTIME / "reports/adaptive-graphics.json"

PROFILES = {
    "eco": {
        "target_fps": 30, "render_scale": 0.60,
        "particles": 128, "shadows": 0
    },
    "mobile": {
        "target_fps": 35, "render_scale": 0.75,
        "particles": 256, "shadows": 1
    },
    "balanced": {
        "target_fps": 45, "render_scale": 0.85,
        "particles": 512, "shadows": 2
    },
    "quality": {
        "target_fps": 60, "render_scale": 1.0,
        "particles": 1024, "shadows": 3
    }
}

def thermal_level():
    candidates = [
        ROOT / "runtime/thermal/thermal-state.json",
        ROOT / "runtime/thermal/multizone-state.json",
        ROOT / "runtime/flg-thermal/thermal-state.json"
    ]
    for p in candidates:
        if p.exists():
            try:
                data = json.loads(p.read_text())
                for key in ("max_temperature_c", "max_temp_c",
                            "temperature_c", "max_temperature"):
                    value = data.get(key)
                    if isinstance(value, (int, float)):
                        return float(value), str(p)
            except Exception:
                pass
    return None, None

def recent_samples(limit=120):
    if not HISTORY.exists():
        return []
    rows = []
    for line in HISTORY.read_text().splitlines()[-limit:]:
        try:
            x = json.loads(line)
            if x.get("frame_ms", 0) > 0:
                rows.append(x)
        except Exception:
            pass
    return rows

def choose_profile(samples, temp):
    # Conservative defaults if no measured data exists.
    if temp is None or temp >= 45:
        return "eco", "thermal-data-missing-or-hot"
    if temp >= 42:
        return "eco", "thermal-limit"
    if not samples:
        return "mobile", "no-frame-history"

    frame = statistics.mean(float(x["frame_ms"]) for x in samples)
    if frame > 42:
        return "eco", "frame-time-over-budget"
    if frame > 30:
        return "mobile", "frame-time-mobile-range"
    if frame > 22:
        return "balanced", "frame-time-balanced-range"
    return "quality", "frame-time-quality-range"

def main():
    samples = recent_samples()
    temp, source = thermal_level()
    name, reason = choose_profile(samples, temp)
    result = {
        "created": time.time(),
        "profile": name,
        "settings": PROFILES[name],
        "reason": reason,
        "thermal_temperature_c": temp,
        "thermal_source": source,
        "frame_samples": len(samples),
        "mean_frame_ms": (
            round(statistics.mean(float(x["frame_ms"]) for x in samples), 3)
            if samples else None
        ),
        "mode": "recommendation-only"
    }
    REPORT.parent.mkdir(parents=True, exist_ok=True)
    REPORT.write_text(json.dumps(result, indent=2))
    print(json.dumps(result, indent=2))

if __name__ == "__main__":
    main()
