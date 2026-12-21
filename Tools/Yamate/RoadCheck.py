from Grade import *
from collections import Counter

def verify(k,t=None):
    if t:parking=joined(t.drive+t.lots)
    for name,node in zip(k.meshes,k.nodes):
        if name['label'].startswith(('SM_Yamate_Ground_','SM_Yamate_GatePaving','SM_Yamate_BelvedereStairs')):
            assert not set(node['slots']) & {86,107,171},name
    bounds=[]
    blocks=[parcel(a[:3],a[6],a[3],a[4]) for a in k.boxes]
    index=sh.STRtree(blocks)
    by_kind=Counter()
    for i,vehicle in enumerate(k.traffic):
        kind=vehicle['kind']
        by_kind[kind]+=1
        pose=vehicle['pose']
        model=k.motors[kind]
        assert vehicle['paint'] in k.coats and np.isfinite(pose).all()
        g=parcel(pose[:3],pose[3],*model['size'][:2])
        if t and kind!='Chair':
            assert g.distance(t.asphalt)>1.2,(kind,pose,'street')
            assert parking.covers(g),(kind,pose,'outside parking')
        for j in index.query(g):
            if g.intersection(blocks[j]).area>.005:raise ValueError((kind,pose,'blocked',k.boxes[j]))
        for j,v in enumerate(bounds):
            if g.intersects(v):raise ValueError((i,j,'parking overlap'))
        bounds.append(g)
    for kind,model in k.motors.items():
        parts=['Auto']+['Roll%d'%j for j in range(len(model['wheels']))]
        if kind!='Chair':parts.append('Helm')
        else:parts.append('Exhaust')
        if kind=='Bike':parts+=['Crank','Disc']
        if model['style'] in ('family','sports'):
            parts+=['Glass','Door','Glass_Door']
            assert model['seat'][1]>0 and model['helm'][1]==model['seat'][1] and model['hinge'][1]>0
        if model['style']=='formula':
            assert model['seat'][1]==model['helm'][1]==0
            assert abs(model['wheels'][1][0]-model['wheels'][0][0]-3.4)<.001
        for key in parts:
            label='SM_Yamate_'+key+'_'+kind
            assert label in k.keys,label
            raw=(k.folder/(label+'.anz')).read_bytes()
            vcount,icount=struct.unpack_from('<ii',raw)
            v=np.frombuffer(raw,'<f4',vcount*9,16).reshape(-1,9)[:,[2,0,1]]
            ix=np.frombuffer(raw,'<i4',icount,16+36*vcount)
            assert np.isfinite(v).all() and ix.min()>=0 and ix.max()<vcount and (key=='Exhaust' or v[:,2].min()>-.005),label
            if model['style']=='formula':assert abs(v[:,1]).max()<.9501,(label,abs(v[:,1]).max())
    assert all(by_kind[key]==1 for key in ('Supra','GTB','RB22','SF26','Chair'))
    prints=Counter(v['wrap'] for v in k.traffic if 'wrap' in v)
    assert prints==Counter(AnriSchool=1,AnriOffice=1,AnzuSchool=1,AnzuAlice=1,AnzuDisc=5,AnriDisc=5),prints
    for v in k.traffic:
        if 'wrap' in v:
            assert (v['kind']=='Bike')==v['wrap'].endswith('Disc') and -88<v['pose'][1]<4 and -59<v['pose'][0]<67
    assert by_kind['Bike']==30 and not any(group[0]==84 for group in k.groups)
    degree=Counter(tuple(line[i])for width,line in k.lanes for i in (0,-1))
    assert min(degree.values())>=2
    print('Traffic check passed',by_kind,len(degree),'junctions')
