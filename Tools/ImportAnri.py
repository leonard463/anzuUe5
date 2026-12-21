"""Run in background Blender with the fitted Anri file open. No scene edits."""
import sys
import struct
import json
from pathlib import Path
import bpy
import numpy as np

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from Tailor import data, vertex, influence

dest = data / 'Anri'
dest.mkdir(exist_ok=True)
scene = json.loads((data / 'scene.json').read_text(encoding='utf-8-sig'))
manifest = dict(pieces=[], points=[])
scale = 1.29246
origin = np.array([0., .108, -.03501])
head = bpy.data.objects['head.004']
arm = bpy.data.objects['Armature']
bones = {'head':128, 'eye_l':132, 'eye_r':133, 'eye_l.001':132, 'eye_r.001':133}
# The two independent chains use joint indices outside the shared animation range.
for side in ('L','R'):
    for i in range(1,11):
        name = f'anri.tail.{i:02}.{side}'
        bones[name] = 300 + (10 if side == 'R' else 0) + i-1
        bone = arm.data.bones[name]
        for point in ([bone.head_local, bone.tail_local] if i==10 else [bone.head_local]):
            pos = np.array(arm.matrix_world @ point)[[0,2,1]] * scale + origin
            manifest['points'].append(dict(zip('xyz',pos.tolist())))

guides = json.loads(arm.data.get('anri_guides','[]'))
manifest['hairGuides'] = []
next_joint = 320
for guide in guides:
    names = guide.pop('bones')
    chain = [arm.data.bones[key] for key in names]
    points = []
    for key in names:
        bones[key] = next_joint
        next_joint += 1
    for p in [b.head_local for b in chain] + [chain[-1].tail_local]:
        pos = np.array(arm.matrix_world @ p)[[0,2,1]]*scale + origin
        points.append(dict(zip('xyz',pos.tolist())))
    manifest['hairGuides'].append(dict(**guide,points=points))

def bind(obj):
    skin = np.zeros(len(obj.data.vertices),influence)
    groups = {g.index:bones[g.name] for g in obj.vertex_groups if g.name in bones}
    for i,v in enumerate(obj.data.vertices):
        weights = {}
        for g in v.groups:
            if g.group in groups and g.weight>0.00001:
                joint = groups[g.group]
                weights[joint] = max(weights.get(joint,0),g.weight)
        links = sorted(weights.items(),key=lambda pair:-pair[1])[:4] or [(128,1.)]
        total = sum(w for j,w in links)
        for k,(j,w) in enumerate(links):
            skin['j'][i,k],skin['w'][i,k] = j,w/total
    return skin

def coords(seq):
    co = np.empty(len(seq)*3,'<f4')
    seq.foreach_get('co',co)
    return co.reshape(-1,3)

def convert(obj, part):
    m = obj.data
    m.calc_loop_triangles()
    transform = np.array(obj.matrix_world)
    linear = transform[:3,:3]
    src = coords(m.vertices)
    p = (src @ linear.T + transform[:3,3])[:,[0,2,1]]*scale + origin
    n = np.asarray([v.normal[:] for v in m.vertices]) @ np.linalg.inv(linear)
    n /= np.maximum(1e-7,np.linalg.norm(n,axis=1,keepdims=True))
    facial = part in ('face','eyes','mouth')
    indices = np.asarray([m.polygons[t.polygon_index].material_index for t in m.loop_triangles])
    selected = (indices>=4) if part=='eyes' else (indices<4 if facial else indices==0)
    order = [0,2,1] if np.linalg.det(linear)>0 else [0,1,2]
    loops = np.array([t.loops[:] for t in m.loop_triangles])[selected][:,order].ravel()
    verts = np.asarray([l.vertex_index for l in m.loops])[loops]
    slots = np.repeat(indices[selected],3)
    if facial:
        uv = np.array([l.uv[:] for l in next(layer for layer in m.uv_layers if layer.active_render).data])[loops]
        key = np.column_stack((verts,uv,slots))
    else:
        key = verts[:,None]
    _,take,tri = np.unique(key,axis=0,return_index=True,return_inverse=True)
    ids = verts[take]
    v = np.zeros(len(ids),vertex)
    v['p'],v['n'],v['col'] = p[ids],n[ids][:,[0,2,1]],255
    skin = bind(obj)[ids]
    deltas = []
    if facial:
        v['uv'] = uv[take]
        if part=='eyes':
            v['col'][:,0] = (slots[take]==4)*255
        keys = m.shape_keys.key_blocks if m.shape_keys else None
        for expr in (scene['expressions'] if part!='mouth' else []):
            k = keys['eye_><' if expr=='> <' else expr]
            delta = (coords(k.data)[ids]-coords(k.relative_key.data)[ids]) @ linear.T
            deltas.append(delta[:,[0,2,1]]*scale)
    elif part=='hair':
        # Retain the Blender tone map and the continuous per-strand flare coordinates.
        a = m.attributes
        tone = np.array([x.value for x in a['anri_tone'].data])[ids]
        tone += .13*(n[ids] @ [-.36,-.44,.823])
        tip = np.array([x.value for x in a['anri_tip'].data])[ids]
        flare = np.array([x.vector[:] for x in a['anri_flare'].data])[ids]
        v['uv'][:,0],v['uv'][:,1] = flare[:,0],1.-flare[:,1]
        v['col'][:,:3] = np.rint(255*np.clip(np.column_stack((tone,tip,flare[:,2])),0,1))
    else:
        v['col'][:,:3] = np.rint(np.array(m.materials[0].diffuse_color[:3])*255)
    return v,tri.ravel(),skin,deltas

