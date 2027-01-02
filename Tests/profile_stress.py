"""Validate and aggregate a Win64 DX12 stress run using only Python's standard library."""
import csv, math, re, statistics, sys
from pathlib import Path

root = Path(sys.argv[1])
tiers = [0, 1, 2, 3, 3, 2, 1, 0]
table = [["characters","quality","frames","fps","frame_ms","p95_ms","gpu_ms","gpu_p95_ms","local_MiB_max_sample","captures_per_frame","forward_fps","reverse_fps"]]
def check(test, message):
    if not test:
        raise ValueError(message)
def p95(values):
    return sorted(values)[math.ceil(.95*len(values))-1]
for folder in sorted((p for p in root.iterdir() if p.is_dir() and p.name.isdigit()),key=lambda p:int(p.name)):
    n = int(folder.name)
    path = folder/"Saved/VRLValidation"
    events = (path/"events.txt").read_text(encoding="utf-8-sig")
    check(events.strip().endswith("DONE") and (path/"grid.png").is_file(), "Unfinished run")
    memory = re.findall(r"block=(\d+) tier=(\d+) localMiB=([\d.]+)", events)
    check(len(memory)==8 and all(int(b)==i and int(t)==tiers[i] and float(m)>0 for i,(b,t,m) in enumerate(memory)), "Invalid memory data")
    groups = [[] for _ in tiers]
    with (path/"stress.csv").open() as f:
        for count,b,t,w,g,c in csv.reader(f):
            i = int(b)
            check(int(count)==n and 0<=i<8 and int(t)==tiers[i], "Invalid case")
            check(all(math.isfinite(x) and x>0 for x in (float(w),float(g))) and 0<=int(c)<=n,"Invalid timing or capture count")
            groups[i].append((float(w),float(g),int(c)))
    check(all(len(g)==240 for g in groups), "Missing frames")
    for i,name in enumerate(["Low","Medium","High","Cinematic"]):
        blocks=(i,7-i)
        wall,gpu,captures=zip(*(r for b in blocks for r in groups[b]))
        check(sum(captures)>0,"No hair captures")
        avg=statistics.mean
        row=[n,name,len(wall),1000/avg(wall),avg(wall),p95(wall),avg(gpu),p95(gpu),
             max(float(memory[b][2]) for b in blocks),avg(captures)]
        row.extend(1000/avg(x[0] for x in groups[b]) for b in blocks)
        table.append([round(v,3) if isinstance(v,float) else v for v in row])
check(len(table)>1,"No runs")
with (root/"summary.csv").open("w",newline="") as f:
    csv.writer(f,lineterminator="\n").writerows(table)
print(root/"summary.csv")
