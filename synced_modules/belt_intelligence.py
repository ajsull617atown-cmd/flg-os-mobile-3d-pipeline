#!/usr/bin/env python3
"""FLG Build 10: global belt intelligence and thermal admission."""

import json
import os
import sqlite3
import time
import uuid
from pathlib import Path
from contextlib import contextmanager

ROOT = Path.home() / "FLG-OS"
RUNTIME = ROOT / "runtime" / "thermal"
DB = RUNTIME / "belt-intelligence.sqlite3"
POLICY = RUNTIME / "active-policy.json"
THERMAL = RUNTIME / "thermal-state.json"

BELTS = {
    "ui_gateway": "interactive",
    "thermal_ai": "critical",
    "self_learning": "background",
    "background_builds": "background",
    "vault": "storage",
    "fan_thermal": "critical",
    "ollama": "compute",
    "ipc_router": "critical",
    "telemetry": "monitoring",
}

PRIORITY = {
    "critical": 100,
    "interactive": 90,
    "monitoring": 75,
    "storage": 60,
    "compute": 40,
    "background": 20,
}


def read_json(path):
    try:
        data = json.loads(path.read_text())
        return data if isinstance(data, dict) else {}
    except (OSError, ValueError, TypeError):
        return {}


@contextmanager
def connection():
    RUNTIME.mkdir(parents=True, exist_ok=True)
    db = sqlite3.connect(DB, timeout=10)
    db.row_factory = sqlite3.Row
    try:
        db.execute("PRAGMA journal_mode=WAL")
        db.execute("PRAGMA busy_timeout=10000")
        yield db
        db.commit()
    finally:
        db.close()


def initialize():
    with connection() as db:
        db.execute("""
            CREATE TABLE IF NOT EXISTS belt_activity (
                activity_id TEXT PRIMARY KEY,
                belt TEXT NOT NULL,
                workload TEXT NOT NULL,
                state TEXT NOT NULL,
                started REAL NOT NULL,
                heartbeat REAL NOT NULL,
                lease_seconds INTEGER NOT NULL,
                metadata TEXT NOT NULL DEFAULT '{}'
            )
        """)
        db.execute("""
            CREATE INDEX IF NOT EXISTS idx_belt_activity_state
            ON belt_activity(state, heartbeat)
        """)
        db.execute("""
            CREATE TABLE IF NOT EXISTS belt_events (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                timestamp REAL NOT NULL,
                belt TEXT NOT NULL,
                event TEXT NOT NULL,
                detail TEXT NOT NULL
            )
        """)


def policy_snapshot():
    policy = read_json(POLICY)
    thermal = read_json(THERMAL)

    updated = policy.get("updated")
    try:
        age = time.time() - float(updated)
    except (TypeError, ValueError):
        age = float("inf")

    level = str(
        policy.get("thermal_level")
        or thermal.get("thermal_level")
        or "unknown"
    ).lower()

    valid = (
        level in ("normal", "warm", "hot", "critical")
        and 0 <= age <= 90
    )

    workers = policy.get("background_workers")
    if not isinstance(workers, int) or workers < 0:
        valid = False
        workers = 0

    return {
        "valid": valid,
        "thermal_level": level if valid else "unknown",
        "worker_budget": workers if valid else 0,
        "pause_background": (
            bool(policy.get("pause_nonessential_jobs", True))
            if valid else True
        ),
        "gpu_allowed": (
            bool(policy.get("allow_new_gpu_work", False))
            if valid else False
        ),
        "age_seconds": round(age, 2) if age != float("inf") else None,
    }


def decision(belt, workload=None):
    if belt not in BELTS:
        return {"allowed": False, "reason": "unknown_belt"}

    category = workload or BELTS[belt]
    if category not in PRIORITY:
        return {"allowed": False, "reason": "unknown_workload"}

    policy = policy_snapshot()

    if not policy["valid"]:
        return {
            "allowed": False,
            "reason": "missing_stale_or_invalid_policy",
            "belt": belt,
            "workload": category,
        }

    level = policy["thermal_level"]

    if level == "critical":
        allowed = category == "critical"
    elif level == "hot":
        allowed = category in ("critical", "interactive", "monitoring")
    elif level == "warm":
        allowed = category != "background" or not policy["pause_background"]
    else:
        allowed = True

    if category == "background" and policy["pause_background"]:
        allowed = False

    if category == "compute" and not policy["gpu_allowed"]:
        # CPU compute may be possible, but this conservative adapter
        # does not authorize new unverified GPU work.
        allowed = False

    if category == "critical":
        # This is an admission recommendation, not a command to
        # override Android or Samsung system thermal management.
        allowed = True

    return {
        "allowed": allowed,
        "reason": "policy_admits_work" if allowed else "thermal_policy_hold",
        "belt": belt,
        "workload": category,
        "priority": PRIORITY[category],
        "thermal_level": level,
        "worker_budget": policy["worker_budget"],
        "gpu_allowed": policy["gpu_allowed"],
    }