def export(part,tag,material,objects):
    vertices,triangles,skins,morphs = [],[],[],[]
    start = 0
    for obj in objects:
        v,tri,sk,deltas = convert(obj,part)
        vertices.append(v)
        triangles.append(tri+start)
        skins.append(sk)
        if deltas:
            morphs.append(deltas)
        start += len(v)
    file = dest/(part+'.anz')
    with file.open('wb') as dst:
        ids = np.concatenate(triangles).astype('<i4')
        dst.write(struct.pack('<4i',start,ids.size,1,len(morphs[0]) if morphs else 0))
        np.concatenate(vertices).tofile(dst)
        ids.tofile(dst)
        np.concatenate(skins).tofile(dst)
        if morphs:
            np.concatenate(morphs,axis=1).astype('<f4').tofile(dst)
    desc = dict(tag=tag,label=part,file='Anri/'+file.name,outfit=-1)
    if isinstance(material,int):
        desc['mat'] = material
    else:
        desc['material'] = material
    manifest['pieces'].append(desc)
    print('Anri',part,start,'vertices',ids.size//3,'triangles',flush=True)

def ramp(mat):
    return [[e.position,*e.color[:3]] for e in mat.node_tree.nodes['Color Ramp'].color_ramp.elements]

hair = [o for o in bpy.data.objects if o.type=='MESH' and o.name.startswith('anri.Hair.')]
pins = [o for o in bpy.data.objects if o.type=='MESH' and o.name.startswith('anri.Ornament.')]
manifest['violet'] = ramp(hair[0].data.materials[0])
manifest['iris'] = ramp(head.data.materials[4])
manifest['pupil'] = list(head.data.materials[5].node_tree.nodes['Emission'].inputs[0].default_value[:3])
export('face',2,273,[head])
export('mouth',17,277,[bpy.data.objects['head.003']])
export('eyes',32,'M_AnriEyes',[head])
export('hair',33,'M_AnriHair',hair)
export('pins',34,'M_AnriPins',pins)
# Each character owns a full set of fitted meshes. Reuse the mapping to the
# game's animation skeleton, its fabric materials and its 20D coverage map.
import ImportAnzBody as tailor

def costume(label,tag,material,surface,mask=None):
    v,sk,tri = surface
    if mask is not None:
        tri = tri[mask]
    ids,tri = np.unique(tri,return_inverse=True)
    file = dest/(label+'.anz')
    with file.open('wb') as dst:
        dst.write(struct.pack('<4i',len(ids),tri.size,1,0))
        v[ids].tofile(dst)
        tri.ravel().astype('<i4').tofile(dst)
        sk[ids].tofile(dst)
    manifest['pieces'].append(dict(tag=tag,mat=material,label=label,file='Anri/'+file.name,
                                   outfit=1 if tag>=21 else -1))
    print('Anri',label,len(ids),'vertices',flush=True)

body = tailor.surface('body')
center = body[0]['p'][body[2]].mean(1)
lower = (center[:,1]<.877)&(abs(center[:,0])<.18)
arms = ~lower & (abs(center[:,0])>=.166)
for node,label,mask in zip(tailor.body_slots,['legs','arms','torso'],[lower,arms,~(lower|arms)],strict=True):
    costume(label,1,node['mat'],body,mask)

# Use the source's authored fit shape keys, with the rig in rest position.
arm.data.pose_position = 'REST'
for name in ('uniform_inner','uniform_outter','uniform_skirt','anz.001','shose','body.001'):
    for modifier in bpy.data.objects[name].modifiers:
        if modifier.type in ('NODES','MIRROR','CLOTH','COLLISION'):
            modifier.show_viewport = False
graph = bpy.context.evaluated_depsgraph_get()
for tag,name in [(21,'uniform_inner'),(22,'uniform_outter'),(23,'uniform_skirt'),
                 (25,'anz.001'),(26,'shose'),(27,'body.001')]:
    mesh = tailor.surface(name,graph)
    if tag==25:
        guide = tailor.Projection(tailor.read_piece(next(n for n in tailor.avatar if n['tag']==12)))
        image = bpy.data.images.load(str(data/'Textures'/'White20D_2K.png'),check_existing=False)
        width,height = image.size
        pixels = np.empty(width*height*4,np.float32)
        image.pixels.foreach_get(pixels)
        backing = tailor.Projection((body[0],body[1],body[2][lower]))
        mesh = tailor.bind_layer(mesh,backing,guide,pixels.reshape(height,width,4)[:,:,3])
    costume(name,tag,tailor.uniform[tag]['mat'],mesh)

(dest/'character.json').write_text(json.dumps(manifest,indent=2),encoding='utf-8')
