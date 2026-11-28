"""Original peg-and-ball icons including Q2 Pod 1.9.6 pane."""
import struct
import sys
import zlib
from pathlib import Path

def chunk(kind,data):
    return struct.pack(">I",len(data))+kind+data+struct.pack(">I",zlib.crc32(kind+data)&0xffffffff)

def icon(path,n,pane):
    raw=bytearray()
    pegs=[(.25,.23),(.5,.4),(.75,.23),(.25,.62),(.75,.62),(.5,.83)]
    for y in range(n):
        raw.append(0)
        for x in range(n):
            u,v=(x+.5)/n,(y+.5)/n
            c=(0,0,0,0) if pane else (16,34,55,255)
            for i,(px,py) in enumerate(pegs):
                if (u-px)**2+(v-py)**2<=.105**2:
                    c=(255,255,255,255) if pane else ((255,145,38,255) if i%2==0 else (46,139,245,255))
            if (u-.5)**2+(v-.12)**2<=.055**2:
                c=(255,255,255,255)
            raw.extend(c)
    path.write_bytes(b"\x89PNG\r\n\x1a\n"+chunk(b"IHDR",struct.pack(">IIBBBBB",n,n,8,6,0,0,0))+chunk(b"IDAT",zlib.compress(raw))+chunk(b"IEND",b""))

for name,size,pane in (("icon.png",52,False),("icon-40.png",40,False),("pane.png",96,True)):
    icon(Path(sys.argv[1])/name,size,pane)
