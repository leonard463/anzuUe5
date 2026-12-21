"""Blender --background --factory-startup --disable-autoexec -P Tools/ImportAnzBody.py -- <zip> <ANZ_06_10>"""
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from mathutils.geometry import barycentric_transform
import copy
import json
from pathlib import Path
import struct
import sys
import tempfile
import zipfile

import bpy
import numpy as np

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from Tailor import data, vertex, influence

path = data / 'scene.json'
scene = json.loads(path.read_text(encoding='utf-8-sig'))
avatar = [n for n in scene['nodes'] if n['group']=='Avatar' and n['mesh']>=0]
body_slots = sorted([n for n in avatar if n['tag'] in (1,28)],key=lambda n:n['mesh'])
uniform = {n['tag']:n for n in avatar if n['outfit']==1}
bones = []
for b in scene['bones']:
    pos = np.array([b['offset'][c] for c in 'xyz'])
    bones.append(pos + (bones[b['parent']] if b['parent']>=0 else 0))
bones = np.asarray(bones)
scale = 1.29246
offset = np.array([0.,.108,-.03501])

def to_game(xyz):
    return xyz[..., [0,2,1]] * scale + offset

def groups():
    table = dict(Hips=4,Spine=125,Chest=126,Neck=127,head=128,aim_shoulder=126,xxxxxx=4)
    table['bell deform'] = 125
    for side,base,leg in [('L',211,5),('R',232,9)]:
        for j,label in enumerate(['Shoulder','UpperArm','UpperArm_deform','LowerArm','wst_deform','Hand']):
            table[label+('_' if 'deform' in label else '.')+side] = base+j
        table['UpperArm.'+side+'.002'] = base+1
        for i,finger in enumerate(['Thumb','Index','Middle','Ring','Little']):
            for j,link in enumerate(['Proximal','Intermediate','Distal']):
                table[finger+link+'.'+side] = base+6+i*3+j
        for i,label in enumerate(['UpperLeg','LowerLeg','Foot','Toe']):
            table[label+'.'+side] = leg+i
        table['bottom_deform_'+side] = 4
        for ext,which in [('',leg),('.001',leg+1),('.002',leg)]:
            table['leg_deform_'+side+ext] = which
    return table

def skirt_weights(p):
    # Map the eight Blender skirt chains to the fourteen support chains of the motion clips.
    angles = np.array([0.,.56,1.025,1.40,1.75,2.15,2.58,np.pi])
    chains = np.array([15,20,25,30,35,40,45,51,56,61,66,71,76,81,15])
    a = np.arctan2(p[:,0],-p[:,2]-.005)
    u = np.interp(abs(a),angles,np.arange(8))
    u = np.where(a<0,14-u,u)%14
    k = np.floor(u).astype(int)
    t = u-k
    z = np.clip((.918-p[:,1])/.106,0,1)
    root = np.clip((p[:,1]-.931)/.044,0,1)
    w = np.zeros((len(p),len(bones)))
    w[:,4] = root
    for col,frac in [(k,1-t),(k+1,t)]:
        for j,blend in [(0,1-z),(1,z)]:
            w[np.arange(len(p)),chains[col]+j] = (1-root)*frac*blend
    return w

def bind(ob,p):
    table = groups()
    names = [g.name for g in ob.vertex_groups]
    weights = np.zeros((len(p),len(bones)))
    support = np.zeros(len(p))
    for v in ob.data.vertices:
        for g in v.groups:
            name = names[g.group]
            if name.startswith('skirt_xn'):
                support[v.index] += g.weight
            elif name.startswith(('Breast_','LIB_CHEST')):
                weights[v.index,126] += g.weight
            elif name in table:
                weights[v.index,table[name]] += g.weight
    if ob.name=='uniform_skirt':
        weights = skirt_weights(p)
    elif np.any(support):
        weights += skirt_weights(p)*support[:,None]
    if ob.name=='shose':
        weights[:] = 0
        weights[:,7] = 1
    empty = weights.sum(1)<1.e-7
    fallback = np.where(p[:,1]>.98,126,4)
    weights[empty,fallback[empty]] = 1
    joint = np.argsort(-weights,axis=1,kind='stable')[:,:4]
    w = np.take_along_axis(weights,joint,axis=1)
    w /= w.sum(1,keepdims=True)
    sk = np.zeros(len(p),dtype=influence)
    sk['j'],sk['w'] = joint,w
    return sk

