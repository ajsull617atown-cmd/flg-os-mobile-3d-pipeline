"""FLG Build 3: audited thermal admission for Ollama workloads."""

from contextlib import contextmanager
from pathlib import Path
import fcntl
import json
import os
import sys
import threading
import time

ROOT = Path(__file__).resolve().parents[2]
RUNTIME = ROOT / "runtime" / "thermal"

if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))

from kernel.flg_thermal import multizone_thermal, work_scheduler


def _audit(event, owner, **details):
    """Append one durable admission event; logging must not break inference."""
    try:
        RUNTIME.mkdir(parents=True, exist_ok=True)
        record = {
            "timestamp": time.time(),
            "event": event,
            "owner": owner,
            "pid": os.getpid(),
            "thread": threading.get_ident(),
            **details,
        }

        lock_path = RUNTIME / "ollama-audit.lock"
        log_path = RUNTIME / "ollama-admission.jsonl"

        with lock_path.open("a+") as lock:
            fcntl.flock(lock.fileno(), fcntl.LOCK_EX)
            try:
                with log_path.open("a", encoding="utf-8") as output:
                    output.write(json.dumps(record, default=str) + "\n")
                    output.flush()
                    os.fsync(output.fileno())
            finally:
                fcntl.flock(lock.fileno(), fcntl.LOCK_UN)
    except Exception:
        pass


@contextmanager
def ollama_slot(owner="ollama", ttl=660):
    owner = str(owner)[:160]
    lock_path = RUNTIME / "refresh.lock"
    RUNTIME.mkdir(parents=True, exist_ok=True)

    # Refresh sensor data and policy before every new Ollama request.
    with lock_path.open("a+") as lock:
        fcntl.flock(lock.fileno(), fcntl.LOCK_EX)
        try:
            thermal_result = multizone_thermal.update()
        finally:
            fcntl.flock(lock.fileno(), fcntl.LOCK_UN)

    try:
        policy = work_scheduler.current_policy()
    except Exception as exc:
        _audit("policy_error", owner, error=str(exc))
        raise RuntimeError(f"FLG thermal policy unavailable: {exc}") from exc

    grant = work_scheduler.acquire(
        "ollama",
        workers=1,
        ttl=ttl,
        owner=f"{owner}:{os.getpid()}:{threading.get_ident()}",
    )

    if not grant or not grant.get("granted"):
        reason = (
            grant.get("reason", "no scheduler grant")
            if grant else "no scheduler response"
        )
        _audit(
            "denied",
            owner,
            reason=reason,
            policy=policy,
            thermal=thermal_result,
        )
        raise RuntimeError(f"FLG thermal scheduler denied Ollama work: {reason}")

    token = grant.get("token")
    started = time.time()

    _audit(
        "granted",
        owner,
        token=token,
        policy=policy,
        thermal=thermal_result,
    )

    try:
        yield grant
    finally:
        try:
            if token:
                work_scheduler.release(token)
        finally:
            _audit(
                "released",
                owner,
                token=token,
                duration_seconds=round(time.time() - started, 3),
            )
