#!/usr/bin/env python3
"""Connect FLG thermal readings to the resource governor."""

import json
from pathlib import Path
from .resource_governor import governor

ROOT = Path.home() / "FLG-OS"
THERMAL_STATE = ROOT / "runtime/thermal/thermal-state.json"

def update():
    try:
        data = json.loads(THERMAL_STATE.read_text())
        level = data.get("reading", {}).get("status", "UNKNOWN").lower()
        if level not in {"normal", "warm", "hot", "critical"}:
            level = "unknown"
    except (OSError, ValueError, AttributeError):
        level = "unknown"

    governor.set_thermal(level)
    return governor.save()

if __name__ == "__main__":
    print(json.dumps(update(), indent=2))