def pose(arm,p,sk):
    rest = p.copy()
    for side,start in [('L',212),('R',233)]:
        def bone(key):
            return to_game(np.array(arm.matrix_world @ arm.data.bones[key+'.'+side].head_local))
        pivot = bone('UpperArm')
        a = bone('Hand')-pivot
        b = bones[start+4]-bones[start]
        theta = np.arctan2(b[1],b[0])-np.arctan2(a[1],a[0])
        c,s = np.cos(theta),np.sin(theta)
        arm_mask = (sk['j']>=start)&(sk['j']<=start+19)
        alpha = (sk['w']*arm_mask).sum(1)
        moved = (rest[:,:2]-pivot[:2]) @ np.array([[c,s],[-s,c]]) + bones[start,:2]
        p[:,:2] += (moved-rest[:,:2])*alpha[:,None]

def surface(name,graph=None,reference=False,source_ids=None):
    ob = bpy.data.objects[name]
    if graph is not None:
        ob = ob.evaluated_get(graph)
    m = ob.data
    xyz = np.asarray([v.co[:] for v in m.vertices])
    trans = np.array(ob.matrix_world)
    p = to_game(xyz @ trans[:3,:3].T + trans[:3,3])
    if reference:
        sk = np.zeros(len(p),dtype=influence)
    else:
        sk = bind(ob,p)
        pose(bpy.data.objects['Armature'],p,sk)
    m.calc_loop_triangles()
    loop = np.asarray([l.vertex_index for l in m.loops])
    tris = np.asarray([t.loops[:] for t in m.loop_triangles])[:,[0,2,1]]
    uv = np.asarray([v.uv[:] for v in m.uv_layers.active.data])
    # Split only UV and normal seams. The body is partitioned after this calculation.
    split = np.array([x.vector[:] for x in m.corner_normals]).round(4) if name not in ('body','anz.001') and not reference else np.zeros((len(loop),1))
    _,take,inv = np.unique(np.column_stack((loop,uv,split)),axis=0,return_index=True,return_inverse=True)
    ids = loop[take]
    if source_ids is not None:
        source_ids.append(ids)
    tri = inv.ravel()[tris]
    v = np.zeros(len(ids),dtype=vertex)
    v['p'],v['uv'],v['col'] = p[ids],uv[take],255
    _,smooth = np.unique(np.column_stack((ids,split[take])),axis=0,return_inverse=True)
    smooth = smooth.ravel()
    q = p[ids][tri]
    area = np.cross(q[:,1]-q[:,0],q[:,2]-q[:,0])
    normal = np.zeros((len(ids),3))
    for i in range(3):
        np.add.at(normal,smooth[tri[:,i]],area)
    n = normal[smooth]
    mag = np.linalg.norm(n,axis=1)
    n[mag<1.e-12] = (0,1,0)
    v['n'] = n/np.linalg.norm(n,axis=1)[:,None]
    sk = sk[ids]
    if name=='shose':
        mirror = v.copy()
        mirror['p'][:,0] *= -1
        mirror['n'][:,0] *= -1
        other = sk.copy()
        other['j'][:,0] = 11
        tri = np.concatenate((tri,tri[:,::-1]+len(v)))
        v,sk = np.r_[v,mirror],np.r_[sk,other]
    return v,sk,tri

