#!/usr/bin/env python3
"""FLG managed cross-process task supervisor."""

import importlib
import json
import multiprocessing
import queue
import sqlite3
import threading
import time
import traceback
import uuid
from pathlib import Path

from . import work_scheduler as scheduler

ROOT = Path.home() / "FLG-OS"
RUNTIME = ROOT / "runtime" / "thermal"
HISTORY_DB = RUNTIME / "task-history.sqlite3"

BELTS = {
    "ui_gateway", "thermal_ai", "self_learning",
    "background_builds", "vault", "fan_thermal",
    "ollama", "ipc_router", "telemetry",
}


def db_connect():
    RUNTIME.mkdir(parents=True, exist_ok=True)
    db = sqlite3.connect(HISTORY_DB, timeout=10)
    db.execute("""
        CREATE TABLE IF NOT EXISTS task_runs (
            task_id TEXT PRIMARY KEY,
            belt TEXT NOT NULL,
            target TEXT NOT NULL,
            status TEXT NOT NULL,
            workers INTEGER NOT NULL,
            started REAL NOT NULL,
            finished REAL,
            elapsed REAL,
            exit_code INTEGER,
            error TEXT
        )
    """)
    db.commit()
    return db


def record_start(task_id, belt, target, workers, started):
    db = db_connect()
    try:
        db.execute("""
            INSERT INTO task_runs
            (task_id,belt,target,status,workers,started)
            VALUES (?,?,?,'running',?,?)
        """, (task_id, belt, target, workers, started))
        db.commit()
    finally:
        db.close()


def record_finish(task_id, status, started, exit_code=None, error=None):
    finished = time.time()
    db = db_connect()
    try:
        db.execute("""
            UPDATE task_runs
            SET status=?,finished=?,elapsed=?,exit_code=?,error=?
            WHERE task_id=?
        """, (
            status, finished, finished-started,
            exit_code, error, task_id
        ))
        db.commit()
    finally:
        db.close()


def child_entry(target, args, kwargs, output):
    try:
        module_name, separator, function_name = target.partition(":")
        if not separator:
            raise ValueError("Target must be module:function")

        module = importlib.import_module(module_name)
        function = getattr(module, function_name)

        if not callable(function):
            raise TypeError("Target is not callable")

        value = function(*args, **kwargs)

        try:
            json.dumps(value)
        except (TypeError, ValueError):
            value = repr(value)

        output.put({"ok": True, "result": value})

    except BaseException as exc:
        output.put({
            "ok": False,
            "error": str(exc),
            "traceback": traceback.format_exc()[-5000:],
        })


def history(limit=30, belt=None):
    limit = max(1, min(int(limit), 500))
    db = db_connect()
    db.row_factory = sqlite3.Row
    try:
        if belt:
            rows = db.execute("""
                SELECT * FROM task_runs
                WHERE belt=? ORDER BY started DESC LIMIT ?
            """, (belt, limit)).fetchall()
        else:
            rows = db.execute("""
                SELECT * FROM task_runs
                ORDER BY started DESC LIMIT ?
            """, (limit,)).fetchall()
        return [dict(row) for row in rows]
    finally:
        db.close()


def run_task(
    belt, target, args=None, kwargs=None,
    workers=1, ttl=120, timeout=3600, owner=None
):
    if belt not in BELTS:
        raise ValueError("Unknown FLG belt")

    if not isinstance(target, str) or ":" not in target:
        raise ValueError("Target must be module:function")

    args = [] if args is None else args
    kwargs = {} if kwargs is None else kwargs

    if not isinstance(args, list) or not isinstance(kwargs, dict):
        raise ValueError("args must be a list and kwargs an object")

    json.dumps({"args": args, "kwargs": kwargs})

    timeout = int(timeout)
    if timeout < 1 or timeout > 86400:
        raise ValueError("Timeout must be 1–86400 seconds")

    task_id = uuid.uuid4().hex
    owner = owner or f"flg-task:{belt}:{task_id}"

    grant = scheduler.acquire(
        belt, workers=workers, ttl=ttl, owner=owner
    )

    if not grant.get("granted"):
        return {
            "started": False,
            "task_id": task_id,
            "belt": belt,
            "reason": grant.get("reason"),
        }

    token = grant["token"]
    started = time.time()
    try:
        record_start(task_id, belt, target, workers, started)
    except Exception:
        scheduler.release(token)
        raise

    ctx = multiprocessing.get_context("fork")
    output = ctx.Queue(maxsize=1)
    process = ctx.Process(
        target=child_entry,
        args=(target, args, kwargs, output),
        name=f"FLG-{belt}-{task_id[:8]}",
    )

    stop_heartbeat = threading.Event()
    lease_lost = threading.Event()

    def heartbeat():
        interval = max(2, min(30, int(ttl) // 3))
        while not stop_heartbeat.wait(interval):
            try:
                if not scheduler.renew(token, ttl):
                    lease_lost.set()
                    return
            except Exception:
                lease_lost.set()
                return

    thread = threading.Thread(target=heartbeat, daemon=True)
    status = "failed"
    error = None
    exit_code = None
    result = None

    try:
        process.start()
        thread.start()
        deadline = time.monotonic() + timeout

        while process.is_alive():
            if lease_lost.is_set():
                process.terminate()
                process.join(timeout=5)
                status = "lease_lost"
                error = "Workload reservation was lost"
                break

            if time.monotonic() >= deadline:
                process.terminate()
                process.join(timeout=5)
                status = "timeout"
                error = "Task exceeded configured timeout"
                break

            process.join(timeout=0.25)

        exit_code = process.exitcode

        if status == "failed":
            try:
                result = output.get(timeout=2)
            except queue.Empty:
                result = None

            if result and result.get("ok") and exit_code == 0:
                status = "completed"
            else:
                status = "failed"
                error = (
                    result.get("traceback") or result.get("error")
                    if result else f"Child process exit code: {exit_code}"
                )

    except Exception as exc:
        status = "failed"
        error = str(exc)
        if process.pid and process.is_alive():
            process.terminate()
            process.join(timeout=5)

    finally:
        stop_heartbeat.set()
        if thread.is_alive():
            thread.join(timeout=3)

        if process.pid and process.is_alive():
            process.terminate()
            process.join(timeout=5)

        scheduler.release(token)

        try:
            output.close()
            output.join_thread()
        except Exception:
            pass

        record_finish(
            task_id, status, started, exit_code, error
        )

    return {
        "started": True,
        "task_id": task_id,
        "belt": belt,
        "target": target,
        "status": status,
        "exit_code": exit_code,
        "elapsed_seconds": round(time.time()-started, 3),
        "result": result.get("result") if result else None,
        "error": error,
    }
