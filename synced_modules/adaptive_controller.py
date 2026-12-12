#!/usr/bin/env python3
"""FLG persistent adaptive thermal and workload controller."""

import json
import os
import time
import threading
from pathlib import Path

ROOT = Path.home() / "FLG-OS"
RUNTIME = ROOT / "runtime" / "thermal"
STATE_FILE = RUNTIME / "controller-state.json"
POLICY_FILE = RUNTIME / "active-policy.json"
THERMAL_FILE = RUNTIME / "thermal-state.json"
LOCK = threading.RLock()

LEVELS = ("unknown", "normal", "warm", "hot", "critical")

POLICIES = {
    "normal":   {"workers": 3, "fps": 35, "pause_jobs": False},
    "warm":     {"workers": 2, "fps": 30, "pause_jobs": False},
    "hot":      {"workers": 1, "fps": 20, "pause_jobs": True},
    "critical": {"workers": 0, "fps": 15, "pause_jobs": True},
    "unknown":  {"workers": 0, "fps": 20, "pause_jobs": True},
}

def read_json(path, default=None):
    try:
        return json.loads(path.read_text())
    except (OSError, ValueError, TypeError):
        return default if default is not None else {}

def write_json(path, data):
    path.parent.mkdir(parents=True, exist_ok=True)
    temp = path.with_suffix(path.suffix + ".tmp")
    temp.write_text(json.dumps(data, indent=2))
    os.replace(temp, path)

def initial_state():
    return {
        "engine": "FLG-ADAPTIVE-COOLING",
        "version": "3.0",
        "screen": "unknown",
        "game_active": False,
        "thermal": "unknown",
        "thermal_source": "unavailable",
        "last_update": time.time(),
        "gpu_execution_verified": False,
    }

def load_state():
    state = read_json(STATE_FILE, initial_state())
    defaults = initial_state()
    for key, value in defaults.items():
        state.setdefault(key, value)
    return state

def normalize_level(value):
    value = str(value or "").lower().strip()
    aliases = {
        "cool": "normal",
        "safe": "normal",
        "moderate": "warm",
        "restricted": "hot",
        "severe": "critical",
        "emergency": "critical",
    }
    value = aliases.get(value, value)
    return value if value in LEVELS else "unknown"

def read_thermal_level():
    data = read_json(THERMAL_FILE, {})
    candidates = [
        data.get("thermal_level"),
        data.get("level"),
        data.get("status"),
        data.get("reading", {}).get("status")
            if isinstance(data.get("reading"), dict) else None,
        data.get("reading", {}).get("thermal_level")
            if isinstance(data.get("reading"), dict) else None,
    ]

    for value in candidates:
        level = normalize_level(value)
        if level != "unknown":
            return level, str(value)

    return "unknown", "no recognized thermal reading"

def build_policy(state):
    thermal = normalize_level(state.get("thermal"))
    limits = dict(POLICIES[thermal])

    game = bool(state.get("game_active"))
    if game:
        limits["workers"] = min(limits["workers"], 1)
        limits["pause_jobs"] = True

    # GPU work remains disabled until execution is independently verified.
    gpu_allowed = (
        thermal == "normal"
        and bool(state.get("gpu_execution_verified"))
    )

    return {
        "engine": "FLG-ADAPTIVE-COOLING",
        "updated": time.time(),
        "active_screen": state.get("screen", "unknown"),
        "active_game": game,
        "thermal_level": thermal,
        "background_workers": limits["workers"],
        "recommended_fps": limits["fps"],
        "pause_nonessential_jobs": limits["pause_jobs"],
        "allow_new_gpu_work": gpu_allowed,
        "gpu_verification_required": not state.get(
            "gpu_execution_verified"
        ),
        "policy_source": state.get("thermal_source"),
    }

def update():
    with LOCK:
        state = load_state()

        level, source = read_thermal_level()
        state["thermal"] = level
        state["thermal_source"] = source
        state["last_update"] = time.time()

        policy = build_policy(state)
        write_json(STATE_FILE, state)
        write_json(POLICY_FILE, policy)

        return {"state": state, "policy": policy}

def change_session(screen=None, game=None):
    with LOCK:
        state = load_state()

        if screen is not None:
            state["screen"] = screen

        if game is not None:
            state["game_active"] = bool(game)

        state["last_update"] = time.time()
        write_json(STATE_FILE, state)

    return update()

def set_thermal(level):
    level = normalize_level(level)
    if level == "unknown":
        raise ValueError("Use normal, warm, hot, or critical")

    with LOCK:
        state = load_state()
        state["thermal"] = level
        state["thermal_source"] = "manual override"
        state["last_update"] = time.time()
        write_json(STATE_FILE, state)

        policy = build_policy(state)
        write_json(POLICY_FILE, policy)

    return {"state": state, "policy": policy}

def status():
    state = load_state()
    policy = read_json(POLICY_FILE, build_policy(state))
    return {"state": state, "policy": policy}
