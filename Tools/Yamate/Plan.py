from Grade import *
from Board import write_board
from Gardens import park_grounds
from Streets import signage, streets
from Motorworks import manufacture
from Transport import staging
from Houses import houses
from Plots import special, parking, frontages
from Pavement import pavement
from Postal import preserve_beyond,post_office
from Backdrop import backdrop
from Cosmo import wheel
from random import Random
import argparse

def preserve(k,root):
    data=root/'Content/AnzuData'
    scene=json.loads((data/'scene.json').read_text(encoding='utf-8-sig'))
    n=scene['nodes']
    for i,name in [(0,'Park'),(64,'Yamate streets'),(90,'PostOfficeCorner'),(143,'Ishikawa'),(237,'Takakura'),(627,'Kerb'),(707,'District 65 Lawn'),(711,'District 69 Path'),(2613,'Park approach'),(5525,'Park grounds'),(5567,'ChapelTrim'),(7833,'Bronze cascade'),(10254,'Clover Catch')]:
        if n[i]['label']!=name:raise ValueError(('Reconcile imported anchor',name,i))
    # Retire complete parent branches, including Unity's old rectangular ground colliders.
    mask={2,7,8,9,15,16,17,21,26,27,28,29,30,132,134,136,138,130,2613,7835,9481}
    for i,a in enumerate(n):
        parent=a['parent']
        if parent==0 and 9563<=i<10254:mask.add(i)
        if parent==64:
            if i==90 or 116<=i<=139 or 141<=i<=145 or 156<=i<=165 or 233<=i<=629 or 634<=i<=651 or 682<=i<=702 or i==707 or 712<=i<=720:continue
            if 721<=i<=2551 and a['label'] in ('Sapling(Clone)','Fern(Clone)'):
                x=a['position']['z']+n[64]['position']['z']
                y=a['position']['x']+n[64]['position']['x']
                # Elevated decor formerly floated in front of the clipped hedge.
                if a['label']=='Fern(Clone)' and a['position']['y']>-6.5:
                    mask.add(i)
                    continue
                if -91.<x< -51.6 and -366.1<y< -296.:continue
            mask.add(i)
        if parent==5525 and i not in (5537,5538,5539,5540,5541,5566,5567):mask.add(i)
    mask.update([90,143,156,158,160,162,164])
    preserve_beyond(k,data,scene)
    k.retire=sorted(mask)
    # The original park joined all five lampposts, the school gate and the
    # red-brick hall in the same imported meshes. Split only the actual fixtures.
    metal=Mesh('CourtIronwork',True)
    standard=Mesh('AvenueLantern')
    pivots=np.array([[a['z'],a['x'],0.]for a in scene['lamps']])
    assert len(pivots)==5
    k.palette('LEDOpal',73,(.989,.769,.426),.211)
    for i in (16,17,21):
        old=n[i]
        raw=(data/scene['meshes'][old['mesh']]['file']).read_bytes()
        cnt,ind=struct.unpack_from('<2i',raw)
        pos=np.frombuffer(raw,'<f4',cnt*9,offset=16).reshape(-1,9)
        tri=np.frombuffer(raw,'<i4',ind,offset=16+36*cnt).reshape(-1,3)
        vertices=pos[:,[2,0,1]].astype(float)
        near=np.linalg.norm(vertices[tri][:,:,:,None][:,:,:2,:]-pivots.T[None,None,:2,:],axis=2).max(1)<.48
        for ids,flags in zip(tri,near):
            if flags[2]:
                m=standard
                p=vertices[ids]-pivots[2]+[0.,0.,.857]
            elif flags.any():continue
            else:
                m=metal
                p=vertices[ids]
            q=pos[ids]
            normals=q[:,[5,3,4]].tolist()
            m.face('LEDOpal' if i==21 else old['mat'],p.tolist(),normals[0],q[:,6:8].tolist(),normals)
    # Ground-mounted fluted cast base; the capitals on the retaining wall
    # now carry the same stone finials as the remaining balustrade.
    standard.roundbox(77,(0,0,-.008),(.607,.613,.151),.026)
    for z1,z2,r1,r2 in [(.055,.122,.264,.261),(.122,.185,.261,.194),(.185,.654,.194,.151),(.654,.69,.171,.171),(.69,.83,.17,.116),(.83,.88,.116,.143)]:
        standard.tube(15,(0,0,z1),(0,0,z2),r1,24,r2)
    for i in range(12):
        u=axis(i*30)
        standard.tube(15,move((0,0,.192),u,.192),move((0,0,.653),u,.149),.012,6)
    for x,y,_ in pivots:
        metal.roundbox(9,(x,y,.196),(.393,.393,.063),.012)
        profile=[(.219,.142),(.251,.151),(.29,.099),(.328,.089),(.36,.119),(.387,.159),(.441,.175),(.49,.156),(.53,.178),(.549,.178),(.556,.149)]
        for (a,r),(b,w) in zip(profile,profile[1:]):metal.tube(11,(x,y,a),(x,y,b),r,24,w)
    k.put(metal,range_m=0)
    standard.export(k)
    # The imported stair mesh also contained 49 m and 52 m skirting faces across the park.
    stair=Mesh('BelvedereStairs',True)
    old=n[2]
    assert old['mesh']==1 and old['label']=='Park-m1-deck5'
    raw=(data/scene['meshes'][old['mesh']]['file']).read_bytes()
    cnt,ind=struct.unpack_from('<2i',raw)
    points=np.frombuffer(raw,'<f4',cnt*9,offset=16).reshape(-1,9)
    tri=np.frombuffer(raw,'<i4',ind,offset=16+36*cnt).reshape(-1,3)
    use=np.ptp(points[tri][:,:,:3],axis=1).max(1)<15.
    assert np.count_nonzero(~use)==4
    for ids in tri[use]:
        q=points[ids]
        stair.face(old['mat'],q[:,[2,0,1]].tolist(),q[0,[5,3,4]].tolist(),q[:,6:8].tolist())
    k.put(stair,range_m=0)
    # Only the internal paving of the preserved house garden survives this shared mesh.
    native=Mesh('GatePaving',True)
    old=n[711]
    path=data/scene['meshes'][old['mesh']]['file']
    raw=path.read_bytes()
    cnt,ind=struct.unpack_from('<2i',raw)
    p=np.frombuffer(raw,'<f4',cnt*9,offset=16).reshape(-1,9)
    tris=np.frombuffer(raw,'<i4',ind,offset=16+36*cnt).reshape(-1,3)
    for tri in tris:
        q=p[tri]
        world=q[:,[2,0,1]]+np.array([n[64]['position'][a]for a in ('z','x','y')])
        if world[:,0].max()>-51.48:continue
        native.face(old['mat'],world.tolist(),q[0,[5,3,4]].tolist(),q[:,6:8].tolist())
    # The old Verge mesh included two raised turf panels as well as the
    # retired street substrate. Rejoin only those panels to the three edges
    # of the retained lawn. Match its UV origin, height and gate cheeks.
    assert n[708]['label']=='District 66 Verge' and n[707]['mat']==103
    for left,right,edge in [(-90.3625,-72.3845,-299.),(-69.3405,-53.6225,-299.),
                            (-53.6225,-51.4195,-299.01)]:
        turf=[(left,edge,-6.813),(right,edge,-6.813),
              (right,-296.46,-6.813),(left,-296.46,-6.813)]
        native.face(n[707]['mat'],turf,(0,0,1),[((y+181.)*.5,(x+28.8625)*.5) for x,y,z in turf])
    k.put(native,range_m=0,shadow=False)
    k.seats.extend([[-7.4+d,-240.304,-1.616,-90]for d in (-.86,.86)])

