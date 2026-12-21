"""Convert GSI optimal_bvmap-v1 MVT road centrelines and building outlines to project metres."""
import gzip
import math
from pathlib import Path
import json
from collections import defaultdict
import shapely as sh

def varint(buf,i=0):
    total=0
    shift=0
    while True:
        n=buf[i]
        total+=(n&127)<<shift
        i+=1
        if n<128:return total,i
        shift+=7

def fields(buf):
    i=0
    tagged=defaultdict(list)
    while i<len(buf):
        code,i=varint(buf,i)
        typ=code&7
        if typ==0:
            v,i=varint(buf,i)
        else:
            if typ==2:length,i=varint(buf,i)
            elif typ==1:length=8
            elif typ==5:length=4
            else:raise ValueError('Unexpected wire type')
            v=buf[i:i+length]
            i+=length
        tagged[code>>3].append(v)
    return tagged
def packed(buf):
    i=0
    while i<len(buf):
        v,i=varint(buf,i)
        yield v

def data(path):
    a=path.read_bytes()
    if a[:2]==b'\x1f\x8b':a=gzip.decompress(a)
    for raw in fields(a)[3]:
        layer=fields(raw)
        name=layer[1][0].decode()
        if name not in ('BldA','RdCL'):continue
        keys=[v.decode()for v in layer[3]]
        vals=[]
        for v in layer[4]:
            rec=fields(v)
            vals.append(rec[1][0].decode()if rec[1] else next((i[0] for i in rec.values()if i),0))
        for f in layer[2]:
            feat=fields(f)
            tags=list(packed(feat[2][0])) if feat[2] else []
            props={keys[a]:vals[b] for a,b in zip(tags[::2],tags[1::2])}
            cmds=iter(packed(feat[4][0]))
            x=y=0
            pts=[]
            for code in cmds:
                op,n=code&7,code>>3
                if op==7:
                    pts.append(pts[0])
                    continue
                for _ in range(n):
                    a,b=next(cmds),next(cmds)
                    x+=(a>>1)^-(a&1)
                    y+=(b>>1)^-(b&1)
                    if op==1 and pts:
                        yield name,props,pts,layer[5][0]
                        pts=[]
                    pts.append((x,y))
            if pts:yield name,props,pts,layer[5][0]

def collect(folder):
    lat,lon=35.4406,139.6539
    xc=(lon/360+.5)*65536
    yc=32768*(1-math.asinh(math.tan(math.radians(lat)))/math.pi)
    span=math.cos(math.radians(lat))*40075016.69/65536
    roads=[]
    houses=[]
    for a in sorted(Path(folder).glob('*.pbf')):
        i,j=map(int,a.stem.split('-'))
        for name,props,points,n in data(a):
            coords=[(round((yc-j-v/n)*span,2),round((i+u/n-xc)*span,2)) for u,v in points]
            if name=='RdCL':
                if props.get('vt_rdctg') not in ('市区町村道等','都道府県道','一般国道'):continue
                if len(coords)<2:continue
                line=sh.LineString(coords).simplify(.28)
                if line.length<1:continue
                roads.append([props.get('vt_rnkwidth',''),list(line.coords)])
            elif not any(x<=0 or y<=0 or x>=n or y>=n for x,y in points) and len(coords)>3:
                g=sh.Polygon(coords)
                if not g.is_valid or g.area<29:continue
                g=g.simplify(.21)
                if g.area>2200:continue
                houses.append(list(g.exterior.coords))
    return dict(roads=roads,houses=houses)
if __name__=='__main__':
    import sys
    features=collect(sys.argv[1])
    print(len(features['roads']),len(features['houses']))
    Path(sys.argv[2]).write_text(json.dumps(features,ensure_ascii=False,separators=(',',':')),encoding='utf-8')
