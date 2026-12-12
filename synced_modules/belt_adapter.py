#!/usr/bin/env python3
"""Shared FLG cooling policy interface for the nine belts."""

import json
import time
from pathlib import Path

ROOT = Path.home() / "FLG-OS"
POLICY_FILE = ROOT / "runtime/thermal/active-policy.json"
MAX_POLICY_AGE = 180

BELTS = (
    "ui_gateway",
    "thermal_ai",
    "self_learning",
    "background_builds",
    "vault",
    "fan_thermal",
    "ollama",
    "ipc_router",
    "telemetry",
)

SAFE_POLICY = {
    "thermal_level": "unknown",
    "background_workers": 0,
    "recommended_fps": 20,
    "pause_nonessential_jobs": True,
    "allow_new_gpu_work": False,
    "policy_valid": False,
    "reason": "missing, invalid, or stale policy",
}

def read_policy():
    try:
        data = json.loads(POLICY_FILE.read_text())
        updated = float(data.get("updated", 0))
        age = time.time() - updated

        if age < 0 or age > MAX_POLICY_AGE:
            return dict(SAFE_POLICY)

        level = str(data.get("thermal_level", "unknown")).lower()
        if level not in ("normal", "warm", "hot", "critical"):
            return dict(SAFE_POLICY)

        workers = max(0, min(3, int(data.get("background_workers", 0))))
        fps = max(10, min(60, int(data.get("recommended_fps", 20))))

        return {
            "thermal_level": level,
            "background_workers": workers,
            "recommended_fps": fps,
            "pause_nonessential_jobs": bool(
                data.get("pause_nonessential_jobs", True)
            ),
            "allow_new_gpu_work": bool(
                data.get("allow_new_gpu_work", False)
            ),
            "active_game": bool(data.get("active_game", False)),
            "active_screen": str(data.get("active_screen", "unknown")),
            "policy_valid": True,
            "policy_age_seconds": round(age, 1),
            "reason": "active FLG policy",
        }
    except (OSError, ValueError, TypeError):
        return dict(SAFE_POLICY)

def belt_policy(belt, requested_workers=1):
    if belt not in BELTS:
        raise ValueError("Unknown FLG belt: " + str(belt))

    policy = read_policy()
    requested = max(0, int(requested_workers))

    allowed = min(requested, policy["background_workers"])

    # Background builds, learning and model work pause during
    # restricted thermal states or active gaming.
    background_belts = {
        "self_learning",
        "background_builds",
        "ollama",
    }

    paused = (
        policy["pause_nonessential_jobs"]
        and belt in background_belts
    )

    if paused:
        allowed = 0

    return {
        "belt": belt,
        "allowed_workers": allowed,
        "requested_workers": requested,
        "pause_jobs": paused,
        "allow_gpu": policy["allow_new_gpu_work"],
        "thermal_level": policy["thermal_level"],
        "policy_valid": policy["policy_valid"],
        "reason": policy["reason"],
    }

def allow_gpu(belt):
    return belt_policy(belt)["allow_gpu"]

def allow_background_job(belt):
    result = belt_policy(belt)
    return result["policy_valid"] and not result["pause_jobs"]

def worker_limit(belt, requested_workers):
    return belt_policy(belt, requested_workers)["allowed_workers"]
