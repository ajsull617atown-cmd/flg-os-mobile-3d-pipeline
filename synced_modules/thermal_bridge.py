import json
import re
import time
from pathlib import Path

HOME = Path.home()
ROOT = HOME / "FLG-OS"
OUT = ROOT / "runtime/flg-vulkan/thermal-state.json"

SEARCH_ROOTS = [
    ROOT / "runtime",
    ROOT / "data",
    HOME / ".factoryline-best",
    Path("/sys/class/thermal"),
]

KEYS = (
    "temperature", "temp_c", "thermal_temperature",
    "cpu_temp", "gpu_temp", "skin_temp"
)

def normalize(value):
    try:
        n = float(value)
    except (TypeError, ValueError):
        return None

    # Linux thermal sysfs commonly reports millidegrees Celsius.
    if n > 1000:
        n /= 1000.0

    if -20 <= n <= 150:
        return round(n, 2)
    return None

def extract(obj, source, found):
    if isinstance(obj, dict):
        for key, value in obj.items():
            key_l = str(key).lower()
            if any(k in key_l for k in KEYS):
                if isinstance(value, (int, float, str)):
                    temp = normalize(value)
                    if temp is not None:
                        found.append({
                            "temperature_c": temp,
                            "source": str(source),
                            "field": str(key)
                        })
            extract(value, source, found)

    elif isinstance(obj, list):
        for item in obj[:100]:
            extract(item, source, found)

def read_file(path, found):
    try:
        if path.is_dir():
            return

        if path.name.startswith("thermal_zone") and path.name.endswith("/temp"):
            value = normalize(path.read_text().strip())
            if value is not None:
                found.append({
                    "temperature_c": value,
                    "source": str(path),
                    "field": "sysfs_temp"
                })
            return

        if path.suffix.lower() not in (".json", ".jsonl"):
            return

        raw = path.read_text(errors="ignore")[:2_000_000]
        try:
            data = json.loads(raw)
            extract(data, path, found)
        except Exception:
            for line in raw.splitlines()[-100:]:
                try:
                    extract(json.loads(line), path, found)
                except Exception:
                    pass
    except (OSError, PermissionError):
        pass

def main():
    found = []

    # Read Android/Linux thermal-zone sensors.
    thermal = Path("/sys/class/thermal")
    if thermal.exists():
        for p in thermal.glob("thermal_zone*/temp"):
            read_file(p, found)

    # Search existing FLG telemetry without modifying its services.
    for base in SEARCH_ROOTS:
        if not base.exists() or base == thermal:
            continue
        try:
            files = list(base.rglob("*.json"))[-500:]
            files += list(base.rglob("*.jsonl"))[-200:]
            for p in files:
                read_file(p, found)
        except (OSError, PermissionError):
            pass

    # Prefer the hottest observed sensor as a conservative thermal guard.
    temperatures = [x["temperature_c"] for x in found]
    selected = max(temperatures) if temperatures else None
    selected_source = None

    if selected is not None:
        selected_source = next(
            (x["source"] for x in found
             if x["temperature_c"] == selected),
            None
        )

    result = {
        "created": time.time(),
        "temperature_c": selected,
        "source": selected_source,
        "sensor_count": len(found),
        "sensors": found,
        "status": "available" if selected is not None else "missing"
    }

    OUT.parent.mkdir(parents=True, exist_ok=True)
    OUT.write_text(json.dumps(result, indent=2))
    print(json.dumps(result, indent=2))

if __name__ == "__main__":
    main()