def write(node,label,v,sk,tri):
    ids,idx = np.unique(tri,return_inverse=True)
    idx = idx.ravel().astype('<i4')
    mesh = scene['meshes'][node['mesh']]
    mesh.update(label=label,vertices=len(ids),indices=idx.size,morphs=0,skin=True,color=False,sections=[idx.size])
    node['label'] = label
    with (data/mesh['file']).open('wb') as stream:
        stream.write(struct.pack('<4i',len(ids),len(idx),1,0))
        v[ids].tofile(stream)
        idx.tofile(stream)
        sk[ids].tofile(stream)

def read_piece(node):
    with (data/scene['meshes'][node['mesh']]['file']).open('rb') as stream:
        nv,ni,_,_ = struct.unpack('<4i',stream.read(16))
        v = np.fromfile(stream,vertex,nv)
        tri = np.fromfile(stream,'<i4',ni).reshape(-1,3)
        sk = np.fromfile(stream,influence,nv)
    return v,sk,tri

def remove_bow_backing():
    node = next(n for n in avatar if n['tag']==9)
    v,sk,tri = read_piece(node)
    _,index = np.unique(np.round(v['p'],6),axis=0,return_inverse=True)
    index = index.ravel()
    ids = np.arange(index.max()+1)
    t = index[tri]
    while True:
        old = ids.copy()
        low = ids[t].min(1)
        for k in range(3):
            np.minimum.at(ids,t[:,k],low)
        ids = ids[ids]
        if np.array_equal(ids,old):
            break
    labels = ids[index]
    keep = np.ones(len(v),bool)
    for key in np.unique(labels):
        mask = labels==key
        p = v['p'][mask]*100
        spans = np.linalg.svd(p-p.mean(0),compute_uv=False)/np.sqrt(len(p))
        if (len(p)>1000 and np.min(abs(p[:,0]))>.72 and p[:,2].max()<-3.9
            and p[:,1].min()>119 and spans[-1]<.24 and np.median(v['col'][mask,:3])>170):
            keep[mask] = False
    if not keep.all():
        write(node,'AliceCollar',v,sk,tri[keep[tri].all(1)])

class Projection:
    def __init__(self,part):
        v,self.sk,self.tri = part
        self.xyz = [Vector(p) for p in v['p']]
        self.uv = [Vector((u,t,0.)) for u,t in v['uv']]
        self.mesh = BVHTree.FromPolygons(self.xyz,self.tri.tolist(),all_triangles=True)

    def nearest(self,p):
        q,n,k,_ = self.mesh.find_nearest(Vector(p))
        a,b,c = self.tri[k]
        return q,n,(a,b,c),(self.xyz[a],self.xyz[b],self.xyz[c])

def bind_layer(layer,body,guide=None,alpha=None):
    v,sk,tri = layer
    for i,row in enumerate(v):
        p = Vector(row['p'])
        q,n,ids,face = body.nearest(p)
        weights = barycentric_transform(q,*face,Vector((1,0,0)),Vector((0,1,0)),Vector((0,0,1)))
        influences = {}
        for j,fac in zip(ids,weights):
            for bone,wt in zip(body.sk['j'][j],body.sk['w'][j]):
                if wt>0 and fac>0:
                    influences[bone] = influences.get(bone,0.)+float(wt)*fac
        top = sorted(influences.items(),key=lambda x:-x[1])[:4]
        sk['j'][i] = 0
        sk['w'][i] = 0
        sk['j'][i,:len(top)],sk['w'][i,:len(top)] = zip(*top)
        sk['w'][i] /= sk['w'][i].sum()
        clearance = .0013 if .42<p.y<.56 else .00085
        gap = (p-q).dot(n)
        if gap<clearance:
            row['p'] = p+n*min(.0032,clearance-gap)
        if guide is not None:
            hit,_,indices,face = guide.nearest(p)
            u,t,_ = barycentric_transform(hit,*face,*(guide.uv[j] for j in indices))
            x = min(alpha.shape[1]-1,max(0,int(alpha.shape[1]*u)))
            y = min(alpha.shape[0]-1,max(0,int(alpha.shape[0]*t)))
            row['col'][3] = round(255*float(alpha[y,x]))
    return v,sk,tri

