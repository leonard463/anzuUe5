from __future__ import annotations
from math import *
from collections import defaultdict
from pathlib import Path
import json, struct

X=(1.,0.,0.)
Y=(0.,1.,0.)
Z=(0.,0.,1.)
O=(0.,0.,0.)
def add(a,b):return a[0]+b[0],a[1]+b[1],a[2]+b[2]
def sub(a,b):return a[0]-b[0],a[1]-b[1],a[2]-b[2]
def mul(a,k):return (a[0]*k,a[1]*k,a[2]*k)
def move(a,b,k):return a[0]+b[0]*k,a[1]+b[1]*k,a[2]+b[2]*k
def blend(a,b,t):return move(a,sub(b,a),t)
def dot(a,b):return a[0]*b[0]+a[1]*b[1]+a[2]*b[2]
def cross(a,b):return a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]
def unit(a):return mul(a,1/max(1e-10,sqrt(dot(a,a))))
def axis(yaw):return cos(radians(yaw)),sin(radians(yaw)),0.
def face_angle(a):return degrees(atan2(a[1],a[0]))
def lin(a,b,t):return a+(b-a)*t
def sat(t):return min(1.,max(0.,t))
def ease(a,b,t):
    t=sat((t-a)/(b-a))
    return t*t*(3-2*t)
def flat(a):return a[0],a[1],0.
def at(a,h):return a[0],a[1],h
def plane_uv(v,n,sz=1):
    if abs(n[2])>.72:return v[0]*sz,v[1]*sz
    return (v[1] if abs(n[0])>abs(n[1]) else v[0])*sz,v[2]*sz
def around(n):
    u=unit(cross(Z if abs(n[2])<.985 else Y,n))
    return u,cross(n,u)

