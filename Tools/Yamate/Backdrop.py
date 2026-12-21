from Grade import *
from random import Random
from bisect import bisect_right
import re

def skyline_field(root):
    values=[int(s) for s in re.findall(r'-?\d+', (root/'Source/AnzuUE5/AnzuRelief.inl').read_text(encoding='utf-8-sig'))]
    grid=np.array(values).reshape(85,55)
    edge=sh.prepare(site)
    @lru_cache(None)
    def get(x,y):
        x,y=float(x),float(y)
        i=max(0.,min(53.99,50+y*.062))
        j=max(0.,min(83.99,56+x*.062))
        a,b=int(i),int(j)
        rise=lin(lin(grid[b,a],grid[b,a+1],i-a),lin(grid[b+1,a],grid[b+1,a+1],i-a),j-b)*.1
        q=Point(x,y)
        dist=site.distance(q)
        high=-10.5+max(1.682,.508*rise)+.536*sin(x*.167+y*.131)+.446*sin(y*.081-x*.151)
        shore=[(-890,-91),(-590,-47),*coast,(166.,-37.),(260.,-41.),(374.,-16.),(490.,47.),(947.,63.)]
        j=max(0,min(len(shore)-2,bisect_right([p[0] for p in shore],x)-1))
        (x0,y0),(x1,y1)=shore[j:j+2]
        sea_y=lin(y0,y1,(x-x0)/(x1-x0))
        if dist<.003:return level(x,y)
        if dist<78:
            a,b=sh.shortest_line(q,site).coords[-1]
            high=lin(level(a,b),high,ease(3.,78.,dist))
        if y>sea_y:
            drop=ease(1.,27+9.*cos(.024*x),y-sea_y)
            high=lin(high,-8.14,drop)
            high=lin(high,-18.9,ease(28.,35.,y-sea_y))
        return high
    return get

