"""Create a local viewer for four completed Shipping runs, ordered Main DX12/DX11, Speech DX12/DX11."""
import base64,csv,json,sys
from PIL import Image
import numpy as np
from pathlib import Path
out=Path(sys.argv[1]).resolve()
rows={}
images={}
for i,arg in enumerate(sys.argv[2:]):
    root=Path(arg).resolve()
    images[str(i)]={p.stem:base64.b64encode(p.read_bytes()).decode('ascii') for p in root.glob('*.png')}
    if i<2:
        def pic(name):
            return np.asarray(Image.open(root/(name+'.png')).convert("RGB"),dtype=np.int16)
        n=int((abs(pic('Sample')-pic('Base')).max(axis=2)>12).sum())
        rows.setdefault('Base / Sample',[]).append(dict(folder=str(i),case='Base',ref='Sample',pixels=n))
    with (root/('changes.csv' if i<2 else 'speech.csv')).open() as f:
        for r in csv.reader(f):
            if r[0]=='Capture': continue
            key=r[0]+' / '+r[1]
            pair=rows.setdefault(key,[])
            pair.append(dict(folder=str(i),case=r[0],ref=r[1],pixels=int(r[4]),mean=float(r[3])))
assert len(rows)==45 and all(len(pair)==2 for pair in rows.values())
out.write_text("""<!DOCTYPE html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width"><title>VRL Shipping review</title>
<style>body{background:#111720;color:#e4ebf5;font:16px system-ui;margin:3vw}h1{font-size:24px}select,button{background:#22334a;color:white;padding:10px;border:1px solid #456282;border-radius:6px}main{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:14px}img{display:block;width:100%;border-radius:6px}h2{font-size:15px}p{color:#a9bfd8}small{color:#82dbcb}</style>
<small>VRL STYLIZED &nbsp; / &nbsp; UE 5.9 &nbsp; / &nbsp; WIN64 SHIPPING</small><h1>Rendering regression review</h1>
<button onclick="step(-1)">Previous</button> <select id="choice"></select> <button onclick="step(1)">Next</button>
<p>Reference on the left, test on the right. Counts show pixels with a change above 12 in any RGB channel. Small differences can come from temporal noise. The test runs override the camera and lighting. The VRoid test uses a separate copy of the mouth material with morph target support enabled.</p>
<main id="grid"></main>
<script>const images="""+json.dumps(images)+""";const rows="""+json.dumps(rows)+""";
const c=document.querySelector('#choice'),grid=document.querySelector('#grid');
for(const k of Object.keys(rows)) c.add(new Option(k,k));
function step(i){c.selectedIndex=(c.selectedIndex+i+c.length)%c.length;render()}
function render(){grid.innerHTML='';rows[c.value].forEach((r,i)=>{for(const f of ['ref','case']){
let name=r[f];grid.insertAdjacentHTML('beforeend','<section><h2>DX'+(12-i)+' &nbsp; '+name+(f=='case'?' &nbsp; · &nbsp; '+r.pixels.toLocaleString()+' pixels':'')+'</h2><img alt="'+name+'" src="data:image/png;base64,'+images[r.folder][name]+'"></section>')}})}
c.onchange=render;c.value='Bangs / Repeat';render()</script></html>""",encoding='utf-8')
