#!/usr/bin/env python3
"""FLG Software Fans Cooling — adaptive resource governor."""

import json
import os
import time
import threading
from pathlib import Path

ROOT = Path.home() / "FLG-OS"
STATE = ROOT / "runtime/thermal/governor.json"

class ResourceGovernor:
    def __init__(self):
        self.lock = threading.RLock()
        self.active_screen = "unknown"
        self.active_game = False
        self.thermal = "unknown"
        self.services = {}
        self.last_activity = time.monotonic()

    def register(self, name, stop_callback=None):
        with self.lock:
            self.services[name] = {
                "active": True,
                "last_used": time.monotonic(),
                "stop_callback": stop_callback,
            }

    def touch(self, name):
        with self.lock:
            if name in self.services:
                self.services[name]["active"] = True
                self.services[name]["last_used"] = time.monotonic()
            self.last_activity = time.monotonic()

    def set_foreground(self, screen, game=False):
        with self.lock:
            self.active_screen = str(screen)
            self.active_game = bool(game)
            self.last_activity = time.monotonic()
            if screen in self.services:
                self.touch(screen)

    def set_thermal(self, level):
        allowed = {"normal", "warm", "hot", "critical", "unknown"}
        with self.lock:
            self.thermal = level if level in allowed else "unknown"

    def policy(self):
        with self.lock:
            levels = {
                "normal":   (4, True, 35),
                "warm":     (2, True, 30),
                "hot":      (1, False, 20),
                "critical": (0, False, 15),
                "unknown":  (0, False, 20),
            }
            workers, gpu, fps = levels[self.thermal]

            if self.active_game:
                workers = min(workers, 1)
                gpu = gpu and self.thermal == "normal"

            return {
                "active_screen": self.active_screen,
                "active_game": self.active_game,
                "thermal_level": self.thermal,
                "background_workers": workers,
                "allow_new_gpu_work": gpu,
                "recommended_fps": fps,
                "pause_nonessential_jobs": (
                    self.active_game or self.thermal in
                    {"hot", "critical", "unknown"}
                ),
            }

    def release_idle(self, idle_seconds=90):
        now = time.monotonic()
        released = []

        with self.lock:
            for name, item in list(self.services.items()):
                if name == self.active_screen:
                    continue
                if not item["active"]:
                    continue
                if now - item["last_used"] < idle_seconds:
                    continue

                callback = item["stop_callback"]
                if callback:
                    try:
                        callback()
                    except Exception:
                        continue

                item["active"] = False
                released.append(name)

        return released

    def snapshot(self):
        with self.lock:
            return {
                "engine": "FLG-SOFTWARE-FANS-COOLING",
                "version": "1.0",
                "timestamp": time.time(),
                "policy": self.policy(),
                "services": {
                    name: {
                        "active": item["active"],
                        "last_used": item["last_used"],
                    }
                    for name, item in self.services.items()
                },
            }

    def save(self):
        STATE.parent.mkdir(parents=True, exist_ok=True)
        data = self.snapshot()
        temp = STATE.with_suffix(".tmp")
        temp.write_text(json.dumps(data, indent=2))
        os.replace(temp, STATE)
        return data

governor = ResourceGovernor()

if __name__ == "__main__":
    print(json.dumps(governor.save(), indent=2))