def blocks(k,survey,field):
    rng=Random(1725)
    data=json.loads(survey.read_text(encoding='utf-8'))
    outer=rect(-863.,-765.,414.,-46.)
    limit=site.buffer(278.,quad_segs=3).intersection(outer).difference(site.buffer(14.17))
    homes=[]
    # Northing and easting are rescaled together, with a smaller setback at distant crossroads.
    for raw in data['houses']:
        b=Polygon([(x/1.55,y/1.55) for x,y in raw])
        if b.area<17 or not limit.contains(b):continue
        center=b.centroid
        if field(center.x,center.y)<-8.71 or (center.x>205 and center.y>-83):continue
        homes.append(b)
    shadow={}
    for g in homes:
        x,y=g.centroid.coords[0]
        cell=int((x+975)//123),int((y+888)//128)
        if cell not in shadow:shadow[cell]=Mesh('Hills_%02d_%02d'%cell)
        m=shadow[cell]
        base=field(x,y)
        near=g.distance(site)<93.
        shape=g.simplify(.335 if near else .648)
        roof=rng.choice([70,82,82,99,113,139])
        wall=rng.choice([65,65,79,79,86,87,71,97,108])
        n=2 if g.area<67 else (3 if g.area<126 else 4+int(rng.random()*2.56))
        h=2.27*n+rng.uniform(-.17,.19)
        corners=list(shape.exterior.coords)
        if not sh.is_ccw(shape.exterior):corners.reverse()
        for a,b in zip(corners,corners[1:]):
            u,v=(*a,base+h),(*b,base+h)
            out=unit((b[1]-a[1],a[0]-b[0],0))
            m.face(wall,[(*a,base-3.91),(*b,base-3.91),v,u],out)
            if dist(a,b)<2.33:continue
            m.beam(roof,u,v,.182,.142)
            for story in range(n):
                hh=base+.537+story*2.27
                first=move(blend(u,v,.201),out,.018)
                last=move(blend(u,v,.799),out,.018)
                m.face(84,[at(first,hh),at(last,hh),at(last,hh+1.155),at(first,hh+1.155)],out)
                if near:
                    for f in (.25,.5,.75):
                        d=blend(first,last,f)
                        m.beam(71,at(d,hh),at(d,hh+1.165),.081)
        if n==2 and len(corners)==5 and shape.contains(g.centroid):
            for a,b in zip(corners,corners[1:]):m.face(roof,[(*a,base+h),(*b,base+h),(x,y,base+h+1.19)],Z)
        else:
            for tri in sh.get_parts(sh.constrained_delaunay_triangles(shape)):
                m.face(roof,[(*a,base+h)for a in list(tri.exterior.coords)[:3]],Z)
            if g.area>54 and shape.contains(g.centroid):
                m.box(79,(x,y,base+h+.461),(1.44,1.776,.938))
                m.box(70,(x,y,base+h+.95),(1.591,1.917,.11))
    for m in shadow.values():k.put(m,range_m=0,shadow=False)
    roads=[]
    for kind,raw in data['roads']:
        l=Line([(x/1.55,y/1.55) for x,y in raw])
        if not limit.intersects(l):continue
        r=1.04 if kind.startswith('3m未') else 1.54 if kind.startswith('3m-') else 2.436
        roads.append(widened(l,r))
    roads=clean(joined(roads).intersection(limit.buffer(6.)))
    print('GSI outer ring',len(homes),'roofs,',round(roads.area),'m2 roadbed')
    return roads,joined(homes)

def terrain(k,field,roads):
    main=Polygon([(-896.,-784.),(468.,-784.),(468.,98.),(-896.,98.)])
    # A closed ring of distant terrain with separate, inset carriageways. Never draw below the town.
    land=clean(main.difference(site))
    edge=roads.boundary.intersection(land)
    segments=[land.boundary,edge]
    for x in range(-896,469,8):segments.append(Line([(x,-785),(x,99)]))
    for y in range(-784,99,8):segments.append(Line([(-896,y),(468,y)]))
    parts2=sh.get_parts(sh.polygonize(sh.get_parts(sh.union_all(segments,grid_size=.001))))
    cells=parts2[sh.contains_xy(land,*sh.get_coordinates(sh.point_on_surface(parts2)).T)]
    faces=sh.get_parts(sh.constrained_delaunay_triangles(cells))
    array=sh.get_coordinates(faces).reshape(-1,4,2)[:,:3]
    onroad=sh.contains_xy(roads,*array.mean(axis=1).T)
    sh.prepare(site)
    tiles={}
    for abc,car in zip(array.tolist(),onroad.tolist()):
        x,y=abc[0]
        idx=int((x+910)//240),int((y+790)//210)
        if idx not in tiles:tiles[idx]=Mesh('Ridge_%d_%d'%idx)
        coords=[(u,v,field(u,v))for u,v in abc]
        tiles[idx].face(105 if car else 'BluffGrass',coords,Z,scale=.312)
    for m in tiles.values():k.put(m,range_m=0,shadow=False)

def rim(t,field,roads,res):
    k=t.kit
    rng=Random(49511)
    # Landward buffers are terraced plots, canopy and masonry. Seaward faces descend to a planted bluff.
    ground=Mesh('OuterStone')
    guard=Mesh('Perimeter',True)
    n=0
    for a,b in sections(site.exterior,1.963):
        u,v=level(*a),level(*b)
        aa,bb=(*a,u),(*b,v)
        mid=blend(aa,bb,.5)
        f=unit(flat(sub(bb,aa)))
        out=cross(Z,f)
        ground.face(77,[aa,bb,at(bb,v-14.52),at(aa,u-14.52)],out)
        if mid[1]>-28 and -151.<mid[0]<96.8:
            if -10.6<mid[0]<23.49:
                volume_wall(guard,a,b,u+.21,v+.21,u-.241,v-.241,.154,77)
            continue
        formal=mid[1]<-171 or mid[0]<-148
        height=.74 if formal else .29
        volume_wall(guard,a,b,u+height,v+height,u-.169,v-.169,.317,77 if formal else 163)
        for z in ([.929,1.182]if formal else [.638,1.049]):
            guard.beam(159,move(aa,Z,z),move(bb,Z,z),.053)
        guard.beam(159,aa,move(aa,Z,1.212 if formal else 1.082),.068)
        if n%2==0:
            p=move(mid,out,-.98)
            t.shrub(at(p,level(*p[:2])-.082),rng.uniform(1.,1.74),face_angle(f),123)
        if n%3==0:
            p=move(mid,out,rng.uniform(1.4,4.81))
            s=rng.uniform(.423,.782)
            for m in (139,143,147):
                k.put(m,at(p,field(*p[:2])-.251),face_angle(f),s,412,slot=167 if m==143 else None)
        n+=1
    k.put(guard,range_m=0)
    k.put(ground,range_m=0,shadow=False)
    for j in range(157):
        x=rng.uniform(-181,117.)
        if -21<x<26:continue
        ys=Line([(x,-49),(x,46)]).intersection(site)
        if ys.is_empty:continue
        y=ys.bounds[3]+rng.uniform(3.127,23.85)
        if -58<x<64 and j%3==1:continue
        z=field(x,y)
        if z< -9:continue
        s=rng.uniform(.157,.339)
        if abs(x)>93:s*=1.58
        for i in (139,143,147):k.put(i,(x,y,z-.443),j*16.1,s,340,slot=167 if i==143 else None)
    for j in range(5054):
        x,y=rng.uniform(-687,243),rng.uniform(-636,-39)
        p=Point(x,y)
        z=field(x,y)
        if site.intersects(p) or roads.intersects(p) or res.intersects(p) or z< -8.31 or site.distance(p)>215:continue
        for i in (140,144,148):k.put(i,(x,y,z-.314),j*35,.34+.217*sin(x),396,False,slot=167 if i==144 else None)
def backdrop(t,root,survey):
    field=skyline_field(root)
    roads,homes=blocks(t.kit,survey,field)
    terrain(t.kit,field,roads)
    rim(t,field,roads,homes)
