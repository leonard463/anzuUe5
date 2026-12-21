"""Offline finite-difference shallow water and packed granite relief. Units are metres."""
import json
from pathlib import Path
import struct
import zlib
import numpy as np

ROOT = Path(__file__).resolve().parents[1]
ART = ROOT / 'Art/Surfaces'
DATA = ROOT / 'Content/AnzuData'

def pack(name, data):
    def chunk(tag, value):
        return struct.pack('>I',len(value))+tag+value+struct.pack('>I',zlib.crc32(tag+value))
    h,w,c = data.shape
    pix = np.uint8(np.clip(data*255+.5,0,255))
    raw = b''.join(b'\0'+row.tobytes() for row in pix)
    header = struct.pack('>IIBBBBB',w,h,8,6 if c==4 else 2,0,0,0)
    (ART/(name+'.png')).write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',header)+chunk(b'IDAT',zlib.compress(raw,5))+chunk(b'IEND',b''))
    print(name, data.shape, pix.mean((0,1)).round(2), pix.std((0,1)).round(2))

def bake():
    # Match the contour of the imported quatrefoil rather than a circular boundary.
    scene=json.loads((DATA/'scene.json').read_text(encoding='utf-8-sig'))
    pool=next(n for n in scene['nodes'] if n['label'].endswith('-pool'))
    buf=(DATA/scene['meshes'][pool['mesh']]['file']).read_bytes()
    verts=np.frombuffer(buf,'<f4',struct.unpack_from('<i',buf)[0]*9,offset=16).reshape(-1,9)
    px,py=verts[:,2]-4.4,verts[:,0]+16.8
    radii=np.zeros(320)
    np.maximum.at(radii,np.rint(np.arctan2(py,px)*320/(2*np.pi)).astype(int)%320,np.hypot(px,py))
    angles=np.where(radii>2.7)[0]
    n,dx,dt=256,7.36/256,1/96
    y,x=(np.indices((n,n),dtype=np.float32)+.5-n/2)*dx
    r=np.hypot(x,y)
    rim=np.interp(np.arctan2(y,x)*320/(2*np.pi),angles,radii[angles],period=320)
    wet=(r<rim)&(r>.565)
    # No-flux wall and pedestal. Long waves travel at sqrt(g * depth).
    c2=9.81*.243*(dt/dx)**2
    rng=np.random.default_rng(736)
    src=[]
    for j in range(47):
        a=(j+.5+rng.uniform(-.16,.16))*np.pi*2/47
        d=1.062+.364*rng.uniform(.76,1.19)
        dist2=(x-d*np.cos(a))**2+(y-d*np.sin(a))**2
        ys,xs=np.where(dist2<.018)
        pressure=np.exp(-dist2[ys,xs]/.0028)
        src.append((ys,xs,pressure,rng.uniform(0,6.28),rng.integers(7,19),rng.integers(19,32)))
    h=np.zeros_like(r)
    v=h.copy()
    bubbles=h.copy()
    atlas=np.zeros((2048,2048,4),np.float32)
    def other(q,step,axis):
        return np.where(np.roll(wet,step,axis),np.roll(q,step,axis),q)
    for step in range(256*4):
        lap=other(h,1,0)+other(h,-1,0)+other(h,1,1)+other(h,-1,1)-4*h
        v=(v+c2*lap)*.985
        t=step*(np.pi*2/256)
        bubbles*=.943
        for ys,xs,pressure,phase,f,g in src:
            force=np.sin(phase+t*f)+.64*np.cos(phase*3+t*g)
            v[ys,xs]+=.0022*pressure*force
            bubbles[ys,xs]+=.151*pressure*max(.05,force+.32)
        h=(h+v)*wet
        bubbles+=.126*(np.roll(bubbles,1,0)+np.roll(bubbles,-1,0)+np.roll(bubbles,1,1)+np.roll(bubbles,-1,1)-4*bubbles)
        if step>=768 and step%4==0:
            j=(step-768)//4
            sy,sx=np.gradient(h,dx)
            focus=1./np.clip(1.-.047*lap/(dx*dx),.36,2.)
            foam=np.clip(.98*bubbles+np.maximum(0,np.abs(v)-.0012)*47,0,1)
            tile=atlas[j//8*n:j//8*n+n,j%8*n:j%8*n+n]
            tile[:]=np.stack((.5+sx*1.32,.5+sy*1.32,foam,.33*focus),-1)
    pack('BasinImpulse',atlas)

def stone():
    rng=np.random.default_rng(410)
    n=2048
    def noise(cells):
        t=np.arange(n,dtype=np.float32)*(cells/n)
        i=t.astype(np.int32)
        u=t-i
        u=np.float32(u*u*(3-2*u))
        a=rng.standard_normal((cells,cells),dtype=np.float32)
        b=a[i,:]*(1-u[:,None])+a[(i+1)%cells,:]*u[:,None]
        return b[:,i]*(1-u)+b[:,(i+1)%cells]*u
    broad=noise(6)*.42+noise(17)*.27+noise(53)*.19+noise(152)*.12
    mineral=noise(354)*.47+noise(790)*.32+noise(1720)*.21
    pits=np.clip(-mineral*1.93-.95,0,1)
    height=.55+.16*broad+.095*mineral-.32*pits+.057*noise(965)
    sx=np.roll(height,-1,1)-np.roll(height,1,1)
    sy=np.roll(height,-1,0)-np.roll(height,1,0)
    pack('HonedAggregate',np.stack((.5-.72*sx,.5-.72*sy,height,.5+.34*broad+.4*mineral),-1))

def landscape():
    # Project root contacts onto the park soil. The input consists of merged trunks.
    scene=json.loads((DATA/'scene.json').read_text(encoding='utf-8-sig'))
    mesh=scene['meshes'][28]
    v=np.frombuffer((DATA/mesh['file']).read_bytes(),'<f4',mesh['vertices']*9,16).reshape(-1,9)
    v=v[v[:,1]<.80]
    x=np.rint((v[:,2]+99)*16).astype(int)
    y=np.rint((v[:,0]+51)*16).astype(int)
    roots=np.zeros((1024,2048),np.float32)
    roots[y,x]=1.
    def spread(a,r):
        for i in range(r):
            b=np.maximum(np.roll(a,1,0),np.roll(a,-1,0))
            c=np.maximum(np.roll(a,1,1),np.roll(a,-1,1))
            a=np.maximum(a,np.maximum(b,c)-1./r)
        return a
    def blur(a,n):
        for i in range(n):
            a=(a+np.roll(a,1,0)+np.roll(a,-1,0)+np.roll(a,1,1)+np.roll(a,-1,1))*.2
        return a
    pack('ParkRhizome',np.stack((blur(spread(roots,8),3),blur(spread(roots,23),18),blur(spread(roots,38),50)),-1))
    n=2048
    y,x=np.indices((512,n),dtype=np.float32)
    u=(y+.5)/512
    sheet=np.zeros((2048,n,4),np.float32)
    rng=np.random.default_rng(833)
    for j in range(4):
        profile=.44+.16*np.sin(np.pi*u)
        for line in ((.16,.84),(.10,.25,.75,.90),(.13,.19,.81,.87),(.08,.23,.5,.77,.92))[j]:
            profile-=.24*np.exp(-((u-line)/.016)**2)
            profile+=.093*np.exp(-((u-line-.028)/.017)**2)
        pores=rng.standard_normal((512,n),dtype=np.float32)
        grain=blur(pores,6)
        height=profile+.024*grain+.009*pores
        sy,sx=np.gradient(height)
        film=.75+.061*grain-.13*(1.-profile)+.064*np.sin(x*.01227+3.2*u)+.02*pores
        sheet[j*512:(j+1)*512]=np.stack((.5-sx*1.6,.5-sy*8.,film,profile),-1)
    pack('SashProfiles',sheet)

if __name__=='__main__':
    bake()
    stone()
    landscape()
