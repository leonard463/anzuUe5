from pathlib import Path
import json
import struct
import numpy as np

root = Path(__file__).resolve().parents[1]
data = root / 'Content' / 'AnzuData'
last = root / 'Art' / 'SockLast.json'
vertex = np.dtype([('p','<3f4'), ('n','<3f4'), ('uv','<2f4'), ('col','4u1')])
influence = np.dtype([('j','<4u2'), ('w','<4f4')])
columns = 64
angle = np.linspace(-np.pi, np.pi, columns, endpoint=False)
cs, sn = np.cos(angle), np.sin(angle)

def ease(a, b, v):
    x = np.clip((v-a)/(b-a), 0, 1)
    return x*x*(3-2*x)

def curve(keys, values, x):
    k = np.asarray(keys)
    v = np.asarray(values)
    slope = np.gradient(v, k, axis=0)
    i = np.clip(np.searchsorted(k, x)-1, 0, len(k)-2)
    span = k[i+1]-k[i]
    t = (x-k[i])/span
    return v[i]+(v[i+1]-v[i])*t*t*(3-2*t)+span*t*(1-t)*((1-t)*slope[i]-t*slope[i+1])

def sections(mesh, levels, side, skin=False):
    with (data / mesh['file']).open('rb') as stream:
        count, size, _, _ = struct.unpack('<4i',stream.read(16))
        p = np.fromfile(stream,vertex,count)['p'].astype(float)*100
        f = np.fromfile(stream,'<i4',size).reshape(-1,3)
        sk = np.fromfile(stream,influence,count)
    p[:,0] *= side
    joints = np.arange(5 if side==1 else 9, 8 if side==1 else 12)
    weights = (sk['w'][:,:,None]*(sk['j'][:,:,None]==joints)).sum(1)
    edges = np.unique(np.sort(np.concatenate([f[:,[0,1]],f[:,[1,2]],f[:,[2,0]]]),axis=1),axis=0)
    edges = edges[np.all(p[edges,0]>0,axis=1)]
    a,b = np.column_stack((p,weights))[edges].transpose(1,0,2)
    record = []
    for h in levels:
        cut = (a[:,1]<=h) != (b[:,1]<=h)
        q = a[cut]+(b[cut]-a[cut])*((h-a[cut,1])/(b[cut,1]-a[cut,1]))[:,None]
        center = (q[:,:3].min(0)+q[:,:3].max(0))*.5
        offsets = q[:,:3]-center
        phase = np.arctan2(offsets[:,0],-offsets[:,2])
        radius = np.linalg.norm(offsets,axis=1)
        if skin:
            values = np.interp(angle,phase,radius,period=2*np.pi)
            values = .5*values+.25*(np.roll(values,1)+np.roll(values,-1))
            record.append([center[0],center[2],*values])
        else:
            mat = np.stack([np.ones_like(phase)]+[fn(k*phase) for k in range(1,7) for fn in (np.cos,np.sin)],1)
            coeff = np.linalg.lstsq(mat,np.column_stack((radius,q[:,3:5])),rcond=None)[0]
            record.append([h,center[0],center[2],*coeff.T.ravel()])
    return np.round(record,5)

def lower_leg(mesh):
    if not last.exists():
        levels = [12,13,14,15,16,17,19,21,24,27,30,33,36,39,41,43,45,46,47,48,49,50,51,52,53,54,56,58,60,62,63,65]
        measured = sections(mesh,levels,1)
        last.write_text('[\n'+',\n'.join(json.dumps(row.tolist(),separators=(',',':')) for row in measured)+'\n]\n',encoding='utf-8')
    return np.asarray(json.loads(last.read_text(encoding='utf-8')))