def event(db, belt, name, detail):
    db.execute(
        "INSERT INTO belt_events(timestamp,belt,event,detail) "
        "VALUES(?,?,?,?)",
        (time.time(), belt, name, json.dumps(detail)),
    )


def start(belt, workload=None, lease_seconds=60, metadata=None):
    initialize()

    if belt not in BELTS:
        return {"started": False, "reason": "unknown_belt"}

    category = workload or BELTS[belt]
    gate = decision(belt, category)

    if not gate["allowed"]:
        return {"started": False, "decision": gate}

    lease_seconds = max(15, min(300, int(lease_seconds)))
    now = time.time()
    activity_id = uuid.uuid4().hex

    with connection() as db:
        active = db.execute(
            "SELECT COUNT(*) FROM belt_activity WHERE state='active'"
        ).fetchone()[0]

        budget = gate["worker_budget"]
        if budget <= 0 or active >= budget:
            return {
                "started": False,
                "reason": "global_budget_reached",
                "active": active,
                "budget": budget,
            }

        db.execute(
            """INSERT INTO belt_activity
            (activity_id,belt,workload,state,started,heartbeat,
             lease_seconds,metadata)
            VALUES(?,?,?,'active',?,?,?,?)""",
            (
                activity_id, belt, category, now, now,
                lease_seconds, json.dumps(metadata or {}),
            ),
        )
        event(db, belt, "started", {"activity_id": activity_id})

    return {
        "started": True,
        "activity_id": activity_id,
        "belt": belt,
        "workload": category,
        "lease_seconds": lease_seconds,
    }


def heartbeat(activity_id):
    initialize()
    now = time.time()

    with connection() as db:
        result = db.execute(
            """UPDATE belt_activity SET heartbeat=?
            WHERE activity_id=? AND state='active'""",
            (now, activity_id),
        )
        return {"renewed": result.rowcount == 1}


def finish(activity_id):
    initialize()

    with connection() as db:
        row = db.execute(
            "SELECT belt FROM belt_activity WHERE activity_id=?",
            (activity_id,),
        ).fetchone()

        if not row:
            return {"finished": False, "reason": "unknown_activity"}

        db.execute(
            "UPDATE belt_activity SET state='finished' "
            "WHERE activity_id=?",
            (activity_id,),
        )
        event(db, row["belt"], "finished", {
            "activity_id": activity_id
        })

    return {"finished": True, "activity_id": activity_id}


def snapshot():
    initialize()
    policy = policy_snapshot()
    now = time.time()

    with connection() as db:
        # Expire abandoned leases. No process is killed.
        expired = db.execute(
            """UPDATE belt_activity SET state='expired'
            WHERE state='active'
            AND heartbeat + lease_seconds < ?""",
            (now,),
        ).rowcount

        rows = db.execute(
            """SELECT belt,workload,state,COUNT(*) AS count
            FROM belt_activity
            GROUP BY belt,workload,state"""
        ).fetchall()

        active = db.execute(
            """SELECT activity_id,belt,workload,heartbeat,lease_seconds
            FROM belt_activity WHERE state='active'"""
        ).fetchall()

    belt_report = {}
    for belt, category in BELTS.items():
        belt_report[belt] = decision(belt, category)

    return {
        "engine": "FLG-GLOBAL-BELT-INTELLIGENCE",
        "version": "10.0",
        "updated": now,
        "policy": policy,
        "belts": belt_report,
        "active_count": len(active),
        "expired_leases": expired,
        "active": [dict(row) for row in active],
        "activity_totals": [dict(row) for row in rows],
        "note": "Admission adapter; existing belt services must call it to enforce decisions.",
    }


initialize()
