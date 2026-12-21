from Verify import *
import os
from Tailor import tailor

def prepare():
    tailor(scene)
    removed=fixed=0
    for m in meshes:
        v,ix,sk,d=mesh_data(m)
        ids=np.unique(ix)
        if not m['skin'] and len(ids)<len(v):
            removed+=len(v)-len(ids)
            remap=np.zeros(len(v),dtype='<u4')
            remap[ids]=np.arange(len(ids))
            v=v[ids]
            ix=remap[ix]
        bad=np.linalg.norm(v['n'],axis=1)<.01
        if bad.any():
            faces=ix.reshape(-1,3)
            p=v['p'][faces]
            cross=np.cross(p[:,1]-p[:,0],p[:,2]-p[:,0])
            normals=np.zeros_like(v['n'])
            for k in range(3):
                np.add.at(normals,faces[:,k],cross)
            norm=np.linalg.norm(normals,axis=1)
            normals/=np.maximum(norm,1e-15)[:,None]
            normals[norm<1e-14]=[0,1,0]
            v['n'][bad]=normals[bad]
            fixed+=int(bad.sum())
        if len(v)!=m['vertices'] or bad.any():
            m['vertices']=len(v)
            target=DATA/m['file']
            temp=target.with_suffix('.part')
            with temp.open('wb') as f:
                f.write(struct.pack('<4i',len(v),len(ix),int(m['skin']),len(d)))
                v.tofile(f)
                ix.tofile(f)
                sk.tofile(f)
                d.tofile(f)
            os.replace(temp,target)
    (DATA/'scene.json').write_text(json.dumps(scene,ensure_ascii=False,separators=(',',':')),encoding='utf-8')
    print('removed unused vertices',removed,'repaired normals',fixed)
    verify()
if __name__=='__main__':
    prepare()