def import_body():
    v,sk,tri = surface('body')
    center = v['p'][tri].mean(1)
    lower = (center[:,1]<.877)&(abs(center[:,0])<.18)
    arms = ~lower & (abs(center[:,0])>=.166)
    parts = [('AnzBodyLegs',lower),('AnzBodyArms',arms),('AnzBodyTorso',~(lower|arms))]
    material = scene['materials'][body_slots[0]['mat']]
    for node,(label,mask) in zip(body_slots,parts,strict=True):
        node.update(tag=1,outfit=-1)
        scene['materials'][node['mat']] = dict(copy.deepcopy(material),label=label)
        write(node,label,v,sk,tri[mask])

def import_school():
    global scale
    scale = .25
    bpy.data.objects['Armature'].data.pose_position='REST'
    for obj in bpy.data.objects:
        if obj.type=='MESH':
            for mod in obj.modifiers:
                if mod.type in ('CLOTH','NODES','COLLISION','MIRROR'):
                    mod.show_viewport=False
    graph = bpy.context.evaluated_depsgraph_get()
    for tag,name in [(21,'uniform_inner'),(22,'uniform_outter'),(23,'uniform_skirt'),(24,'hat'),
                     (25,'anz.001'),(26,'shose'),(27,'pance')]:
        write(uniform[tag],'AnzMMD_'+name,*surface(name,graph))

def import_knit(folder):
    global scale,offset
    scale,offset = 1.,np.zeros(3)
    bpy.ops.wm.open_mainfile(filepath=str(folder/'ANZ.blend'),load_ui=False,use_scripts=False)
    socks = next(o for o in bpy.data.objects if o.type=='MESH' and o.name.startswith('12 ·'))
    guide = surface(socks.name,reference=True)
    backing = Projection(read_piece(body_slots[0]))
    uv_layer = Projection(guide)
    texture = folder/'textures'/'White20D_2K.png'
    image = bpy.data.images.load(str(texture),check_existing=False)
    width,height = image.size
    pixels = np.empty(width*height*4,dtype=np.float32)
    image.pixels.foreach_get(pixels)
    alpha = pixels.reshape(height,width,4)[:,:,3]
    alice = next(n for n in avatar if n['tag']==12)
    write(alice,'AnzWhite20D',*bind_layer(guide,backing))
    write(uniform[25],'AnzMMD_anz.001',*bind_layer(read_piece(uniform[25]),backing,uv_layer,alpha))
    scene['meshes'][uniform[25]['mesh']]['color'] = True
    scene['materials'][alice['mat']]['albedo']='Textures/White20D_2K.png'
    (data/'Textures'/'White20D_2K.png').write_bytes(texture.read_bytes())

if __name__ == '__main__':
    args = sys.argv[sys.argv.index('--')+1:]
    archive,reference = (Path(arg).resolve() for arg in args[:2])
    with tempfile.TemporaryDirectory(prefix='AnzImport_') as temp,zipfile.ZipFile(archive) as z:
        bpy.ops.wm.open_mainfile(filepath=z.extract('anz_normal.blend',temp),load_ui=False,use_scripts=False)
        import_body()
        bpy.ops.wm.open_mainfile(filepath=z.extract('anz_mmd_ver.blend',temp),load_ui=False,use_scripts=False)
        import_school()
        for name,index in [('body',71),('fuku',75),('shose_BC',76)]:
            (data/'Textures'/f'{index:04d}.png').write_bytes(z.read('textures/'+name+'.png'))
    import_knit(reference)
    remove_bow_backing()
    path.write_text(json.dumps(scene,ensure_ascii=False,separators=(',',':')),encoding='utf-8')
    print('AnzBody import complete',flush=True)