def foot():
    guides = np.array([
        [4.38,.60,5.61,-15.48,4.85,-15.48],
        [4.62,1.17,5.82,-15.31,4.55,-15.31],
        [4.87,1.63,6.00,-14.97,4.20,-14.97],
        [5.25,2.23,6.35,-14.03,3.66,-14.03],
        [5.61,2.92,6.73,-13.00,3.46,-13.00],
        [5.91,3.36,7.11,-12.00,3.42,-12.00],
        [6.05,3.60,7.46,-11.00,3.40,-11.00],
        [6.06,3.72,7.80,-10.00,3.45,-10.00],
        [6.12,3.73,8.14,-9.00,3.53,-9.00],
        [6.20,3.61,8.70,-8.00,3.65,-8.00],
        [6.26,3.36,9.23,-7.00,3.88,-6.35],
        [6.29,3.13,9.76,-6.00,4.17,-4.86],
        [6.21,3.02,10.30,-5.08,4.42,-3.00],
        [6.12,2.95,10.70,-4.40,4.37,-1.18],
        [6.04,2.88,11.03,-3.98,4.10,.92],
        [5.96,2.79,11.40,-3.57,4.48,3.12],
        [5.91,2.71,11.82,-3.26,5.74,4.14],
        [5.85,2.65,12.20,-3.00,7.18,4.25],
        [5.82,2.60,12.54,-2.84,8.90,3.91],
        [5.77,2.51,12.88,-2.73,10.62,3.64],
        [5.72,2.43,13.19,-2.66,11.97,3.49],
        [5.67,2.36,13.54,-2.56,13.05,3.38],
        [5.63,2.31,14.00,-2.50,14.00,3.30]])
    def signed_power(v,p):
        return np.sign(v)*np.abs(v)**p
    for t in np.arange(0,len(guides)-1,.5):
        x,r,yt,zt,yb,zb = curve(np.arange(len(guides)),guides,t)
        squareness = 1-.15*ease(0,4,t)*(1-ease(11,19,t))
        h = (1+signed_power(cs,squareness))*.5
        arch = np.exp(-((t-13)/2.8)**2)*np.maximum(-sn,0)*np.maximum(-cs,0)
        pos = np.stack((x+r*signed_power(sn,squareness),yb+(yt-yb)*h+.56*arch,zb+(zt-zb)*h),1)
        yield pos, ease(9.4,16.4,pos[:,1]), np.zeros(columns)

