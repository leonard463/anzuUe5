import runpy

def save_layer(kind,model,raw,layers):
    label=f'SM_{kind}_{model:04d}'
    ids=np.concatenate([tri.ravel() for _,tri in layers])
    used,remap=np.unique(ids,return_inverse=True)
    path=out/(label+'.anz')
    with path.open('wb') as stream:
        stream.write(struct.pack('<4i',len(used),len(ids),0,0))
        stream.write(raw[used].tobytes())
        stream.write(remap.astype('<i4').tobytes())
    library['nodes'].append(dict(mesh=len(library['meshes']),slots=[n for n,_ in layers],colliders=[]))
    library['meshes'].append(dict(label=label,skin=False,sections=[int(a.size) for _,a in layers],
        file='../../Intermediate/StreetFacades/'+path.name))
    print(label,len(ids)//3,'triangles')
    return len(ids)//3

def runoff(row,model,buf,layers,atlas):
    h=512
    w=1024
    for mat,tri in layers:
        if mat not in (65,83,86,87,92,97,102):continue
        ids=np.unique(tri)
        a=buf[ids,:]
        side=np.abs(a[:,3])>np.abs(a[:,5])
        sign=np.where(np.where(side,a[:,3],a[:,5])>=0,1.,-1.)
        across=np.where(side,-a[:,2],a[:,0])*sign
        col=2*side.astype(int)+(sign<0)
        buf[ids,6]=32.+(col+.5+across/16.)*.25
        buf[ids,7]=1.-(row+1.-(a[:,1]+.75)/16.)*.125
    rng=np.random.default_rng(7953+model)
    x=(np.arange(w,dtype=np.float32)[None,:]+.5)*16/w-8.
    z=(h-.5-np.arange(h,dtype=np.float32)[:,None])*16/h-.75
    def noise(a,b):
        key=rng.random((b+1,a+1),dtype=np.float32)
        u=(x+8.)*(a/16.)
        v=(z+.75)*(b/16.)
        i,j=u.astype(int),v.astype(int)
        u-=i
        v-=j
        u=u*u*(3.-2.*u)
        v=v*v*(3.-2.*v)
        return (key[j,i]*(1.-u)+key[j,i+1]*u)*(1.-v)+(key[j+1,i]*(1.-u)+key[j+1,i+1]*u)*v
    for col in range(4):
        grain=.41*noise(24,21)+.32*noise(77,62)+.19*noise(186,136)+.08*noise(703,367)
        run=noise(110,8)*.47+noise(479,22)*.27+noise(43,6)*.26
        t=x+.112*(grain-.5)
        sill=np.zeros((h,w),np.float32)
        mask=np.zeros_like(sill)
        drip=np.zeros_like(sill)
        for axis,sign,l,r,b,top,plane in glass(model):
            if axis+int(sign<0)!=col:continue
            dist=np.maximum(l-t-.07,t-r-.07)
            dz=b-z-.09
            sill+=np.exp(-np.maximum(0.,dist)*17.-np.abs(dz)*6.)
            mask+=np.exp(-np.abs(dist)*16.-np.maximum(0.,np.maximum(z-top,b-z))*8.)
            for u in [l-.073,l+.014,r-.016,r+.067,(l+r)*.5]:
                length=rng.uniform(.34,1.45)
                width=rng.uniform(.019,.1)
                drip+=np.exp(-np.abs(t-u)/width-np.maximum(0.,dz)/length)*(dz>0.)
        eave={64:5.92,68:5.94,72:5.94,76:10.,170:12.92,174:5.96}[model]
        stain=np.exp(-np.abs(z-eave)*.92)*np.clip((run-.23)*1.5,0.,1.)
        foot=np.exp(-np.maximum(0.,z-.18)*1.92)*(.49+.96*grain)
        atlas[h*row:h*(row+1),w*col:w*(col+1)]=np.stack([
            (drip*.95+sill*.44+stain*.87+mask*.43)*(.19+1.36*run),
            foot+np.maximum(grain-.56,0.)*.59,
            np.clip((.65*grain+.35*run-.392)*4.37,0.,1.),
            np.clip(.56*mask+.26*sill+.26*foot+.19*stain,0.,1.)],axis=-1)

def envelopes():
    atlas=np.zeros((4096,4096,4),dtype=np.float32)
    for row,model in enumerate((64,68,72,76,170,174,109,120)):
        if model in (109,120):
            ix=next(i for i,m in enumerate(library['meshes']) if m['label']==f'SM_Detail_{model:04d}')
            record=library['meshes'][ix]
            raw,layers=read_mesh(data/record['file'],library['nodes'][ix]['slots'],record['sections'])
        else:
            raw,layers=original(model)
            raw=raw.copy()
            runoff(row,model,raw,layers,atlas)
        solid=[(m,t) for m,t in layers if m not in (75,132)]
        panes=[(m,t) for m,t in layers if m in (75,132)]
        assert len(panes)==1 and not any(scene['materials'][m]['translucent'] for m,_ in solid)
        count=save_layer('Envelope',model,raw,solid)+save_layer('Fenestration',model,raw,panes)
        assert count==sum(len(t) for _,t in layers)
    raw,layers=original(132)
    alive=[]
    for mat,faces in layers:
        kept=faces if mat==145 else faces[raw[faces,2].mean(axis=1)>-30.1]
        if len(kept):alive.append((mat,kept))
    save_layer('Horticulture',132,raw,alive)
    runpy.run_path(str(root/'Tools/BakeBasin.py'))['pack']('YamateRunoff',atlas)

write_reading_seat(save_layer)
envelopes()
