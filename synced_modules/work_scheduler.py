#!/usr/bin/env python3
"""FLG global, cross-process workload scheduler."""

import json
import os
import sqlite3
import time
import uuid
from pathlib import Path
from contextlib import contextmanager

ROOT = Path.home() / "FLG-OS"
RUNTIME = ROOT / "runtime" / "thermal"
DB_FILE = RUNTIME / "workloads.sqlite3"
POLICY_FILE = RUNTIME / "active-policy.json"

BELTS = {
    "ui_gateway", "thermal_ai", "self_learning",
    "background_builds", "vault", "fan_thermal",
    "ollama", "ipc_router", "telemetry",
}

BACKGROUND = {
    "self_learning", "background_builds", "ollama"
}

ESSENTIAL = {
    "ui_gateway", "thermal_ai", "fan_thermal",
    "ipc_router", "telemetry", "vault"
}

MAX_LEASE_SECONDS = 3600
MAX_WORKERS_PER_REQUEST = 3
POLICY_MAX_AGE = 180

def connect():
    RUNTIME.mkdir(parents=True, exist_ok=True)
    db = sqlite3.connect(DB_FILE, timeout=10, isolation_level=None)
    db.row_factory = sqlite3.Row
    db.execute("PRAGMA busy_timeout=10000")
    db.execute("PRAGMA journal_mode=WAL")
    db.execute("""
        CREATE TABLE IF NOT EXISTS leases (
            token TEXT PRIMARY KEY,
            belt TEXT NOT NULL,
            owner TEXT NOT NULL,
            pid INTEGER NOT NULL,
            workers INTEGER NOT NULL,
            priority INTEGER NOT NULL,
            created REAL NOT NULL,
            expires REAL NOT NULL
        )
    """)
    db.execute("""
        CREATE INDEX IF NOT EXISTS leases_expiry
        ON leases(expires)
    """)
    return db

@contextmanager
def transaction():
    db = connect()
    try:
        db.execute("BEGIN IMMEDIATE")
        yield db
        db.execute("COMMIT")
    except Exception:
        db.execute("ROLLBACK")
        raise
    finally:
        db.close()

def current_policy():
    try:
        data = json.loads(POLICY_FILE.read_text())
        age = time.time() - float(data["updated"])
        level = str(data["thermal_level"]).lower()
        workers = int(data["background_workers"])

        if age < 0 or age > POLICY_MAX_AGE:
            raise ValueError("policy expired")
        if level not in ("normal", "warm", "hot", "critical"):
            raise ValueError("invalid thermal level")

        workers = max(0, min(3, workers))
        if level in ("hot", "critical"):
            workers = min(workers, 1 if level == "hot" else 0)

        return {
            "valid": True,
            "thermal": level,
            "worker_budget": workers,
            "game_active": bool(data.get("active_game", False)),
            "pause_background": bool(
                data.get("pause_nonessential_jobs", True)
            ),
            "age_seconds": round(age, 1),
        }
    except (OSError, ValueError, KeyError, TypeError):
        return {
            "valid": False,
            "thermal": "unknown",
            "worker_budget": 0,
            "game_active": False,
            "pause_background": True,
            "age_seconds": None,
        }

def cleanup(db, now):
    db.execute("DELETE FROM leases WHERE expires <= ?", (now,))

def acquire(belt, workers=1, ttl=120, owner=None):
    if belt not in BELTS:
        raise ValueError("Unknown FLG belt")
    workers = int(workers)
    ttl = int(ttl)

    if workers < 1 or workers > MAX_WORKERS_PER_REQUEST:
        raise ValueError("Workers must be between 1 and 3")
    if ttl < 5 or ttl > MAX_LEASE_SECONDS:
        raise ValueError("Lease duration must be 5–3600 seconds")

    policy = current_policy()
    if not policy["valid"]:
        return {
            "granted": False,
            "reason": "No fresh valid thermal policy",
            "policy": policy,
        }

    if belt in BACKGROUND and policy["pause_background"]:
        return {
            "granted": False,
            "reason": "Background work paused by thermal policy",
            "policy": policy,
        }

    if policy["game_active"] and belt in BACKGROUND:
        return {
            "granted": False,
            "reason": "Background work paused during active game",
            "policy": policy,
        }

    now = time.time()
    token = uuid.uuid4().hex
    owner = owner or f"{belt}:{os.getpid()}"

    # Priority is recorded for observability and future queueing.
    priority = 30 if belt in ESSENTIAL else 10
    if policy["game_active"] and belt in ESSENTIAL:
        priority = 40

    with transaction() as db:
        cleanup(db, now)

        used = db.execute(
            "SELECT COALESCE(SUM(workers), 0) FROM leases"
        ).fetchone()[0]

        available = policy["worker_budget"] - int(used)

        if workers > available:
            return {
                "granted": False,
                "reason": "Global worker budget exhausted",
                "requested_workers": workers,
                "used_workers": int(used),
                "available_workers": max(0, available),
                "worker_budget": policy["worker_budget"],
                "policy": policy,
            }

        db.execute("""
            INSERT INTO leases
            (token, belt, owner, pid, workers, priority, created, expires)
            VALUES (?, ?, ?, ?, ?, ?, ?, ?)
        """, (
            token, belt, owner, os.getpid(), workers,
            priority, now, now + ttl
        ))

        return {
            "granted": True,
            "token": token,
            "belt": belt,
            "owner": owner,
            "workers": workers,
            "expires_in_seconds": ttl,
            "worker_budget": policy["worker_budget"],
            "policy": policy,
        }

def release(token):
    if not token or len(token) > 128:
        return False

    with transaction() as db:
        cursor = db.execute(
            "DELETE FROM leases WHERE token = ?", (token,)
        )
        return cursor.rowcount > 0

def renew(token, ttl=120):
    ttl = int(ttl)
    if ttl < 5 or ttl > MAX_LEASE_SECONDS:
        raise ValueError("Lease duration must be 5–3600 seconds")

    now = time.time()
    with transaction() as db:
        cleanup(db, now)
        cursor = db.execute("""
            UPDATE leases SET expires = ?
            WHERE token = ?
        """, (now + ttl, token))
        return cursor.rowcount > 0

def status():
    now = time.time()
    policy = current_policy()

    with transaction() as db:
        cleanup(db, now)
        rows = db.execute("""
            SELECT belt, owner, pid, workers, priority,
                   created, expires
            FROM leases
            ORDER BY priority DESC, created ASC
        """).fetchall()

        used = sum(row["workers"] for row in rows)

    return {
        "engine": "FLG-GLOBAL-WORK-SCHEDULER",
        "policy": policy,
        "worker_budget": policy["worker_budget"],
        "workers_in_use": used,
        "workers_available": max(0, policy["worker_budget"] - used),
        "active_reservations": [dict(row) for row in rows],
        "database": str(DB_FILE),
    }

def release_owner(owner):
    with transaction() as db:
        cursor = db.execute(
            "DELETE FROM leases WHERE owner = ?", (owner,)
        )
        return cursor.rowcount