def stocking(profile, body, side, school):
    edge = 66.69 if school else 74.85
    width = 2.05 if school else 2.25
    thigh_levels = np.linspace(60.,edge+.12,32)
    thigh = sections(body,thigh_levels,side,True)
    basis = np.stack([np.ones_like(angle)]+[fn(k*angle) for k in range(1,7) for fn in (np.cos,np.sin)])
    def sample(h):
        row = curve(profile[:,0],profile,h)
        r,hip,shin = row[3:].reshape(3,-1)@basis
        return np.stack((row[1]+sn*r,row[2]-cs*r),1), hip, shin
    def upper(h):
        x,z,*r = curve(thigh_levels,thigh,h)
        return np.stack((x+sn*r,z-cs*r),1)
    radial = np.stack((sn,-cs),1)
    shoulder = upper(60.)
    delta = shoulder-sample(60.)[0]
    rows = list(foot())
    rings = list(np.arange(14,19,.25))+list(np.arange(19,43,.85))+list(np.arange(43,54,.34))
    rings += list(np.arange(54,edge-5.7,.56))
    rings += [edge-i for i in (5.6,5.12,4.64,4.16,3.68,3.24,2.88,2.59,width+.18,width+.07,width,
                               width-.08,width-.2,1.60,1.35,1.10,.85,.60,.39,.24,.14,.065,.01)]
    for h in sorted(set(rings)):
        pos,hip,shin = sample(min(h,60.))
        if h>=60.:
            pos = upper(h)
        else:
            pos += delta*ease(53,60.,h)
        depth = edge-h
        band = ease(width+.12,width-.16,depth)
        ease_cm = (.045 if school else .053)+.064*ease(60,64,h)
        ease_cm += band*(.073 if school else .085)
        ease_cm -= .026*np.exp(-((depth-width-.10)/.08)**2)
        ease_cm += .023*np.exp(-((depth-width+.08)/.08)**2)
        ease_cm += .022*np.exp(-((depth-.20)/.10)**2)
        ease_cm -= .035*ease(.14,0,depth)
        relief = np.zeros(columns)
        phase = np.sin(2*angle+.24*side)
        for y,amp,scale,skew in [(14.5,.051,.23,.20),(15.34,.043,.25,.14),(16.27,.026,.29,.03)]:
            d = (h-y-skew*phase-.22*sn*side)/scale
            relief += amp*(np.exp(-d*d)-.48*np.exp(-(d-1.34)**2))*(.48+.48*cs)
        for y,amp in [(47.6,.029),(48.9,.035),(50.24,.021)]:
            d = (h-y-.53*sn-.21*phase)/.43
            relief += amp*np.maximum(-cs,0)**2*(np.exp(-d*d)-.38*np.exp(-(d+1.48)**2))
        pos += radial*(ease_cm+relief)[:,None]
        coords = np.column_stack((pos[:,0],np.full(columns,h),pos[:,1]))
        rows.append((coords,shin,hip))
    for h,d in [(edge+.034,.125),(edge+.045,.057),(edge+.022,-.009),(edge-.048,-.082),(edge-.19,-.105)]:
        pos = upper(h)+radial*d
        rows.append((np.column_stack((pos[:,0],np.full(columns,h),pos[:,1])),np.zeros(columns),np.ones(columns)))
    p,shin,hip = (np.asarray(x) for x in zip(*rows))
    p[:,:,0] *= side
    count = len(p)
    around = np.roll(p,-1,axis=1)-np.roll(p,1,axis=1)
    normal = side*np.cross(np.gradient(p,axis=0),around)
    normal /= np.maximum(1e-9,np.linalg.norm(normal,axis=2,keepdims=True))
    v = np.zeros((count,columns+1),dtype=vertex)
    sk = np.zeros(v.shape,dtype=influence)
    v['p'][:,:-1] = p*.01
    v['n'][:,:-1] = normal
    v['col'] = 255
    run = np.r_[0,np.cumsum(np.linalg.norm(np.diff(p.mean(1),axis=0),axis=1))]
    v['uv'][:,:,1] = 1-(run-run[-6])[:,None]
    v['uv'][:,:,0] = np.linspace(0,36,columns+1)
    v['p'][:,-1] = v['p'][:,0]
    v['n'][:,-1] = v['n'][:,0]
    sk['j'][:,:,:3] = np.array([5,6,7])+(4 if side<0 else 0)
    w = np.clip(np.stack((hip,shin,1-shin-hip),axis=2),0,1)
    w[w<.001] = 0
    sk['w'][:,:-1,:3] = w/w.sum(axis=2,keepdims=True)
    sk[:,-1] = sk[:,0]
    a = np.arange(v.size).reshape(v.shape)[:-1,:-1].ravel()
    b = a+columns+1
    f = np.vstack((np.stack((a,b,a+1),1),np.stack((a+1,b,b+1),1)))
    tip = v[0,:1].copy()
    tip['p'] = [.0437*side,.0523,-.1558]
    tip['n'] = [0,0,-1]
    tip['uv'][:,0] = 18
    k = np.arange(columns)
    f = np.vstack((f,np.stack((np.full(columns,v.size),k,k+1),1)))
    if side<0:
        f = f[:,::-1]
    return np.r_[v.ravel(),tip],np.r_[sk.ravel(),sk[0,:1]],f

def tailor(scene):
    if any(m['label']=='AnzWhite20D' for m in scene['meshes']):
        return
    pieces = {(n['outfit'],n['tag']):scene['meshes'][n['mesh']] for n in scene['nodes']
              if n['group']=='Avatar' and n['mesh']>=0}
    legs = next((m for m in scene['meshes'] if m['label']=='AnzBodyLegs'),None)
    profile = lower_leg(pieces[0,12])
    for outfit,tag in ([(0,12)] if legs else [(0,12),(1,25)]):
        mesh = pieces[outfit,tag]
        a,b = (stocking(profile,legs or pieces[outfit,1],side,outfit==1) for side in (1,-1))
        v,sk = np.concatenate((a[0],b[0])),np.concatenate((a[1],b[1]))
        faces = np.concatenate((a[2],b[2]+len(a[0]))).astype('<i4')
        if mesh.get('color') and mesh['vertices']==len(v):
            with (data / mesh['file']).open('rb') as previous:
                previous.seek(16)
                v['col'] = np.fromfile(previous,vertex,len(v))['col']
        else:
            mesh['color'] = False
        mesh.update(vertices=len(v),indices=faces.size,sections=[faces.size])
        with (data / mesh['file']).open('wb') as stream:
            stream.write(struct.pack('<4i',len(v),faces.size,1,0))
            v.tofile(stream)
            faces.tofile(stream)
            sk.tofile(stream)

if __name__=='__main__':
    path = data/'scene.json'
    scene = json.loads(path.read_text(encoding='utf-8-sig'))
    tailor(scene)
    path.write_text(json.dumps(scene,ensure_ascii=False,separators=(',',':')),encoding='utf-8')
