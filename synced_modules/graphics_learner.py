#!/usr/bin/env python3
import json, os, time, statistics
from pathlib import Path

ROOT = Path(os.environ.get("FLG_ROOT", Path.home() / "FLG-OS"))
RUNTIME = ROOT / "runtime/flg-vulkan"
HISTORY = RUNTIME / "game-frame-history.jsonl"
REPORT = RUNTIME / "reports/graphics-learning.json"

def read_history():
    rows = []
    if HISTORY.exists():
        for line in HISTORY.read_text().splitlines():
            try:
                x = json.loads(line)
                if x.get("frame_ms", 0) > 0:
                    rows.append(x)
            except Exception:
                pass
    return rows

def record(variant, frame_ms, temperature, visual_score, stutters):
    if not 0 < frame_ms < 10000:
        raise ValueError("Invalid frame duration")
    if not 0 <= temperature <= 120:
        raise ValueError("Invalid temperature")
    if not 0 <= visual_score <= 100:
        raise ValueError("Visual score must be 0-100")

    HISTORY.parent.mkdir(parents=True, exist_ok=True)
    row = {
        "time": time.time(),
        "variant": variant,
        "frame_ms": frame_ms,
        "fps": 1000.0/frame_ms,
        "temperature": temperature,
        "visual_score": visual_score,
        "stutters": max(0, stutters)
    }
    with HISTORY.open("a") as f:
        f.write(json.dumps(row)+"\n")
    return row

def learn():
    rows=read_history()
    groups={}
    for r in rows:
        groups.setdefault(r["variant"],[]).append(r)

    ranked=[]
    for name, samples in groups.items():
        frames=[float(x["frame_ms"]) for x in samples]
        fps=[float(x["fps"]) for x in samples]
        heat=[float(x["temperature"]) for x in samples]
        visual=[float(x["visual_score"]) for x in samples]
        stutters=[float(x["stutters"]) for x in samples]

        # Higher score means better measured performance and quality.
        score=(
            min(statistics.mean(fps),60)*0.7
            + statistics.mean(visual)*0.3
            - max(0,statistics.mean(heat)-40)*1.5
            - statistics.mean(stutters)*1.5
        )
        ranked.append({
            "variant":name,
            "samples":len(samples),
            "mean_fps":round(statistics.mean(fps),2),
            "mean_frame_ms":round(statistics.mean(frames),3),
            "p95_frame_ms":round(sorted(frames)[
                min(len(frames)-1,int(len(frames)*0.95))
            ],3),
            "mean_temperature":round(statistics.mean(heat),2),
            "mean_visual_score":round(statistics.mean(visual),2),
            "score":round(score,3)
        })

    ranked.sort(key=lambda x:x["score"],reverse=True)
    result={
        "created":time.time(),
        "sample_count":len(rows),
        "ranking":ranked,
        "best_variant":ranked[0]["variant"] if ranked else None,
        "status":(
            "insufficient-real-frame-samples"
            if len(rows)<3 else "ranked-from-measurements"
        )
    }
    REPORT.parent.mkdir(parents=True,exist_ok=True)
    REPORT.write_text(json.dumps(result,indent=2))
    print(json.dumps(result,indent=2))
    return result

if __name__=="__main__":
    import argparse
    p=argparse.ArgumentParser()
    sub=p.add_subparsers(dest="cmd",required=True)
    r=sub.add_parser("record")
    r.add_argument("--variant",required=True)
    r.add_argument("--frame-ms",type=float,required=True)
    r.add_argument("--temperature",type=float,required=True)
    r.add_argument("--visual-score",type=float,default=50)
    r.add_argument("--stutters",type=int,default=0)
    sub.add_parser("learn")
    a=p.parse_args()
    if a.cmd=="record":
        print(json.dumps(record(
            a.variant,a.frame_ms,a.temperature,
            a.visual_score,a.stutters
        ),indent=2))
    else:
        learn()