def landscape(t):
    # A low, staggered planting on the garden side of the wall. Leave the
    # two entrances and their intermediate stair landings clear.
    border=Random(813)
    for a,b in [(-89.31,-73.51),(-68.22,-52.49)]:
        for j in range(17):
            x=lin(a,b,j/16.)+border.uniform(-.09,.09)
            y=-297.72+border.uniform(-.17,.13)
            t.shrub((x,y,-6.841),border.uniform(.55,.84),border.uniform(0,360),105)
            if j%4 in (0,1):
                t.shrub((x+.31,y-.48,-6.839),border.uniform(.25,.36),border.uniform(0,360),65)
    for a,b in [(-352.41,-314.04),(-308.18,-298.27)]:
        for y in np.arange(a,b,1.07):
            t.shrub((-52.85+border.uniform(-.074,.095),float(y),-6.842),
                    border.uniform(.56,.78),border.uniform(0,360),103)
    rng=Random(923707)
    # All planted holes are tested against the road widths, actual plots, and walkable shoulders.
    exclusion=joined([t.verge,*t.drive,*t.lots,*t.stone,*t.walks,*t.plazas,*t.furniture,*t.beds,rect(-92.,-367.,-49.25,-294.9),
            rect(-31.,-287.,3.42,-230.),rect(-84.57,-27.55,-50.,-7.774),rect(-51.4,-10.9,-44.69,-5.111),rect(-16.,-49.,5.8,-33.55),
            rect(-9.6,-9.19,23.58,3.315),rect(-453.,-88.,-391.,-41.9),*t.reserved[4:]])
    area=site.buffer(-1.359).difference(exclusion.buffer(.713))
    sh.prepare(area)
    book=(-32.766,-27.684)
    t.tree(*book,.665,18)
    for x,y in [(-84.3,-31.12),(-80.4,-1.37),(-72.,-33.98),(-63.4,-37.52),(-72.62,-.164),(-58.,-2.07),(-56.41,-35.66),(-49.38,-3.44),
            (-43.13,-6.4),(-40.7,-21.36),(-38.44,-28.97),(-37.37,-3.13),(-31.73,-8.02),(-26.32,-4.39),(-14.,-9.9),(-15.61,-26.41)]:
        if area.intersects(Point(x,y)):t.tree(x,y,rng.uniform(.37,.69),rng.random()*360)
    for x,y in [(12.8,-27.2),(-4.8,-29.34),(-4.74,-8.51),(16.71,-8.4),(18.65,-24.3),(-8.64,-32.731),(25.02,-27.36)]:
        if not joined(t.walks).buffer(.771).contains(Point(x,y)):t.tree(x,y,.941,rng.random()*360,True)
    for j in range(6420):
        x,y=rng.uniform(-475.,120.),rng.uniform(-408.,6.)
        if not sh.contains_xy(area,x,y):continue
        if dist((x,y),book)<4.5:continue
        yaw=rng.uniform(0.,360.)
        p=(x,y,level(x,y)-.083)
        if j%4==0:
            t.tree(x,y,rng.uniform(.287,.647),yaw,False,x>83. or x< -142. or y< -200.)
        elif j%4==1:
            t.shrub(p,rng.uniform(.589,1.628),yaw,119)
        elif j%4==2:
            t.tree(x,y,rng.uniform(.359,.761),yaw,j%10==2,True)
        else:
            t.plant(2512,p,(1.779,2.975,1.7),yaw,58)
    for j in range(617):
        x,y=rng.uniform(-97.,67.),rng.uniform(-50.3,4.05)
        if not sh.contains_xy(area,x,y):continue
        if dist((x,y),book)<3.24:continue
        p=(x,y,level(x,y)-.043)
        yaw=j*37.93
        if j%13==0:t.tree(x,y,.472,yaw,True)
        elif j%5==0:t.shrub(p,rng.uniform(.681,1.319),yaw)
        else:t.plant([2512,2509,2505,2512][j%4],p,rng.uniform(.643,1.469),yaw,62)

