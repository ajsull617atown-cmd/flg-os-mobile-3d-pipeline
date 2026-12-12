from fastapi import FastAPI
from pathlib import Path
import json, subprocess
try:
    import psutil
except:
    psutil = None

app = FastAPI(title="FLG-OS thermal-ai")

def get_temps():
    data = {"battery_c": None, "thermal_zones": []}
    try:
        p = subprocess.run(["termux-battery-status"], capture_output=True, text=True, timeout=2)
        if p.returncode == 0:
            data["battery_c"] = json.loads(p.stdout).get("temperature")
    except:
        pass
    for zone in Path("/sys/class/thermal").glob("thermal_zone*"):
        try:
            t = int((zone / "temp").read_text()) / 1000
            data["thermal_zones"].append({"zone": zone.name, "c": t})
        except:
            pass
    return data

@app.get("/")
def ok():
    return {"belt":"thermal_ai","status":"ONLINE"}

@app.get("/health")
def health():
    temps = get_temps()
    cpu = psutil.cpu_percent(0.2) if psutil else None
    throttling_risk = "high" if (temps["battery_c"] or 0) > 42 else "low"
    return {
        "belt":"thermal-ai",
        "status":"ONLINE",
        "process":"responding",
        "targetFps": 35,
        "routing": "thermal-first",
        "cpu_percent": cpu,
        **temps,
        "throttling_risk": throttling_risk,
        "fan_belt": "http://127.0.0.1:8005"
    }
