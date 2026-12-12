#!/usr/bin/env python3
"""FLG Build 8: live Android thermal sensor governor."""

import os
import sys
import json
import time
import signal
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
RUNTIME = ROOT / "runtime" / "thermal"

STATE_FILE = RUNTIME / "thermal-state.json"
PID_FILE = RUNTIME / "live-governor.pid"
LOG_FILE = RUNTIME / "live-governor.log"

sys.path.insert(0, str(ROOT))

STOP = False


def read_json(path):
    try:
        return json.loads(path.read_text())
    except (OSError, ValueError, TypeError):
        return {}


def read_sensors():
    results = []

    for zone in Path("/sys/class/thermal").glob("thermal_zone*"):
        try:
            kind = (zone / "type").read_text().strip()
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


def classify(temp, previous="unknown"):
    if temp is None:
        return "unknown"

    thresholds = {
        "normal": 40.0,
        "warm": 45.0,
        "hot": 50.0,
        "critical": float("inf"),
    }

    level = (
        "critical" if temp >= 50 else
        "hot" if temp >= 45 else
        "warm" if temp >= 40 else
        "normal"
    )

    # Hysteresis: avoid rapidly switching levels near boundaries.
    lower_limits = {
        "critical": 48.0,
        "hot": 43.0,
        "warm": 38.0,
    }

    if previous in lower_limits:
        if temp >= lower_limits[previous]:
            order = ["normal", "warm", "hot", "critical"]
            if order.index(level) < order.index(previous):
                level = previous

    return level


def update_once():
    RUNTIME.mkdir(parents=True, exist_ok=True)

    sensors = read_sensors()
    previous = read_json(STATE_FILE)

    if sensors:
        hottest = max(sensors, key=lambda x: x["celsius"])
        max_temp = hottest["celsius"]
        level = classify(
            max_temp,
            previous.get("thermal_level", "unknown")
        )
        source = "android_sysfs_thermal_zones"
    else:
        hottest = None
        max_temp = None
        level = "unknown"
        source = "no_readable_android_thermal_sensors"

    state = {
        "engine": "FLG-LIVE-THERMAL-GOVERNOR",
        "version": "8.0",
        "updated": time.time(),
        "thermal_level": level,
        "level": level,
        "status": level,
        "source": source,
        "reading": {
            "status": level,
            "thermal_level": level,
            "max_c": max_temp,
            "hottest_sensor": hottest,
            "sensor_count": len(sensors),
            "sensors": sensors,
        },
    }

    temp_file = STATE_FILE.with_suffix(".tmp")
    temp_file.write_text(json.dumps(state, indent=2))
    os.replace(temp_file, STATE_FILE)

    from kernel.flg_thermal import adaptive_controller

    result = adaptive_controller.update()

    return {
        "engine": "FLG-AUTONOMOUS-THERMAL-GOVERNOR",
        "thermal": state,
        "adaptive_policy": result["policy"],
    }


def watch(interval):
    global STOP

    def stop_handler(signum, frame):
        global STOP
        STOP = True

    signal.signal(signal.SIGTERM, stop_handler)
    signal.signal(signal.SIGINT, stop_handler)

    while not STOP:
        try:
            result = update_once()
            print(json.dumps(result), flush=True)
        except Exception as exc:
            print(json.dumps({
                "engine": "FLG-LIVE-THERMAL-GOVERNOR",
                "error": str(exc),
                "safe_action": "hold_new_work",
            }), flush=True)

        for _ in range(interval * 2):
            if STOP:
                break
            time.sleep(0.5)

    try:
        PID_FILE.unlink(missing_ok=True)
    except OSError:
        pass


def running_pid():
    try:
        pid = int(PID_FILE.read_text().strip())
        os.kill(pid, 0)
        return pid
    except (OSError, ValueError):
        PID_FILE.unlink(missing_ok=True)
        return None


def start():
    pid = running_pid()
    if pid:
        print(json.dumps({"running": True, "pid": pid}))
        return

    RUNTIME.mkdir(parents=True, exist_ok=True)

    log = open(LOG_FILE, "a")
    process = subprocess.Popen(
        [sys.executable, str(Path(__file__).resolve()), "watch"],
        cwd=str(ROOT),
        stdin=subprocess.DEVNULL,
        stdout=log,
        stderr=subprocess.STDOUT,
        start_new_session=True,
    )
    log.close()

    PID_FILE.write_text(str(process.pid))
    print(json.dumps({
        "started": True,
        "pid": process.pid,
        "log": str(LOG_FILE),
    }))


def stop():
    pid = running_pid()
    if not pid:
        print('{"running":false}')
        return

    os.kill(pid, signal.SIGTERM)
    print(json.dumps({"stop_requested": True, "pid": pid}))


def status():
    pid = running_pid()

    print(json.dumps({
        "running": bool(pid),
        "pid": pid,
        "thermal_state": read_json(STATE_FILE),
        "adaptive_policy": read_json(
            RUNTIME / "active-policy.json"
        ),
        "log": str(LOG_FILE),
    }, indent=2))


if __name__ == "__main__":
    command = sys.argv[1] if len(sys.argv) > 1 else "once"

    if command == "once":
        print(json.dumps(update_once(), indent=2))
    elif command == "start":
        start()
    elif command == "stop":
        stop()
    elif command == "status":
        status()
    elif command == "watch":
        watch(5)
    else:
        raise SystemExit("Use once, start, stop, or status")
