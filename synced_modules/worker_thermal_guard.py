#!/data/data/com.termux/files/usr/bin/python3
import mmap
import os
import struct
import sys
import time

SHM_PATH = "/data/data/com.termux/files/usr/tmp/flg_belt9_shm.bin"

def read_peak_temp_c():
    if not os.path.exists(SHM_PATH):
        return 36.0
    with open(SHM_PATH, "rb") as f:
        mm = mmap.mmap(f.fileno(), 64, access=mmap.ACCESS_READ)
        magic, _, _, peak_mc, _, _, _, _ = struct.unpack("<IIQiIIII", mm[:36])
        mm.close()
        return (peak_mc / 1000.0) if magic == 0x464C4739 else 36.0

def set_worker_cores(pid, efficiency_only=True):
    # Snapdragon 865+: CPUs 0-3 = Efficiency (1.8 GHz), CPUs 4-7 = Perf/Prime
    cores = {0, 1, 2, 3} if efficiency_only else {0, 1, 2, 3, 4, 5, 6, 7}
    try:
        os.sched_setaffinity(pid, cores)
        os.setpriority(os.PRIO_PROCESS, pid, 15 if efficiency_only else 0)
    except PermissionError:
        pass

def monitor_worker(pid, warn_c=68.0, hard_c=75.0):
    prev_temp = read_peak_temp_c()
    throttled = False

    while os.path.exists(f"/proc/{pid}"):
        curr_temp = read_peak_temp_c()
        rise_rate = (curr_temp - prev_temp) / 0.25  # deg C per second
        prev_temp = curr_temp

        # Trigger soft throttle if temp crosses warn_c OR rises faster than +2.0 C/sec
        if (curr_temp >= warn_c or rise_rate > 2.0) and not throttled:
            set_worker_cores(pid, efficiency_only=True)
            throttled = True
            print(f"[Guard PID {pid}] Temp {curr_temp:.1f}C (+{rise_rate:.1f}C/s) -> Shifted to Efficiency Cores")
        elif curr_temp < (warn_c - 3.0) and throttled:
            set_worker_cores(pid, efficiency_only=False)
            throttled = False
            print(f"[Guard PID {pid}] Cooled to {curr_temp:.1f}C -> Restored Full Cores")

        # If approaching hard ceiling, pulse-pace CPU time (70ms run / 30ms cool)
        if curr_temp >= hard_c:
            try:
                os.kill(pid, 19)  # SIGSTOP
                time.sleep(0.03)
                os.kill(pid, 18)  # SIGCONT
            except ProcessLookupError:
                break

        time.sleep(0.25)

if __name__ == "__main__":
    if len(sys.argv) < 2:
        print("Usage: worker_thermal_guard.py <PID> [warn_temp_c] [hard_temp_c]")
        sys.exit(1)
    monitor_worker(int(sys.argv[1]),
                   float(sys.argv[2]) if len(sys.argv) > 2 else 68.0,
                   float(sys.argv[3]) if len(sys.argv) > 3 else 75.0)
