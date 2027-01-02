"""Evaluate paired ABBA comparisons from -VRLCrowd Shipping runs."""
import csv
from pathlib import Path
from statistics import median,mean
import sys,math

def summarize(root):
    groups=[[] for _ in range(8)]
    if (root/'events.txt').read_text(encoding='utf-8-sig').splitlines()[-1]!='DONE':
        raise ValueError('Incomplete run')
    with (root/'crowd.csv').open() as f:
        for block,mode,wall,gpu,captures,active in csv.reader(f):
            i=int(block)
            if not (0<=i<8 and int(mode)==int(i%4 in (1,2)) and int(active)==4):
                raise ValueError('Invalid group or inactive face')
            groups[i].append((float(wall),float(gpu),int(captures)))
    if any(len(g)!=320 for g in groups):
        raise ValueError('Missing frames')
    with (root/'summary.csv').open('w',newline='') as out:
        writer=csv.writer(out)
        writer.writerow(['block','interval','captures','GPU median ms','GPU mean ms','GPU p95 ms','wall mean ms','wall p95 ms'])
        for j,g in enumerate(groups):
            wall,gpu,n=zip(*g)
            if not all(math.isfinite(x) and x>0 for x in wall+gpu):
                raise ValueError('Missing frame times')
            writer.writerow([j,8 if j%4 in (1,2) else 4,sum(n),median(gpu),mean(gpu),sorted(gpu)[303],mean(wall),sorted(wall)[303]])
    return groups

for arg in sys.argv[1:]:
    groups=summarize(Path(arg))
    for name,ids in [('4 frames',(0,3,4,7)),('8 frames',(1,2,5,6))]:
        w,g,c=zip(*(row for i in ids for row in groups[i]))
        print(arg,name,'captures',sum(c),'gpu avg / p95',round(mean(g),4),round(sorted(g)[1215],4),'wall avg / p95',round(mean(w),4),round(sorted(w)[1215],4))
