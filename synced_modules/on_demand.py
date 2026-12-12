#!/usr/bin/env python3
"""FLG on-demand resource lifecycle manager."""

import threading
import time
from collections import OrderedDict

class OnDemandManager:
    def __init__(self, max_cache=8, idle_seconds=90):
        self.lock = threading.RLock()
        self.max_cache = max_cache
        self.idle_seconds = idle_seconds
        self.resources = {}
        self.cache = OrderedDict()

    def register(self, name, release=None):
        with self.lock:
            self.resources[name] = {
                "active": False,
                "last_used": time.monotonic(),
                "release": release,
            }

    def activate(self, name):
        with self.lock:
            if name not in self.resources:
                self.register(name)
            self.resources[name]["active"] = True
            self.resources[name]["last_used"] = time.monotonic()

    def deactivate(self, name):
        with self.lock:
            item = self.resources.get(name)
            if not item:
                return False
            if item["release"]:
                item["release"]()
            item["active"] = False
            item["last_used"] = time.monotonic()
            return True

    def cache_get(self, key):
        with self.lock:
            if key not in self.cache:
                return None
            value = self.cache.pop(key)
            self.cache[key] = value
            return value

    def cache_put(self, key, value):
        with self.lock:
            self.cache.pop(key, None)
            self.cache[key] = value
            while len(self.cache) > self.max_cache:
                self.cache.popitem(last=False)

    def release_idle(self):
        now = time.monotonic()
        released = []

        with self.lock:
            for name, item in self.resources.items():
                if not item["active"]:
                    continue
                if now - item["last_used"] < self.idle_seconds:
                    continue
                try:
                    if item["release"]:
                        item["release"]()
                    item["active"] = False
                    released.append(name)
                except Exception:
                    pass

        return released

    def status(self):
        with self.lock:
            return {
                "registered_resources": len(self.resources),
                "active_resources": sum(
                    1 for x in self.resources.values() if x["active"]
                ),
                "cache_entries": len(self.cache),
                "cache_limit": self.max_cache,
            }

manager = OnDemandManager()
