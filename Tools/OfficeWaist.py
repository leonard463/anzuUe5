"""Trim the fitted 50D mesh along a shallow waist arc, retaining the heel morph."""
from pathlib import Path
import numpy as np

def trim(path):
    raw=path.read_bytes()
    count,ni,flags,nm=map(int,np.frombuffer(raw,'<i4',4))
    v=np.frombuffer(raw,'3f,3f,2f,4u1',count,16)
    idx=np.frombuffer(raw,'<i4',ni,16+count*36).reshape(-1,3)
    skin=np.frombuffer(raw,'4u2,4f',count,16+count*36+ni*4)
    morph=np.frombuffer(raw,'<f4',count*nm*3,16+count*60+ni*4).reshape(nm,count,3)
    x,h,z=v['f0'].astype(float).T*100
    front=np.clip((-z+.55)/9.45,-1.,1.)
    gap=90.16-.25*front-.37*front**2-h
    if gap.min()>-.0001:
        return
    edges={}
    outside=gap[idx]<0
    faces=idx[~outside.any(axis=1)].tolist()
    def cut(i,j):
        edge=tuple(sorted((int(i),int(j))))
        if edge not in edges:
            edges[edge]=count+len(edges)
        return edges[edge]
    for tri in idx[outside.any(axis=1)&~outside.all(axis=1)]:
        poly=[]
        for i,j in zip(tri,np.roll(tri,-1)):
            if gap[i]>=0:
                poly.append(i)
            if (gap[i]<0)!=(gap[j]<0):
                poly.append(cut(i,j))
        for k in range(1,len(poly)-1):
            faces.append([poly[0],poly[k],poly[k+1]])
    a,b=np.array(list(edges)).T
    t=(gap[a]/(gap[a]-gap[b]))[:,None]
    rim=np.empty(len(t),v.dtype)
    for key in v.dtype.names:
        attr=v[key].astype(float)
        value=attr[a]*(1-t)+attr[b]*t
        rim[key]=np.rint(value) if key=='f3' else value
    rim['f1']/=np.maximum(np.linalg.norm(rim['f1'],axis=1,keepdims=True),1.e-6)
    bindings=np.zeros(len(t),skin.dtype)
    for k,(i,j) in enumerate(edges):
        weight={}
        for end,w in ((i,1-t[k,0]),(j,t[k,0])):
            for joint,amount in zip(*skin[end]):
                weight[joint]=weight.get(joint,0.)+w*amount
        for q,(joint,amount) in enumerate(sorted(weight.items(),key=lambda e:-e[1])[:4]):
            bindings[k][0][q]=joint
            bindings[k][1][q]=amount
        bindings[k][1]/=bindings[k][1].sum()
    delta=morph[:,a]*(1-t)+morph[:,b]*t
    use,indices=np.unique(np.asarray(faces,dtype='<i4'),return_inverse=True)
    out=np.array([len(use),indices.size,flags,nm],'<i4').tobytes()
    out+=np.concatenate([v,rim])[use].tobytes()+indices.ravel().astype('<i4').tobytes()
    out+=np.concatenate([skin,bindings])[use].tobytes()
    out+=np.concatenate([morph,delta],axis=1)[:,use].astype('<f4').tobytes()
    path.write_bytes(out)
    print('50D waist',len(edges),'edge samples',len(use),'vertices')

if __name__=='__main__':
    trim(Path(__file__).resolve().parents[1]/'Content/AnzuData/Anri/Office/Black50D.anz')
