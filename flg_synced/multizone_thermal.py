#!/usr/bin/env python3
"""FLG Build 9: multi-zone thermal intelligence."""

import json
import os
import time
from pathlib import Path

ROOT = Path.home() / "FLG-OS"
RUNTIME = ROOT / "runtime" / "thermal"
STATE_FILE = RUNTIME / "thermal-state.json"
HISTORY_FILE = RUNTIME / "thermal-history.json"

# FLG workload policy thresholds in Celsius.
# These are not OEM thermal shutdown limits.
THRESHOLDS = {
    "cpu":     (55.0, 65.0, 75.0),
    "gpu":     (50.0, 60.0, 70.0),
    "battery": (40.0, 43.0, 46.0),
    "skin":    (38.0, 42.0, 45.0),
    "modem":   (55.0, 65.0, 75.0),
    "npu":     (55.0, 65.0, 75.0),
    "video":   (55.0, 65.0, 75.0),
}

LEVELS = ("normal", "warm", "hot", "critical")


def read_json(path, default):
    try:
        return json.loads(path.read_text())
    except (OSError, ValueError, TypeError):
        return default


def atomic_write(path, data):
    path.parent.mkdir(parents=True, exist_ok=True)
    temp = path.with_suffix(path.suffix + ".tmp")
    temp.write_text(json.dumps(data, indent=2))
    os.replace(temp, path)


def read_sensors():
    results = []

    for zone in Path("/sys/class/thermal").glob("thermal_zone*"):
        try:
            kind = (zone / "type").read_text().strip().lower()
            raw = int((zone / "temp").read_text().strip())
            temp = raw / 1000.0 if abs(raw) >= 1000 else float(raw)

            if not 0 < temp < 120:
                continue

            results.append({
                "zone": zone.name,
                "type": kind,
                "celsius": round(temp, 2),
            })
        except (OSError, ValueError, TypeError):
            continue

    return results


def identify_domain(kind):
    if "battery" in kind or "batt" in kind:
        return "battery"
    if "skin" in kind or "surface" in kind or "case" in kind:
        return "skin"
    if "gpuss" in kind or "gpu" in kind or "adreno" in kind:
        return "gpu"
    if "cpuss" in kind or "cpu" in kind or kind.startswith("apc"):
        return "cpu"
    if "modem" in kind:
        return "modem"
    if "npu" in kind:
        return "npu"
    if "video" in kind:
        return "video"
    return None


def classify(temp, domain, previous="normal"):
    warm, hot, critical = THRESHOLDS[domain]

    if temp >= critical:
        level = "critical"
    elif temp >= hot:
        level = "hot"
    elif temp >= warm:
        level = "warm"
    else:
        level = "normal"

    # Two-degree hysteresis when cooling down.
    if previous in LEVELS:
        previous_index = LEVELS.index(previous)
        if previous_index > 0:
            previous_threshold = THRESHOLDS[domain][previous_index - 1]
            if temp >= previous_threshold - 2.0:
                level = max(
                    (level, previous),
                    key=LEVELS.index
                )

    return level


def trend_for(domain, current, history):
    samples = [
        item for item in history
        if domain in item.get("domains", {})
    ]

    if len(samples) < 2:
        return {
            "celsius_per_minute": None,
            "projected_5min_c": None,
            "direction": "insufficient_history",
        }

    latest = samples[-1]
    earlier = None

    for item in reversed(samples[:-1]):
        elapsed = latest["timestamp"] - item["timestamp"]
        if elapsed >= 60:
            earlier = item
            break

    if earlier is None:
        return {
            "celsius_per_minute": None,
            "projected_5min_c": None,
            "direction": "collecting_history",
        }

    elapsed_minutes = (
        latest["timestamp"] - earlier["timestamp"]
    ) / 60.0

    old_temp = earlier["domains"][domain]
    slope = (current - old_temp) / elapsed_minutes
    projected = current + slope * 5.0

    direction = (
        "rising" if slope > 0.15 else
        "falling" if slope < -0.15 else
        "stable"
    )

    return {
        "celsius_per_minute": round(slope, 3),
        "projected_5min_c": round(projected, 2),
        "direction": direction,
    }


def update():
    RUNTIME.mkdir(parents=True, exist_ok=True)

    sensors = read_sensors()
    old_state = read_json(STATE_FILE, {})
    history = read_json(HISTORY_FILE, [])

    if not isinstance(history, list):
        history = []

    grouped = {}

    for sensor in sensors:
        domain = identify_domain(sensor["type"])
        if domain:
            grouped.setdefault(domain, []).append(sensor)

    previous_domains = old_state.get("domains", {})
    domains = {}

    for domain, readings in grouped.items():
        hottest = max(readings, key=lambda item: item["celsius"])
        current = hottest["celsius"]

        previous_level = previous_domains.get(
            domain, {}
        ).get("level", "normal")

        current_level = classify(
            current, domain, previous_level
        )

        domains[domain] = {
            "temperature_c": current,
            "level": current_level,
            "hottest_sensor": hottest["type"],
            "sensor_count": len(readings),
            "trend": {},
        }

    now = time.time()

    history_entry = {
        "timestamp": now,
        "domains": {
            name: item["temperature_c"]
            for name, item in domains.items()
        },
    }

    history.append(history_entry)
    history = history[-720:]

    for domain, item in domains.items():
        trend = trend_for(
            domain, item["temperature_c"], history
        )
        item["trend"] = trend

        projected = trend["projected_5min_c"]
        if projected is not None and projected > item["temperature_c"]:
            predicted_level = classify(
                projected, domain, item["level"]
            )
            item["predicted_level"] = predicted_level
        else:
            item["predicted_level"] = item["level"]

    if not domains:
        overall = "unknown"
    else:
        overall = max(
            (
                item["predicted_level"]
                for item in domains.values()
            ),
            key=lambda level: (
                LEVELS.index(level)
                if level in LEVELS else -1
            ),
        )

    hottest_domains = sorted(
        [
            {
                "domain": name,
                "temperature_c": item["temperature_c"],
                "level": item["level"],
                "sensor": item["hottest_sensor"],
            }
            for name, item in domains.items()
        ],
        key=lambda item: item["temperature_c"],
        reverse=True,
    )

    state = {
        "engine": "FLG-MULTI-ZONE-THERMAL",
        "version": "9.0",
        "updated": now,
        "thermal_level": overall,
        "level": overall,
        "status": overall,
        "source": "android_sysfs_multi_zone",
        "sensor_count": len(sensors),
        "domains": domains,
        "hottest_domains": hottest_domains,
        "reading": {
            "status": overall,
            "thermal_level": overall,
            "sensor_count": len(sensors),
            "max_c": (
                hottest_domains[0]["temperature_c"]
                if hottest_domains else None
            ),
        },
    }

    atomic_write(STATE_FILE, state)
    atomic_write(HISTORY_FILE, history)

    # Feed the existing adaptive controller.
    import sys
    sys.path.insert(0, str(ROOT))

    from kernel.flg_thermal import adaptive_controller
    result = adaptive_controller.update()

    return {
        "engine": "FLG-BUILD-9-MULTI-ZONE",
        "thermal_level": overall,
        "sensor_count": len(sensors),
        "domains": domains,
        "hottest_domains": hottest_domains[:8],
        "adaptive_policy": result["policy"],
        "history_samples": len(history),
    }
