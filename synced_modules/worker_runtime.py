#!/usr/bin/env python3
"""FLG lease-managed workload execution runtime."""

import threading
import time
import uuid
from contextlib import contextmanager

from . import work_scheduler as scheduler


class WorkReservation:
    def __init__(self, belt, workers=1, ttl=120, owner=None):
        self.belt = belt
        self.workers = workers
        self.ttl = ttl
        self.owner = owner or f"{belt}:{uuid.uuid4().hex[:12]}"
        self.token = None
        self.lost = threading.Event()
        self.stop_event = threading.Event()
        self.thread = None
        self.result = None

    def acquire(self):
        self.result = scheduler.acquire(
            self.belt,
            workers=self.workers,
            ttl=self.ttl,
            owner=self.owner,
        )
        if not self.result["granted"]:
            return False

        self.token = self.result["token"]
        self.thread = threading.Thread(
            target=self._heartbeat,
            name=f"flg-lease-{self.belt}",
            daemon=True,
        )
        self.thread.start()
        return True

    def _heartbeat(self):
        interval = max(2, self.ttl // 3)

        while not self.stop_event.wait(interval):
            try:
                if not scheduler.renew(self.token, self.ttl):
                    self.lost.set()
                    return
            except Exception:
                self.lost.set()
                return

    def release(self):
        self.stop_event.set()

        if self.thread and self.thread is not threading.current_thread():
            self.thread.join(timeout=3)

        if self.token:
            try:
                scheduler.release(self.token)
            finally:
                self.token = None

    def check(self):
        if self.lost.is_set():
            raise RuntimeError(
                "FLG workload reservation expired or was lost"
            )


@contextmanager
def work_slot(belt, workers=1, ttl=120, owner=None):
    """Reserve shared capacity for the lifetime of a workload."""
    reservation = WorkReservation(
        belt, workers=workers, ttl=ttl, owner=owner
    )

    if not reservation.acquire():
        yield {
            "granted": False,
            "reason": reservation.result.get(
                "reason", "Reservation denied"
            ),
            "reservation": None,
        }
        return

    try:
        yield {
            "granted": True,
            "token": reservation.token,
            "belt": belt,
            "workers": workers,
            "owner": reservation.owner,
            "reservation": reservation,
        }
        reservation.check()
    finally:
        reservation.release()


def run_scheduled(belt, function, *args,
                  workers=1, ttl=120, owner=None, **kwargs):
    """Run a callable only when the global scheduler grants capacity."""
    with work_slot(
        belt, workers=workers, ttl=ttl, owner=owner
    ) as slot:
        if not slot["granted"]:
            return {
                "executed": False,
                "reason": slot["reason"],
            }

        value = function(*args, **kwargs)

        slot["reservation"].check()

        return {
            "executed": True,
            "result": value,
            "belt": belt,
            "workers": workers,
        }
