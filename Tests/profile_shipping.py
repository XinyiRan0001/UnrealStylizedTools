"""Summarize one or more completed -VRLProfile runs. Python 3.9+."""
import csv
import statistics as stats
import sys
from pathlib import Path

def load(root):
    lines = (root / "events.txt").read_text(encoding="utf-8-sig").splitlines()
    if not lines or lines[-1] != "DONE" or any(x.startswith(("FAIL", "MISSING")) for x in lines):
        raise ValueError(f"Incomplete run in {root}")
    memory = {k: float(v) for _, k, v in (x.split() for x in lines if x.startswith("Memory "))}
    frames = {}
    with (root / "frames.csv").open() as f:
        for key, wall, gpu in csv.reader(f):
            frames.setdefault(key, []).append((float(wall), float(gpu)))
    if len(frames) not in (38,40) or any(len(x)!=160 for x in frames.values()):
        raise ValueError("Expected 38 or 40 cases of 160 frames")
    return frames, memory

roots = [Path(arg) for arg in sys.argv[1:]]
runs = [load(root) for root in roots]
refs = dict(Bloom="Emission", Smooth="Inner", GlobalGrade="CharacterGrade",
            Blend="Bangs", Baked="NoShadow", ShadowRig="NoShadow")
with (roots[0] / "profile.csv").open("w", newline="") as f:
    out = csv.writer(f)
    out.writerow(["Case","Mean FPS","Median ms","P95 ms","GPU median ms","Reference",
                  "Median paired GPU delta ms","Max observed local MiB","Memory samples"])
    for key in runs[0][0]:
        ref = refs.get(key, "Repeat") if key != "Sample" else ""
        wall = [w for frames,_ in runs for w,g in frames[key]]
        def gpu_ms(k):
            return [stats.median(g for w,g in frames[k]) for frames,_ in runs]
        gpu = gpu_ms(key)
        delta = ""
        if ref and min(gpu + gpu_ms(ref)) > 0:
            delta = round(stats.median(x-y for x,y in zip(gpu,gpu_ms(ref))),3)
        samples = [memory[key] for _,memory in runs if memory.get(key,-1)>=0]
        mem = max(samples,default=-1)
        out.writerow([key,round(1000/stats.mean(wall),1),round(stats.median(wall),3),
                      round(stats.quantiles(wall,n=100)[94],3),
                      round(stats.median(gpu),3) if min(gpu)>0 else "",ref,delta,
                      mem if mem >= 0 else "",len(samples)])
