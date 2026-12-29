import math
import struct
from pathlib import Path


def generate(folder):
    # Unity ToonMatCap.Generate, encoded as linear BGRA with a top-left origin.
    size=256
    k=math.sqrt(.38**2+.52**2+.76**2)
    tables={key:bytearray(struct.pack('<BBBHHBHHHHBB',0,0,2,0,0,0,0,0,size,size,32,40))
            for key in ('Pearl','Steel','Satin')}
    for row in range(size):
        for col in range(size):
            x=(col+.5)*2/size-1
            y=1-(row+.5)*2/size
            z=math.sqrt(max(0.,1-x*x-y*y))
            norm=math.sqrt(x*x+y*y+z*z)
            x,y,z=x/norm,y/norm,z/norm
            key=min(1.,max(0.,(-.38*x+.52*y+.76*z)/k))
            edge=(1-z)**3
            h=2*y*z
            t=max(0.,min(1.,(h+.08)/.12))
            sky=t*t*(3-2*t)
            stripe=math.exp(-85*(y-.32+x*x*.28)**2)*z
            colors={
                'Pearl':[a+(b-a)*key+c*edge+key**32 for a,b,c in zip((.13,.09,.21),(.92,.71,.62),(.35,.72,.86))],
                'Steel':[(a+(b-a)*sky)*(1-.86*abs(h))+key**65+edge*.5 for a,b in zip((.045,.035,.04),(.55,.72,.95))],
                'Satin':[a*stripe+b*key**6 for a,b in zip((1.,.72,.49),(.41,.19,.18))]}
            for name,rgb in colors.items():
                tables[name].extend([min(255,round(c*255)) for c in rgb[::-1]]+[255])
    for name,data in tables.items():
        (folder/('T_MatCap'+name+'.tga')).write_bytes(data)


if __name__=='__main__':
    generate(Path(__file__).resolve().parents[2]/'Resources')