class Mesh:
    def __init__(self,name,collision=False):
        self.name='SM_Yamate_'+name
        self.vertices=bytearray()
        self.faces=defaultdict(bytearray)
        self.collision=collision
    def vertex(self,p,n,uv,tint=0xffffffff):
        i=len(self.vertices)//36
        self.vertices.extend(struct.pack('<8fI',p[1],p[2],p[0],n[1],n[2],n[0],uv[0],uv[1],tint))
        return i
    def face(self,material,points,normal=None,uv=None,normals=None,tint=0xffffffff,scale=1.):
        a=points[0]
        raw=cross(sub(points[1],a),sub(points[2],a))
        if dot(raw,raw)<1e-20:
            if len(points)==4:self.face(material,[points[j] for j in (0,2,3)],normal, None if uv is None else [uv[j] for j in (0,2,3)],scale=scale)
            return
        reverse=normal is not None and dot(raw,normal)<0
        n=unit(mul(raw,-1) if reverse else raw)
        first=len(self.vertices)//36
        for i,p in enumerate(points):
            self.vertex(p,normals[i] if normals else n,uv[i] if uv is not None else plane_uv(p,n,scale),tint)
        if material in (86,171) and n[2]>.8 and self.name.startswith('SM_Yamate_House_') and max(p[2]for p in points)<.35:material=77
        out=self.faces[material]
        for i in range(2,len(points)):
            b,c=first+i-1,first+i
            out.extend(struct.pack('<3I',first,c,b) if reverse else struct.pack('<3I',first,b,c))
    def box(self,m,c,size,yaw=0,axes=None):
        if min(size)<.00001:return
        if axes is None:
            f=axis(yaw)
            axes=(f,(-f[1],f[0],0.),Z)
        h=[mul(v,s*.5) for v,s in zip(axes,size)]
        for j in range(3):
            u,v=h[(j+1)%3],h[(j+2)%3]
            for s in (-1,1):
                a=move(c,h[j],s)
                self.face(m,[sub(sub(a,u),v),sub(add(a,u),v),add(add(a,u),v),add(sub(a,u),v)],mul(axes[j],s))
    def beam(self,m,a,b,w,h=None,up=Z):
        d=sub(b,a)
        if dot(d,d)<1e-10:return
        n=unit(d)
        v=unit(cross(up,n)) if abs(dot(n,up))<.999 else around(n)[0]
        self.box(m,blend(a,b,.5),(sqrt(dot(d,d)),w,h or w),axes=(n,v,cross(n,v)))
    def tube(self,m,a,b,r,k=8,r2=None,caps=True):
        d=sub(b,a)
        if dot(d,d)<1e-10:return
        z=unit(d)
        x,y=around(z)
        r2=r if r2 is None else r2
        ns=[add(mul(x,cos(i*tau/k)),mul(y,sin(i*tau/k))) for i in range(k)]
        lo=[move(a,n,r) for n in ns]
        hi=[move(b,n,r2) for n in ns]
        ln=sqrt(dot(d,d))
        norm=[unit(move(n,z,(r-r2)/ln)) for n in ns]
        for j in range(k):
            i=(j+1)%k
            u=j*tau*r/k
            v=(j+1)*tau*r/k
            self.face(m,[lo[j],lo[i],hi[i],hi[j]],ns[j],[(u,0),(v,0),(v,ln),(u,ln)],[norm[j],norm[i],norm[i],norm[j]])
        if caps:
            self.face(m,lo,mul(z,-1))
            self.face(m,hi,z)
    def wire(self,m,line,r,k=7):
        for a,b in zip(line,line[1:]):self.tube(m,a,b,r,k,caps=False)
    def stitch(self,m,a,b,hint,loop=False,smooth=False):
        for i in range(len(a)-(0 if loop else 1)):
            j=(i+1)%len(a)
            ns=[hint[i],hint[j],hint[j],hint[i]] if smooth else None
            self.face(m,[a[i],a[j],b[j],b[i]],hint[i] if smooth else hint,normals=ns)
    def roundbox(self,m,c,size,r=.012,yaw=0,steps=3):
        f=axis(yaw)
        v=(-f[1],f[0],0)
        hx,hy,hz=[t/2 for t in size]
        r=min(hx*.95,hy*.95,hz*.95,r)
        outline=[]
        for j,(a,b) in enumerate(((1,1),(-1,1),(-1,-1),(1,-1))):
            e=move(move(c,f,a*(hx-r)),v,b*(hy-r))
            for i in range(steps+1):
                t=(j+i/steps)*pi*.5
                outline.append((e,add(mul(f,cos(t)),mul(v,sin(t)))))
        prev=None
        for s in [-1,1]:
            for j in range(steps+1):
                ang=(-pi/2+j*pi/(2*steps)) if s<0 else (j*pi/(2*steps))
                pts=[move(move(p,n,r*cos(ang)),Z,s*(hz-r)+r*sin(ang)) for p,n in outline]
                norm=[add(mul(n,cos(ang)),mul(Z,sin(ang))) for _,n in outline]
                if prev:
                    for i in range(len(pts)):
                        b=(i+1)%len(pts)
                        self.face(m,[prev[i],prev[b],pts[b],pts[i]],add(norm[i],pn[i]),normals=[pn[i],pn[b],norm[b],norm[i]])
                if (s<0 and j==0) or (s>0 and j==steps):
                    self.face(m,pts,mul(Z,s))
                prev,pn=pts,norm
    def export(self,kit):
        if not self.faces:return
        label=self.name
        assert label not in kit.keys,label
        kit.keys.add(label)
        sections=[len(q)//4 for q in self.faces.values()]
        with (kit.folder/(label+'.anz')).open('wb') as f:
            f.write(struct.pack('<4i',len(self.vertices)//36,sum(sections),0,0))
            f.write(self.vertices)
            for q in self.faces.values():f.write(q)
        i=len(kit.meshes)
        kit.meshes.append(dict(label=label,file='../../Intermediate/YamatePlan/'+label+'.anz',sections=sections,skin=False))
        slots=[int(m) if isinstance(m,int) else kit.coats[m][0] for m in self.faces]
        kit.finishes[label]=[m if isinstance(m,str) else '' for m in self.faces]
        kit.nodes.append(dict(mesh=i,slots=slots,paint=kit.finishes[label],colliders=[dict(mesh=i)] if self.collision else []))
        kit.solids[label]=self.collision

class Kit:
    def __init__(self,root):
        self.root=root
        self.folder=root/'Intermediate/YamatePlan'
        self.folder.mkdir(parents=True,exist_ok=True)
        self.meshes=[]
        self.nodes=[]
        self.keys=set()
        self.groups=defaultdict(list)
        self.retire=[]
        self.seats=[]
        self.coats={}
        self.finishes={}
        self.solids={}
        self.boxes=[]
        self.hedges=[]
        self.stops=[]
        self.roads=[]
        self.motors={}
        self.traffic=[]
        self.lanes=[]
    def palette(self,key,base,color,rough,metal=0):
        self.coats[key]=[base,*color,rough,metal]
        return key
    def put(self,model,p=O,yaw=0,scale=1,range_m=220,shadow=True,slot=None,pitch=0,roll=0):
        if isinstance(scale,(float,int)):scale=(scale,)*3
        if isinstance(model,Mesh):
            model.export(self)
            model=model.name
        if isinstance(model,str) and not model.startswith('SM_'):model='SM_Yamate_'+model
        self.groups[model,range_m,shadow,slot].append([round(float(v),5)for v in (*p,yaw,*scale,pitch,roll)])
    def block(self,p,size,yaw=0):
        self.boxes.append([round(k,4) for k in (*p,*size,yaw)])
    def save(self):
        groups=[]
        for (model,d,shadow,slot),frames in self.groups.items():
            assert isinstance(model,int) or model in self.keys or model.startswith('SM_Atelier_'),model
            overrides=[] if slot is None else [str(slot)]
            groups.append(dict(asset=str(model),casts=bool(shadow),distance=d,solid=self.solids.get(model,False),finish=overrides,items=frames))
        result=dict(retire=self.retire,library=sorted(self.keys),groups=groups,boxes=self.boxes,seats=self.seats,coats=self.coats,hedges=self.hedges,stops=self.stops,streets=self.roads,motors=self.motors,traffic=self.traffic,lanes=self.lanes)
        (self.folder/'kit.json').write_text(json.dumps(dict(meshes=self.meshes,nodes=self.nodes),separators=(',',':')),encoding='utf-8')
        (self.folder/'Yamate.json').write_text(json.dumps(result,separators=(',',':'),allow_nan=False),encoding='utf-8')
        print(f"{len(self.meshes)} meshes, {sum(sum(m['sections'])//3 for m in self.meshes):,} triangles, {len(groups)} groups, {sum(map(len,self.groups.values())):,} instances, {len(self.seats)} seats, {len(self.boxes)} collision volumes")
