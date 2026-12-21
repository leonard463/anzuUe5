import json
from pathlib import Path
import struct
import numpy as np

ROOT=Path(__file__).resolve().parents[1]
DATA=ROOT/'Content'/'AnzuData'
scene=json.loads((DATA/'scene.json').read_text(encoding='utf-8-sig'))
clips=json.loads((DATA/'Motion/clips.json').read_text(encoding='utf-8-sig'))['clips']
bones=scene['bones']
expressions=scene['expressions']
nodes=scene['nodes']
meshes=scene['meshes']
materials=scene['materials']
stride=8+4*len(bones)+len(expressions)
formats=[('p','<3f4'),('n','<3f4'),('uv','<2f4'),('col','4u1')]
weights=[('j','<4u2'),('w','<4f4')]

def mesh_data(mesh):
    with (DATA/mesh['file']).open('rb') as f:
        nv,ni,skin,nt=struct.unpack('<4i',f.read(16))
        assert (nv,ni,skin,nt)==(mesh['vertices'],mesh['indices'],mesh['skin'],mesh['morphs'])
        v=np.fromfile(f,dtype=formats,count=nv)
        ix=np.fromfile(f,dtype='<u4',count=ni)
        sk=np.fromfile(f,dtype=weights,count=nv if skin else 0)
        d=np.fromfile(f,dtype='<f4').reshape(nt,nv,3)
    return v,ix,sk,d

def motion(clip):
    return np.fromfile(DATA/'Motion'/(clip['file']+'.bin'),dtype='<f4').reshape(clip['frames'],stride)

def verify():
    assert scene['version']=='0.0.5'
    for i,b in enumerate(bones):
        assert -1<=b['parent']<i
    slots=hulls=0
    for i,n in enumerate(nodes):
        assert -1<=n['parent']<i
        if n['mesh']>=0 and n['slots']:
            assert len(n['slots'])==len(meshes[n['mesh']]['sections'])
            assert all(0<=s<len(materials) for s in n['slots'])
            slots+=len(n['slots'])
        for c in n['colliders']:
            if c['kind']=='mesh':
                assert 0<=c['mesh']<len(meshes)
            hulls+=1
    textures={m[k] for m in materials for k in ('albedo','normal','detail','mask','glow') if m[k]}
    for t in textures:
        with (DATA/t).open('rb') as f:
            assert f.read(4).startswith((b'\x89PNG',b'\xff\xd8\xff'))
    total=tri=skin=zero=0
    for i,m in enumerate(meshes):
        v,ix,sk,d=mesh_data(m)
        assert ix.size==sum(m['sections']) and all(not n%3 for n in m['sections'])
        assert ix.max()<len(v)
        assert all(np.isfinite(v[k]).all() for k in ('p','n','uv'))
        zero+=int((np.linalg.norm(v['n'],axis=1)<.01).sum())
        total+=len(v)
        tri+=len(ix)//3
        if len(sk):
            assert sk['j'].max()<len(bones)
            assert np.allclose(sk['w'].sum(axis=1),1,atol=.001),(i,sk['w'].sum(axis=1).min())
            assert np.isfinite(d).all()
            skin+=len(sk)
    for c in clips:
        a=motion(c)
        assert np.isfinite(a).all()
        assert np.allclose(np.linalg.norm(a[:,8:8+4*len(bones)].reshape(-1,4),axis=1),1,atol=.002)
    print('Source',scene['version'],len(nodes),'nodes',len(meshes),'meshes',total,'vertices',tri,'triangles',zero,'zero normals')
    print(len(materials),'materials',slots,'slots',len(textures),'textures',hulls,'colliders',sum(n['width']>0 for n in nodes),'doors')
    print(len(bones),'joints',skin,'weighted vertices',len(expressions),'expressions',len(clips),'motions',sum(c['frames'] for c in clips),'frames')
if __name__=='__main__':
    verify()
