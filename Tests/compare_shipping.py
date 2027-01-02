"""Compare native viewport captures from the sample Shipping probe. Requires numpy and Pillow."""
from pathlib import Path
import sys,csv
import numpy as np
from PIL import Image

root=Path(sys.argv[1])
events=(root/'events.txt').read_text(encoding='utf-8-sig').splitlines()
if (not events or events[-1]!='DONE' or any(s.startswith(('MISSING ','FAIL ')) or 'saved=0' in s for s in events)
    or {s[7:] for s in events if s.startswith('Loaded ')}!=set(Path(__file__).with_name('core_assets.txt').read_text().splitlines())
    or len({s.split()[0] for s in events if ' saved=1' in s})!=40
    or sum('missing=0 ' in s and s.startswith('ready ') for s in events)!=40):
    raise SystemExit('Incomplete Shipping run. Check events.txt')
def read(name):
    return np.asarray(Image.open(root/(name+'.png')).convert('RGB'),dtype=np.int16)
def delta(name,ref):
    x=np.abs(read(name)-read(ref)).max(axis=2)
    return (int(x.max()),round(float(x.mean()),3),int((x>12).sum()))
pairs={'Protected':'Overlap','Blend':'Bangs','Baked':'NoShadow','ShadowRig':'NoShadow','Repeat':'Base','Smooth':'Inner','Bloom':'Emission','GlobalGrade':'CharacterGrade'}
with (root/'changes.csv').open('w',newline='') as f:
    out=csv.writer(f)
    out.writerow(['Capture','Reference','Peak','Mean','Pixels over 12'])
    for line in events:
        if ' saved=1' not in line:continue
        name=line.split()[0]
        if name in ('Sample','Base'):continue
        ref=pairs.get(name,'Repeat')
        row=(name,ref,*delta(name,ref))
        out.writerow(row)
        print(*row)
print('Loaded',sum(line.startswith('Loaded ') for line in events))
print([s for s in events if s.startswith('MISSING ')])
