"""Compare native VRoid captures. No image resampling."""
import sys
import csv
from pathlib import Path
from PIL import Image
import numpy as np
root=Path(sys.argv[1])
events=(root/'events.txt').read_text(encoding='utf-8-sig').splitlines()
print(*events,sep='\n')
if events[-1]!='DONE' or sum('saved=1' in line for line in events)!=7:
    raise SystemExit('Incomplete speech probe')
pairs=[('OpenA','Closed'),('StaticA','Closed'),('OpenA','StaticA'),('OpenO','Closed'),('Return','Closed'),('Reveal','NoReveal')]
def read(key):
    return np.asarray(Image.open(root/(key+'.png')).convert('RGB'),dtype=np.int16)
with (root/'speech.csv').open('w',newline='') as f:
    w=csv.writer(f)
    w.writerow(['Capture','Reference','Peak','Mean','Pixels over 12'])
    for name,ref in pairs:
        d=np.abs(read(name)-read(ref)).max(axis=2)
        row=[name,ref,int(d.max()),round(float(d.mean()),4),int((d>12).sum())]
        print(*row)
        w.writerow(row)