def main(root,source):
    k=Kit(root)
    preserve(k,source)
    manufacture(k)
    houses(k)
    t=Routes(k)
    park_grounds(t)
    special(t)
    post_office(t)
    parking(t)
    signage(t)
    frontages(t)
    staging(t)
    streets(t)
    landscape(t)
    pavement(t)
    backdrop(t,source,root/'Art/YamateReference/BluffSurvey.json')
    wheel(k)
    assert sum(len(frames) for key,frames in k.groups.items()if key[0]==83)==12
    assert not any(key[0]==90 for key in k.groups)
    assert all(a.is_valid for _,a in t.land)
    from RoadCheck import verify
    verify(k,t)
    k.save()
    drawing=dict(coast=coast,trails=t.trails,roads=k.roads,homes=[list(map(lambda p:[round(x,1) for x in p],a.exterior.coords))for _,a in t.land])
    (root/'Art/YamateReference/WalkMap.json').write_text(json.dumps(drawing,separators=(',',':')),encoding='utf-8')
    write_board(root)
    summary=dict(roads={q:[l.length,w*2,s]for q,(l,w,s,_)in t.roads.items()},buildings=[(i,list(a.exterior.coords))for i,a in t.land],seats=k.seats)
    (k.folder/'lots.json').write_text(json.dumps(summary,ensure_ascii=False),encoding='utf-8')
    layers=dict(boundary=site,streets=t.asphalt,walks=joined(t.walks+t.plazas+t.stone),gardens=joined(t.beds),drive=joined(t.drive+t.lots),curbs=t.verge)
    (k.folder/'layout.json').write_text(json.dumps({name:sh.geometry.mapping(g.simplify(.13)) for name,g in layers.items()}),encoding='utf-8')
if __name__=='__main__':
    args=argparse.ArgumentParser()
    args.add_argument('--root',type=Path,default=Path(__file__).resolve().parents[2])
    args.add_argument('--data',type=Path)
    opts=args.parse_args()
    main(opts.root,opts.data or opts.root)
