#!/usr/bin/env python3
"""FLG multi-zone thermal CLI."""

import sys
import json
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))

from kernel.flg_thermal.multizone_thermal import update

command = sys.argv[1] if len(sys.argv) > 1 else "once"

if command == "once":
    print(json.dumps(update(), indent=2))

elif command == "watch":
    interval = 15
    if len(sys.argv) > 2:
        interval = max(5, min(300, int(sys.argv[2])))

    print("FLG multi-zone governor running. Press Ctrl-C to stop.")
    try:
        while True:
            result = update()
            print(json.dumps(result), flush=True)
            time.sleep(interval)
    except KeyboardInterrupt:
        print("\nFLG multi-zone governor stopped.")

elif command == "history":
    path = ROOT / "runtime/thermal/thermal-history.json"
    try:
        print(path.read_text())
    except OSError:
        print("No thermal history yet.")

else:
    raise SystemExit("Use: once | watch [seconds] | history")
