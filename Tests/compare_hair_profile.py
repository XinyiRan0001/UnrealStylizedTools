"""Compare matching Shipping probe runs. Pass original directories, then optimized directories."""
import csv
import statistics as stats
import sys
from pathlib import Path

def load(root):
    frames = {}
    if (root/'events.txt').read_text(encoding='utf-8-sig').splitlines()[-1] != 'DONE':
        raise ValueError(root)
    with (root/'frames.csv').open() as f:
        for name, wall, gpu in csv.reader(f):
            frames.setdefault(name, []).append((float(wall), float(gpu)))
    if len(frames)!=38 or any(len(v)!=160 for v in frames.values()):
        raise ValueError(root)
    return frames

paths = list(map(Path, sys.argv[1:]))
if len(paths)!=6:
    raise SystemExit("Expected three original runs then three optimized runs")
runs = [load(p) for p in paths]
with (paths[3]/'hair-comparison.csv').open('w', newline='') as output:
    writer=csv.writer(output)
    writer.writerow(['Case','Build','Mean FPS','GPU mean ms','GPU median ms','GPU P95 ms','GPU vs NoShadow mean ms'])
    for case in runs[0]:
        for label, group in [('Before',runs[:3]),('After',runs[3:])]:
            wall,gpu=zip(*(frame for run in group for frame in run[case]))
            control = stats.mean(g for run in group for _,g in run['NoShadow'])
            writer.writerow([case,label,round(1000/stats.mean(wall),1),round(stats.mean(gpu),4),
                round(stats.median(gpu),4),round(stats.quantiles(gpu,n=100)[94],4),
                round(stats.mean(gpu)-control,4)])
