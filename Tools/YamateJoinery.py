"""Measured inserts and replacements. Loaded by StreetFacades in Blender.
All coordinates below are in metres. Furniture and construction use the
rooms' own axes. The exported shells already carry their local FBX flips.
"""
from collections import defaultdict
import random
rng = random.Random(4721)
OAK, WAL, HONEY, IVORY, PAPER, STEEL = 109,117,78,121,112,95
CHROME, RED, MAROON, SAGE, CAST, BLUE = 118,90,126,63,99,98
nodes = scene['nodes']
collidable = {c['mesh'] for n in nodes for c in n['colliders'] if c['kind']=='mesh'}


def start():
    glazing.clear()
    vertices.clear()
    faces.clear()
    finishes.clear()


def read_mesh(path, slots, sections):
    raw = path.read_bytes()
    nv, ni = struct.unpack_from('<ii', raw)
    buf = np.frombuffer(raw, '<f4', nv*9, 16).reshape(-1, 9)
    idx = np.frombuffer(raw, '<i4', ni, 16+36*nv)
    return buf, list(zip(slots, np.split(idx.reshape(-1,3), np.cumsum(sections)[:-1]//3)))


def original(id):
    m = scene['meshes'][id]
    slots = next(n for n in nodes if n['mesh']==id)['slots']
    return read_mesh(data/m['file'], slots, m['sections'])


def checked_export(id, remove=None, replace=False, place=None, revise=None):
    """Coalesce the surviving material islands with replacements. Keep collision on
    the same triangles as the visual mesh, including re-cut openings."""
    room_detail(id)
    export(8000+id)
    m, node = library['meshes'][-1], library['nodes'][-1]
    path = data/m['file']
    buf, new = read_mesh(path, node['slots'], m['sections'])
    groups = defaultdict(list)
    for material, tri in new:
        groups[material].append(tri)
    if not replace:
        raw, old = original(id)
        if revise:
            raw, old = revise(raw, old)
        for material, tri in old:
            if remove:
                pts = raw[tri,:3].mean(1)
                tri = tri[~remove(material,-pts[:,0],-pts[:,2],pts[:,1])]
            if len(tri):
                groups[material].append(tri + len(buf))
        buf = np.concatenate((buf,raw))
    node['slots'] = sorted(groups)
    triangles = [np.concatenate(groups[m]) for m in node['slots']]
    m['sections'] = [int(a.size) for a in triangles]
    idx = np.concatenate(triangles)
    used, remap = np.unique(idx.ravel(), return_inverse=True)
    buf = buf[used]
    if place:
        place(buf, remap.reshape(-1,3))
    xyz = buf[:,:3]
    assert np.isfinite(buf[:,:8]).all() and np.all(np.ptp(xyz,axis=0) > .01)
    assert np.max(np.abs(xyz)) < 100
    if id in collidable:
        node['colliders'] = [dict(mesh=node['mesh'])]
    with path.open('wb') as stream:
        stream.write(struct.pack('<4i',len(buf),idx.size,0,0))
        stream.write(buf.tobytes())
        stream.write(remap.astype('<i4').tobytes())
    print('Assembled', id, 'bounds (mm)', np.rint(xyz.min(0)*1000), np.rint(xyz.max(0)*1000), 'tris',len(idx))


def edged(f,x,h,d,w,t,th,mat,c=.004):
    # Rounded corners in elevation as well as a rolled bevel at the front.
    c=min(c,w*.47,t*.47)
    corners=[]
    for a,b,j in ((1,1,0),(-1,1,1),(-1,-1,2),(1,-1,3)):
        for k in range(4):
            angle=(j+k/3)*pi/2
            corners.append((a*(w/2-c)+c*cos(angle),b*(t/2-c)+c*sin(angle)))
    e=min(c*.4,.006,th*.34)
    join([[f(x+u*(1-2*i/w),h+v*(1-2*i/t),d+s) for u,v in corners]
          for s,i in ((-th/2,e),(-th/2+e,0),(th/2-e,0),(th/2,e))],mat)


def machine():
    start_kit()
    f=Wall(-Y,0)
    edge=lambda *args:edged(f,*args)
    def panel(x,h,d,w,t,area):
        u,v,a,b=area
        origin=len(vertices)
        for p in (0,1):
            for z in (0,1):
                glazing[len(vertices)]=((u+4+(1-p)*(a-8))/2048,1-(v+4+(1-z)*(b-8))/2048)
                vertices.append(f(x+(p-.5)*w,h+(z-.5)*t,d))
        n=origin
        faces.append((n,n+2,n+3,n+1))
        finishes.append(191)

    def wrap(x,h,d,r,t,i,count=32):
        for j in range(count+1):
            p=j/count
            angle=(p-.5)*2*pi
            for z in (0,1):
                glazing[len(vertices)]=((i%4*512+4+(1-p)*504)/2048,1-(i//4*512+4+(1-z)*504)/2048)
                vertices.append(f(x+r*sin(angle),h+(z-.5)*t,d+r*cos(angle)))
            if j:
                n=len(vertices)
                faces.append((n-4,n-2,n-1,n-3))
                finishes.append(191)

    for x in (-.425,.425):
        for z in (-.29,.255):
            turned(f(x,0,z),Z,[(0,.062),(.021,.063),(.026,.044),(.084,.041)],CAST,20)
            turned(f(x,.03,z),Z,[(0,.045),(.018,.045)],STEEL,6)
    edge(0,.951,-.022,1.06,1.764,.614,RED,.036)
    edge(0,.961,.291,1.047,1.735,.024,RECESS,.024)
    for x,h,w,t in [(0,1.116,1.04,1.393),(0,.169,1.04,.13),(-.346,.326,.348,.188),(.464,.326,.112,.188)]:
        edge(x,h,.357,w,t,.115,RED,.012)
    edge(0,1.397,.417,.994,.827,.025,TRIM,.033)
    edge(0,1.397,.433,.958,.788,.016,RECESS,.025)
    for side in (-1,1):
        f.jamb(side*.485,1.006,1.798,.455,.072,.024,ENAMEL)
        f.jamb(side*.467,1.021,1.781,.45,.011,.008,LAMP)
    for i in range(3):
        bottom=1.064+.246*i
        f.across(-.467,.467,bottom-.013,.459,.077,.047,ENAMEL)
        for j in range(10):
            x=(4.5-j)*.092
            k=((1,7,10,6,3,0,9,2,8,11),(0,0,2,5,8,1,6,9,4,11),(4,4,5,3,3,10,9,11,8,6))[i][j]
            colour=(BLUE,WAL,91,GREEN,IVORY,91,RED,CAST,123,64,HONEY,BLUE)[k]
            bottle=i==2 or k in (3,4,10)
            h=.143 if bottle else .102 if k in (1,7) else .123
            org=f(x,bottom+.015,.467)
            turned(org,Z,[(0,.024),(.005,.029),(.014,.032),(h-.012,.032),(h,.026)],colour,24)
            wrap(x,bottom+.015+h*.5,.467,.0324,h-.018,k)
            if bottle:
                turned(org,Z,[(h,.026),(h+.011,.02),(h+.021,.012),(h+.027,.012)],SILL,20)
                turned(org,Z,[(h+.026,.015),(h+.039,.015)],TRIM if j%2 else GREEN,20)
                for r in (.006,.138):
                    torus(org+Z*r,Z,.029,.0015,colour,24,5)
            else:
                torus(org+Z*h,Z,.026,.0019,CHROME,24,6)
                pipe(org+Z*h,org+Z*(h+.0015),.025,STEEL,24)
            hot=i==0 and j<5
            panel(x,bottom-.013,.498,.076,.022,(1024+256*(k%4),1536,256,112))
            panel(x,bottom-.034,.498,.084,.016,(1536 if hot else 1024,1648,256,88))
            edge(x,bottom-.059,.48,.077,.029,.03,IRON,.012)
            edge(x,bottom-.059,.496,.063,.018,.012,RED if hot else 64,.009)
            edge(x,bottom-.058,.503,.038,.005,.004,LAMP,.002)
        f.across(-.461,.461,bottom+.204,.46,.049,.006,LAMP)
    edge(-.281,.686,.426,.358,.521,.061,RECESS,.033)
    edge(-.282,.695,.462,.338,.489,.021,CAST,.029)
    edge(-.279,.865,.48,.27,.092,.013,IRON,.012)
    panel(-.279,.865,.488,.246,.069,(1024,1736,512,150))
    for r,m in ((.067,TRIM),(.055,IRON),(.049,STEEL)):
        pipe(f(-.362,.696,.471),f(-.362,.696,.505-.15*r),r,m,32)
    edge(-.362,.697,.501,.009,.065,.009,RECESS)
    panel(-.362,.791,.479,.139,.041,(1536,1886,512,162))
    edge(-.203,.704,.482,.139,.136,.03,IRON,.021)
    for r in (.02,.032,.043):
        torus(f(-.203,.704,.498),-Y,r,.0014,64,24,5)
    edge(-.247,.542,.481,.218,.071,.033,IRON)
    edge(-.247,.54,.499,.19,.008,.006,STEEL)
    panel(-.247,.585,.499,.137,.03,(1536,1736,512,150))
    pipe(f(-.39,.573,.469),f(-.39,.573,.51),.027,CHROME,24)
    bar(f(-.39,.573,.513),f(-.428,.506,.515),.029,.024,-Y,RED,.005)
    edge(.19,.761,.425,.487,.155,.024,ENAMEL,.025)
    panel(.19,.761,.438,.471,.134,(0,1536,1024,288))
    edge(.118,.326,.311,.58,.186,.015,RECESS)
    for x in (-.186,.422):
        edge(x,.326,.381,.033,.208,.161,IRON,.011)
        edge(x,.326,.463,.034,.203,.009,STEEL,.009)
        for z in (.248,.401):
            pipe(f(x,z,.466),f(x,z,.47),.0055,CHROME,10)
    for z,t in ((.244,.034),(.424,.035)):
        edge(.118,z,.385,.595,t,.175,IRON,.009)
    edge(.118,.26,.394,.566,.007,.15,STEEL)
    edge(.118,.446,.45,.613,.059,.051,CAST,.011)
    panel(.118,.446,.477,.292,.047,(0,1824,1024,224))
    edge(.118,.265,.467,.57,.017,.012,CHROME)
    edge(-.339,.315,.439,.161,.171,.034,RECESS,.027)
    edge(-.339,.322,.459,.13,.086,.023,STEEL,.017)
    edge(-.339,.3,.471,.105,.025,.018,IRON,.012)
    panel(-.339,.382,.461,.136,.029,(1024,1886,512,162))
    for j in range(5):
        f.across(-.464,.464,.112+.019*j,.427,.034,.009,IRON)
    for side in (-1,1):
        vent=Wall(side*X,.53)
        for i in range(13):
            vent.across(-.215,.21,.176+i*.017,.002,.009,.009,CAST)
            vent.across(-.213,.209,.18+i*.017,.007,.011,.005,RED)
        for h in (.28,.94,1.642):
            pipe(f(side*.522,h,.3),f(side*.522,h+.089,.3),.013,STEEL,16)
    checked_export(83,replace=True)
    start_kit()
    turned(f(0,0,0),Z,[(-.06,.025),(-.059,.028),(-.053,.0315),(-.048,.033),(.047,.033),(.054,.031),(.058,.027),(.059,.027)],STEEL,64)
    wrap(0,0,0,.03318,.097,0,64)
    for h,r in ((-.059,.026),(.059,.027),(.056,.026)):
        torus(f(0,h,0),Z,r,.0012,CHROME,48,8)
    for h in (-.051,.051):
        pipe(f(0,h,0),f(0,h+.001,0),.0327,BLUE,48)
    pipe(f(0,.0585,0),f(0,.05945,0),.026,CHROME,48)
    pipe(f(0,.0594,.015),f(0,.05967,.015),.0082,RECESS,36)
    for offset in (-.012,-.004):
        torus(f(0,.0601,offset),Z,.006,.0017,STEEL,24,8)
    pipe(f(0,.059,0),f(0,.061,0),.0021,CHROME,12)
    export(2514)
    start_kit()
    edge(0,-.063,0,.563,.121,.009,CAST,.009)
    edge(0,-.051,.005,.545,.077,.004,IRON,.008)
    for s in (-1,1):
        pipe(f(s*.273,0,0),f(s*.289,0,0),.007,STEEL,16)
    edge(0,-.102,.005,.44,.011,.012,STEEL)
    for j in range(3):
        edge(0,-.034-.013*j,.008,.056,.003,.004,ENAMEL)
    export(2515)
    start_kit()


def cabinet(f, first, span, count, base, levels):
    inc=span/count
    top=base+.368*levels+.036
    tones=(126,113,114,136,63,111,112,64,99,116,94,96)
    for j in range(count):
        x=first+j*inc
        f.across(x,x+inc,top/2,.025,.05,top,WAL)
        if base>.6:
            f.across(x+.04,x+inc-.04,base*.5,.187,.329,base-.04,WAL)
            mid=x+inc/2
            for side in (-1,1):
                a=mid+side*inc*.227
                w=inc*.45-.014
                edged(f,a,base*.515,.368,w,base-.135,.04,OAK,.016)
                edged(f,a,base*.515,.392,w-.09,base-.236,.016,WAL,.014)
                edged(f,a,base*.515,.406,w-.125,base-.277,.02,OAK,.012)
                for h in (base-.21,base-.37):
                    pipe(f(mid+side*.071,h,.409),f(mid+side*.071,h,.45),.009,BRASS,12)
                pipe(f(mid+side*.071,base-.37,.45),f(mid+side*.071,base-.21,.45),.008,BRASS)
        for row in range(levels):
            shelf=base+row*.368
            f.across(x+.027,x+inc-.027,shelf,.214,.374,.034,OAK,.005)
            f.across(x+.03,x+inc-.03,shelf-.003,.406,.016,.045,WAL,.005)
            f.across(x+.03,x+inc-.03,shelf+.009,.416,.006,.005,HONEY,.001)
            a=x+.057
            end=x+inc-.058
            floor=shelf+.017
            if (row+2*j)%4==0:
                end-=.32
                for k in range(4):
                    w=.262-.011*k
                    edged(f,end+.16,floor+.027+.054*k,.233,w,.054,.197,tones[(k+j*3)%len(tones)])
                    f.across(end+.044,end+.246,floor+.026+.054*k,.332,.007,.038,PAPER)
            while a<end-.035:
                stamp=rng.choice(tones)
                h=rng.uniform(.217,.307)
                for k in range(rng.choice((2,3,4,7))):
                    w=rng.uniform(.022,.054)
                    if a+w>end: break
                    d=rng.uniform(.298,.354)
                    thick=rng.uniform(.135,.199)
                    t=h+rng.uniform(-.01,.012)
                    ink=HONEY if stamp in (126,136,96,99) else PAPER if stamp not in (112,94,111) else MAROON
                    # Bound pages sit between covers, with a curved spine and raised foil bands.
                    f.across(a+.002,a+w-.002,floor+t*.5,d-thick*.5,thick-.007,t-.007,111,.002)
                    for offset in (.0013,w-.0013):
                        f.jamb(a+offset,floor,floor+t,d-thick*.5,thick,.0026,stamp,.0008)
                    bar(f(a+w/2,floor,d),f(a+w/2,floor+t,d),.013,w,f.out,stamp,.005)
                    for y in (.125,.77,.812):
                        f.across(a+.003,a+w-.003,floor+y*t,d+.0069,.0014,.003,ink,.0004)
                    f.jamb(a+w/2,floor+.37*t,floor+.64*t,d+.0069,.0017,w*.25,ink,.0005)
                    a+=w+.0018
                if a+.054>end: break
        # A shared fluted stile and corbel at each bay.
    for i in range(count+1):
        x=first+i*inc
        f.jamb(x,.014,top,.223,.414,.076,WAL,.007)
        f.jamb(x,.1,top-.05,.437,.029,.094,OAK,.006)
        for off in (-.027,0,.027):
            pipe(f(x+off,.114,.45),f(x+off,top-.11,.45),.005,HONEY,8)
        for h,width in ((.089,.11),(top-.091,.116),(top-.036,.138)):
            f.across(x-width/2,x+width/2,h,.415,.093,.046,WAL,.007)
    for h,w,t,mat in ((.048,.472,.091,WAL),(top+.005,.452,.071,OAK),(top+.053,.484,.029,HONEY),(top+.086,.516,.052,WAL)):
        f.across(first-.065,first+span+.065,h,w/2,w,t,mat,.008)
    assert top+.112 < 3.19


def shelves():
    start()
    cabinet(Wall(X,3.032),8.62,5.128,4,.946,5)
    checked_export(104,lambda m,x,z,h:(x> -3.80)&(z>8.49)&(h<3.12))
    start()
    cabinet(Wall(-Y,-6.095),-1.012,5.734,4,.146,6)
    # Mitred return where the upstairs dado stops at the stair opening.
    box(6.074,6.624,2.78,.034,.10,.086,WAL,.004)
    checked_export(115,lambda m,x,z,h:(z>5.471)&(z<6.232)&(x<1.28)&(x> -4.952)&(h<2.692),revise=library_trim)


def padded(f,x,h,d,w,height,depth,mat,lean=0,piping=True):
    # Superelliptic horizontal sections and soft welting; the contact plane is h+height/2.
    def power(x,k):return math.copysign(abs(x)**k,x)
    def contour(t,extra=0):
        k=cos(t)**.39
        y=h+height*.5*power(sin(t),.39)
        return [f(x+(w*.5*k+extra)*power(cos(a),.34),y,d-(depth*.5*k+extra)*power(sin(a),.34)+(y-h)*lean)
                for a in angles(40)]
    join([contour(t) for t in np.linspace(-1.569,1.569,17)],mat)
    if piping:
        ring=contour(.74)
        for a,b in zip(ring,ring[1:]+ring[:1]): pipe(a,b,.0038,mat,6)


def salon():
    start()
    for cx,cz,tone in ((3.32,10.91,SAGE),(-5.624,3.107,MAROON)):
        for sign in (-1,1):
            x=cx*sign
            f=Wall(sign*Y,cz*sign+(1.461 if sign>0 else 1.46))
            f.across(x-1.29,x+1.29,.286,-.452,.025,.057,WAL)
            f.across(x-1.222,x+1.222,.286,-.466,.009,.009,HONEY)
            padded(f,x,.635,.384,2.566,.873,.193,tone,.049,False)
            for s in (-1,1):
                u=x+s*1.201
                padded(f,u,.468,.012,.23,.432,.94,tone)
                pipe(f(u,.683,-.425),f(u,.683,.406),.128,tone,28)
                for r,dep,finish in ((.123,-.449,tone),(.076,-.455,tone),(.021,-.465,BRASS)):
                    pipe(f(u,.683,-.423),f(u,.683,dep),r,finish,24)
                for t in angles(14):
                    k=f(u+.094*sin(t),.683+.094*cos(t),-.448)
                    pipe(k,k-f.out*.005,.005,BRASS,8)
            for j in (-1,0,1):
                u=x+.72*j
                padded(f,u,.441,-.096,.717,.196,.732,tone)
                padded(f,u,.792,.219,.715,.536,.246,tone,.132)
                for off in (-.156,.156):
                    pipe(f(u+off,.793,.124),f(u+off,.793,.087),.017,111,12)
    def old_sofa(m,x,z,h):
        area=((abs(x-3.32)<1.36)&(abs(z-10.91)>.91)&(abs(z-10.91)<2.01))|((abs(x+5.624)<1.36)&(abs(z-3.107)>.91)&(abs(z-3.107)<2.01))
        return area & (h>.114) & (h<1.11) & ((m in (SAGE,MAROON))|((m==111)&(h>.76)&(h<.824)))
    checked_export(119,old_sofa)


def dining():
    start()
    # Two chairs at the west end face down the long axis of the table.
    f=Wall(-Y,0)
    for s in (-1,1):
        x=7.19+s*.425
        d=-6.45
        for side in (-1,1):
            a=x+side*.227
            for q in (-1,1):
                turned(f(a,.023,d+q*.205),Z,[(0,.028),(.055,.026),(.078,.021),(.25,.032),(.274,.038),(.328,.033),(.415,.04)],OAK,16)
            f.jamb(a,.414,1.118,d-.227,.056,.056,OAK,.008)
            turned(f(a,1.118,d-.227),Z,[(0,.039),(.017,.038),(.024,.027),(.051,.016)],BRASS,16)
        f.across(x-.264,x+.264,.446,d,.536,.065,WAL)
        padded(f,x,.532,d,.554,.134,.552,MAROON)
        padded(f,x,.849,d-.216,.414,.477,.109,MAROON,-.072)
        f.across(x-.273,x+.273,1.119,d-.242,.074,.087,OAK,.008)
        for side in (-1,1):
            for h in np.arange(.679,1.067,.049).tolist():
                pipe(f(x+side*.17,h,d-.21),f(x+side*.17,h,d-.157),.007,BRASS,8)
    checked_export(107,lambda m,x,z,h:(abs(x+7.19)<.68)&(abs(z-6.394)<.34)&(h<1.21),revise=dining_trim)


def strip_old_wash_walls(raw, parts):
    # BGShell uses (-x, height, -depth). Keep exterior returns, drapery,
    # corridor window, full wood floor, ceiling and the bathroom entry.
    xyz = raw[:,:3]*(-1.,1.,-1.)
    out=[]
    for m,idx in parts:
        if m==64:
            # Pantry side is enamel, dining side continues the walnut dado.
            x,h,d=xyz[idx].mean(1).T
            walnut=(x>-9.804)&(x<-9.60)&(d>6.68)&(d<8.59)&(h<2.62)
            if walnut.any():out.append((WAL,idx[walnut]))
            idx=idx[~walnut]
        if m in (OAK,WAL,HONEY,120,IVORY,124,143):
            tri=xyz[idx]
            lo=tri.min(axis=1)
            hi=tri.max(axis=1)
            inside=(lo[:,0]>-14.895)&(lo[:,0]<-9.90)&(hi[:,0]<-9.701)
            inside&=(lo[:,1]>4.30)&(hi[:,1]<7.74)&(lo[:,2]>2.984)&(hi[:,2]<6.682)
            if m in (OAK,124):
                fittings=(lo[:,0]>-14.84)&(hi[:,0]<-14.6)&(lo[:,2]>6.17)&(hi[:,1]<7.4)
                inside&=~fittings
            idx=idx[~inside]
        out.append((m,idx))
    return raw,out


def wash_walls():
    floor,ceiling=4.32,7.71
    def run(f,l,r):
        f.across(l,r,(floor+ceiling)*.5,0,.204,ceiling-floor,143,.002)
        for y,d,h,finish in ((.099,.249,.198,WAL),(.202,.26,.04,OAK),(.226,.242,.027,HONEY),
                            (3.23,.251,.035,120),(3.267,.269,.046,IVORY),
                            (3.306,.295,.046,120),(3.358,.329,.063,IVORY)):
            f.across(l,r,floor+y,0,d,h,finish,.004)
    def doorway(f,l,r,center):
        a,b=center-.605,center+.605
        run(f,l,a)
        run(f,b,r)
        f.across(a,b,(floor+2.37+ceiling)*.5,0,.204,ceiling-floor-2.37,143)
        for edge in (a,b):
            f.jamb(edge,floor,floor+2.365,0,.277,.118,OAK,.004)
            f.jamb(edge,floor,floor+.297,0,.291,.123,WAL,.005)
            for side in (-1,1):
                f.jamb(edge,floor+.297,floor+2.36,side*.144,.022,.072,WAL,.004)
                f.jamb(edge,floor+.297,floor+2.36,side*.156,.009,.037,HONEY,.002)
        for y,w,d,h,finish in ((2.383,.736,.311,.127,OAK),(2.463,.778,.346,.057,WAL),
                              (2.505,.786,.362,.03,HONEY),(3.274,.605,.262,.066,IVORY),
                              (3.35,.605,.328,.079,120)):
            f.across(center-w,center+w,floor+y,0,d,h,finish,.005)
        f.across(a+.059,b-.059,floor+.009,0,.288,.013,HONEY,.003)
    doorway(Wall(Y,3.18),-14.898,-12.462,-13.22)
    doorway(Wall(X,12.36),.102,6.39,1.40)
    run(Wall(Y,6.49),-12.462,-9.701)


def dressing_room():
    # In BGShell, local -X goes from the porch towards the end window.
    # The new work occupies the old alcove between depth .103 and 2.057.
    entrance=Wall(X,-5.17)
    for edge in (.194,1.954):
        entrance.jamb(edge,.002,2.698,0,.153,.141,OAK,.007)
        entrance.jamb(edge,.006,.29,0,.192,.182,WAL,.009)
        entrance.jamb(edge,.29,.325,0,.176,.16,HONEY)
        entrance.jamb(edge,2.51,2.627,0,.177,.191,WAL)
    entrance.across(.118,2.039,3.395,0,.108,1.422,143)
    for h,thick,wide,mat in ((2.622,.118,.196,WAL),(2.703,.057,.229,OAK),
                              (2.742,.022,.243,HONEY),(2.781,.067,.262,WAL)):
        entrance.across(.118,2.038,h,0,wide,thick,mat,.005)
    # Gathered, tied-back curtains leave a clear passage for the player and camera.
    pipe(entrance(.187,2.542,-.118),entrance(1.95,2.542,-.118),.017,BRASS,16)
    for edge,sign in ((.264,1),(1.88,-1)):
        for j in range(7):
            torus(entrance(edge+sign*(.034+.064*j),2.54,-.118),Y,.032,.005,BRASS,16)
        rings=[]
        for h,w in ((.041,.329),(.118,.318),(.57,.211),(.98,.148),(1.03,.132),
                    (1.125,.165),(1.53,.251),(2.07,.383),(2.43,.455),(2.513,.46)):
            points=[]
            for i in range(49):
                u=i/48
                wave=sin(12*pi*u+.33*h)
                points.append(entrance(edge+sign*w*u,h+.011*wave,-.119+.044*wave))
            loop=[p+X*.006 for p in points]+[p-X*.006 for p in points[::-1]]
            rings.append(loop if sign==1 else loop[::-1])
        join(rings,SAGE)
        hub=entrance(edge+.07*sign,1.036,-.12)
        turned(hub,Z,[(-.036,.095),(-.031,.103),(.031,.103),(.036,.096)],BRASS)
        pipe(hub+X*.096,hub+X*.11-Z*.14,.005,BRASS)
        turned(hub+X*.11-Z*.14,-Z,[(0,.013),(.028,.019),(.087,.034)],HONEY)

    # Fitted wardrobe, closed raised-panel doors and an open hanging bay.
    f=Wall(-Y,-2.012)
    left,mid,right=-7.754,-6.399,-5.546
    f.across(left,right,1.169,.019,.036,2.305,WAL)
    for h,t,d,mat in ((.066,.122,.531,WAL),(.145,.039,.554,OAK),(.476,.057,.531,OAK),
                      (1.953,.049,.523,OAK),(2.293,.061,.535,WAL),
                      (2.34,.035,.561,HONEY),(2.384,.056,.588,OAK)):
        f.across(left-.042,right+.042,h,d*.5,d,t,mat,.006)
    for x in (left,mid,right):
        f.jamb(x,.142,2.299,.255,.496,.057,OAK,.006)
        f.jamb(x,.154,2.295,.514,.021,.073,WAL,.004)
        f.jamb(x,.171,2.276,.527,.012,.022,HONEY,.003)
    def knob(x,h):
        turned(f(x,h,.535),-Y,[(0,.029),(.009,.029),(.02,.009),(.04,.018),
                                  (.05,.023),(.067,.018),(.072,.006)],BRASS,16)
    for k in (-1,1):
        center=(mid+right)*.5
        x=center+k*.194
        edged(f,x,1.216,.504,.381,2.083,.05,OAK,.013)
        for h,high in ((.537,.581),(1.546,1.283)):
            edged(f,x,h,.531,.291,high,.023,WAL,.014)
            edged(f,x,h,.545,.25,high-.046,.017,OAK,.011)
        knob(center+k*.06,1.138)
        x=(left+mid)*.5+k*.318
        edged(f,x,.305,.509,.623,.267,.059,WAL,.015)
        edged(f,x,.305,.542,.558,.21,.018,OAK,.018)
        knob(x,.313)
    rod=lambda x:f(x,1.828,.26)
    pipe(rod(left),rod(mid),.016,BRASS,16)
    for j in range(7):
        x=left+.145+.171*j
        hook=[f(x,1.824+.036*sin(t),.26+.036*cos(t)) for t in np.linspace(0,4.65,12)]
        hook.extend((f(x,1.764,.26),f(x,1.733,.26)))
        bend(hook,X,.006,BRASS)
        for sign in (-1,1):
            bar(f(x,1.732,.26),f(x,1.642,.26+.201*sign),.019,.025,X,HONEY,.005)
        pipe(f(x,1.64,.069),f(x,1.64,.451),.008,HONEY)
        if j in (2,6): continue
        hems=(.665,.764,0,.821,.707,.609,0)
        bands=[]
        for h,w,r in ((hems[j],.237,.079),(hems[j]+.068,.232,.076),(1.20,.196,.059),
                      (1.518,.211,.06),(1.655,.218,.051),(1.727,.063,.033)):
            bands.append([f(x+r*cos(t)+.008*cos(5*t),h+.011*sin(t*3),.26+w*sin(t)) for t in angles(24)])
        join(bands,[IVORY,SAGE,WAL,MAROON,IVORY,BLUE,WAL][j])
    for i in range(3):
        x=left+.248+.428*i
        edged(f,x,2.091,.242,.378,.22,.366,[PAPER,SAGE,PAPER][i],.01)
        edged(f,x,2.211,.242,.393,.039,.38,WAL,.008)
        edged(f,x,2.103,.43,.13,.056,.011,BRASS,.005)
        edged(f,x,2.103,.437,.103,.036,.006,PAPER,.003)



    # Cheval mirror with brass pivots, a carved crest and paired trestle feet.
    # The live reflection receiver in AnzuMirrors sits 3.5 mm in front of the glass.
    mirror=Wall(X,-10.34)
    c=1.021
    edged(mirror,c,1.122,-.04,1.008,2.002,.058,WAL,.035)
    edged(mirror,c,1.122,0,.896,1.886,.025,127,.012)
    for side in (-1,1):
        x=c+side*.563
        mirror.jamb(x,.044,.123,0,.565,.091,WAL,.015)
        for d in (-.234,.234):
            turned(mirror(x,.008,d),Z,[(0,.038),(.031,.048),(.051,.04)],OAK)
        turned(mirror(x,.115,0),Z,[(0,.051),(.097,.057),(.131,.032),(.876,.032),
                                    (.919,.047),(1.09,.047),(1.122,.03),(1.734,.028),
                                    (1.768,.048),(1.801,.034),(1.846,.009)],OAK,20)
        turned(mirror(x,1.123,0),Y*side,[(-.075,.031),(.05,.031),(.067,.045),(.089,.028)],BRASS)
        for dx,w,d,mat in ((.489,.067,.017,OAK),(.452,.013,.031,BRASS),(.512,.013,.01,WAL)):
            mirror.jamb(c+side*dx,.116,2.128,d,.04,w,mat,.004)
        for dz,w,d,mat in ((.977,.067,.017,OAK),(.948,.013,.031,BRASS)):
            mirror.across(c-.495,c+.495,1.122+side*dz,d,.04,w,mat,.004)
    for z,r,mat in ((2.109,.027,OAK),(2.131,.008,BRASS)):
        bend([mirror(c+.48*cos(t),z+.105*sin(t)**2,.002) for t in np.linspace(0,pi,29)],X,r,mat)
    boss=mirror(c,2.174,.036)
    for t in angles(4):
        turned(boss+(Y*sin(t)+Z*cos(t))*.034,X,[(0,.02),(.01,.028),(.019,.011)],SAGE,14)
    turned(boss,X,[(0,.021),(.019,.018),(.023,.011)],BRASS,16)
    # Opal schoolhouse pendants, with separate mirror lamps for the face.
    # Positions match AnzuLamps::House and the reflection plane at x=10.324.
    for x,d in ((6.684,.85),(8.883,1.021)):
        p=room(x,d,2.717)
        turned(p,Z,[(.293,.038),(.432,.023),(1.11,.019),(1.152,.043),(1.176,.048),
                    (1.191,.097),(1.214,.129),(1.226,.133)],BRASS,24)
        turned(p,Z,[(.009,.022),(.026,.069),(.046,.121),(.079,.151),(.115,.164),
                    (.181,.166),(.241,.132),(.283,.078),(.322,.058)],81,36)
        torus(p+Z*.129,Z,.166,.0041,BRASS,32)
        turned(p,Z,[(.287,.082),(.301,.083),(.317,.062),(.348,.058),(.369,.03)],BRASS,24)
        turned(p,Z,[(0,.013),(.019,.036),(.028,.039)],BRASS,20)
    for s in (-1,1):
        u=c+s*.563
        p=mirror(u,1.871,.109)
        bend([mirror(u,1.792,.0),mirror(u,1.792,.079),p-Z*.055,p],Y,.014,BRASS)
        turned(p,Z,[(0,.023),(.02,.039),(.034,.048),(.039,.048)],BRASS,24)
        turned(p,Z,[(.035,.041),(.051,.061),(.089,.071),(.152,.073),(.184,.054),(.201,.031),(.208,.009)],81,24)
        torus(p+Z*.048,Z,.062,.003,BRASS,24)
    # A woven runner leaves the timber threshold and the mirror feet clear.
    for extra,h,k in ((.0,.011,MAROON),(.046,.014,PAPER),(.063,.017,MAROON),(.105,.020,SAGE)):
        bar(Vec((-9.88+extra,1.069,h)),Vec((-5.54-extra,1.069,h)),.005,.789-2*extra,Z,k,.001)


def dining_wall():
    start()
    # Fill only the 6.72 m opening to the left when facing the west mirror.
    # Both rooms still have individual access on the hall side.
    f=Wall(-Y,-6.2)
    # Seat the infill behind both jambs. The old ends left two 5 cm
    # slots between the dining panel and the salon, above the walnut cap.
    f.across(2.443,9.177,1.409,0,.194,2.818,128)
    for s in (-1,1):
        f=Wall(-Y*s,-6.2*s)
        mid=s*5.81
        f.across(mid-3.29,mid+3.29,.542,.103,.021,1.08,WAL)
        for j in range(9):
            x=mid+(j-4)*.718
            edged(f,x,.581,.127,.676,.832,.032,OAK,.008)
            edged(f,x,.581,.146,.602,.761,.024,WAL,.012)
            edged(f,x,.581,.161,.568,.724,.018,OAK,.01)
        for h,t,d,k in ((.097,.194,.166,WAL),(.197,.045,.18,HONEY),(1.038,.081,.163,WAL),(1.111,.055,.186,OAK),(1.15,.028,.149,HONEY)):
            f.across(mid-3.291,mid+3.291,h,d-.03,.069,t,k,.005)
        for side in (-1,1):
            x=mid+side*2.24
            edged(f,x,1.913,.136,.235,.394,.069,WAL,.04)
            pipe(f(x,1.809,.154),f(x,1.809,.327),.02,BRASS,16)
            turned(f(x,1.809,.327),Z,[(0,.041),(.029,.067),(.045,.036),(.15,.021),(.163,.081)],BRASS)
            turned(f(x,1.972,.327),Z,[(0,.142),(.167,.082),(.184,.074)],125)
            for y,r in ((1.974,.142),(2.156,.074)): torus(f(x,y,.327),Z,r,.004,BRASS)
    # Raised exterior gutter edges, clips, rainheads and downpipes.
    for s in (-1,1):
        f=Wall(-Y*s,0 if s==1 else 14)
        left,right=sorted((-11.12*s,15.12*s))
        for h in (4.169,7.873):
            f.across(left,right,h,.297,.129,.051,96,.006)
            f.across(left,right,h+.043,.352,.021,.063,CAST,.005)
            f.across(left,right,h+.079,.356,.027,.017,STEEL)
        for x in (left+.217,right-.217):
            pipe(f(x,.176,.231),f(x,7.674,.231),.049,CAST,20)
            for h in (.22,1.582,3.054,4.15,5.642,7.453):
                pipe(f(x,h,.119),f(x,h,.22),.015,CAST)
                torus(f(x,h,.231),Z,.05,.008,STEEL)
            pipe(f(x,7.656,.231),f(x,7.856,.297),.049,CAST,16)
            pipe(f(x,.18,.231),f(x,.062,.386),.049,CAST,16)
    # Three internal partitions used to finish in the middle of a pane.
    # Carry each wall into the nearest sash stile with a full-depth box
    # mullion. Returns cover the wall ends on both sides of the glazing.
    for left,right,depth,storey in ((-1.989,-1.676,14.,0.),(-9.877,-9.677,0.,0.),(5.882,6.123,0.,4.32)):
        center=(left+right)*.5
        width=right-left
        box(center,depth,storey+1.83,width,.248,1.954,121,.004)
        for sign in (-1,1):
            box(center,depth+sign*.127,storey+1.83,width+.014,.02,1.948,121,.003)
            for edge in (left,right):
                box(edge,depth+sign*.139,storey+1.83,.025,.016,1.94,120,.003)
    wash_walls()
    dressing_room()
    checked_export(120,revise=lambda raw,parts: rear_reveals(*strip_old_wash_walls(raw,parts),True))


def wash_fixtures(raw, parts):
    # BG008 faces the other way round to BGShell, and its pivot is upstairs.
    raw=raw.copy()
    x=raw[:,0].copy()-4.
    z=raw[:,2].copy()+14.
    h=raw[:,1]
    result=[]
    move={k:[] for k in ('case','linen','radiator','light')}
    for m,idx in parts:
        cx,cz,ch=(v[idx].mean(1) for v in (x,z,h))
        remove=np.zeros(len(idx),dtype=bool)
        if m in (98,130,131):
            # Replace all old blue tiles, in particular those crossing the tub window.
            remove[:]=True
        if m in (63,94,97,121,133):
            tx=x[idx]
            tz=z[idx]
            remove|=(tx.min(1)>-5.82)&(tx.max(1)<-5.26)&(tz.min(1)>2.58)&(tz.max(1)<3.93)&(h[idx].min(1)>1.232)
        if m in (94,97,129,IVORY):
            remove|=(cz>2.96)&(cz<3.36)&(cx< -13.26)&(ch>.89)
        if m==129:
            remove|=(abs(cz)<.03)&(cx< -13.)
        if m==97:
            remove|=(ch<.03)&(np.ptp(x[idx],axis=1)>8.)
            remove|=(ch<.03)&(np.ptp(z[idx],axis=1)>6.)
        if m in (97,109,67,133,94,63,121):
            move['case'].append(idx[(cx< -11.7)&(cx> -13.32)&(cz>.194)&(cz<1.14)&(ch<1.22)&~remove])
        if m in (63,94,118):
            move['linen'].append(idx[(cx< -14.6)&(cz>1.51)&(cz<2.7)])
        if m in (97,99):
            move['radiator'].append(idx[(cx< -13.)&(cz>3.32)&(cz<3.62)&(ch<.78)])
        if m in (67,81):
            move['light'].append(idx[(cx< -12.)&(cz<2.)&(ch>2.7)])
        result.append((m,idx[~remove]))
    case,linen,radiator,light=(np.unique(np.concatenate(t)) for t in move.values())
    raw[case,0]=-12.17+(z[case]-.206)+4.
    raw[case,2]=4.64-(x[case]+12.524)-14.
    raw[case,3],raw[case,5]=raw[case,5].copy(),-raw[case,3].copy()
    raw[linen,0]+=2.65
    raw[linen,2]+=.92
    raw[radiator,2]-=3.18
    raw[light,0]-=.76
    return raw,result


def washroom():
    start()
    # Vanity sash in the small washroom. The adjoining bath uses the shell's sash.
    f=Wall(-Y,-14.)
    x=10.044
    f.across(-x-.524,-x+.524,1.544,0,.01,1.034,132,.001)
    f.across(-x-.663,-x+.663,.923,.07,.356,.062,IVORY,.008)
    f.across(-x-.647,-x+.647,.892,.213,.051,.019,STEEL)
    for side in (-1,1):
        f.jamb(-x+side*.526,1.014,2.072,.038,.027,.018,STEEL)
        f.across(-x-.533,-x+.533,1.544+side*.514,.039,.027,.021,STEEL)
    checked_export(109,revise=wash_fixtures)


def leaf(model):
    start()
    # Three hinge knuckles on the actual hinge axis, mortise lock, face plates.
    for h in (.254,1.123,2.034):
        for i in range(5):
            y=h+i*.026
            turned(Vec((-.004,0,y)),Z,[(0,.011),(.004,.014),(.022,.014),(.025,.011)],BRASS,16)
    for side in (-1,1):
        f=Wall(-Y*side,0)
        for k in (.28,1.149,2.06):
            edged(f,-.047*side,k,.044,.069,.085,.008,BRASS,.005)
            for t in (-.024,.024): pipe(f(-.061*side,k+t,.046),f(-.061*side,k+t,.051),.005,STEEL)
        edged(f,-.896*side,.923,.047,.055,.094,.016,BRASS,.018)
        pipe(f(-.896*side,.929,.054),f(-.896*side,.929,.06),.009,RECESS)
        f.jamb(-.896*side,.903,.931,.061,.002,.006,RECESS)
    checked_export(model,revise=pantry_door if model==127 else None)


def heritage():
    start()
    f=Wall(-X,0)
    for i in range(-5,6):
        x=i*1.548
        for h in (1.94,4.78):
            if i==0 and h<3: continue
            # Recessed double sash and flashing at the stone drip.
            for u in (-.376,.376):
                f.jamb(x+u,h-.83,h+.805,.167,.059,.028,CAST)
            for t in (-.424,.006,.42):
                f.across(x-.399,x+.399,h+t,.157,.039,.021,CAST)
            f.jamb(x,h-.834,h+.798,.152,.044,.024,CAST)
            f.across(x-.544,x+.544,h-.839,.178,.245,.014,STEEL)
            f.across(x-.544,x+.544,h-.866,.293,.015,.041,CAST)
            for s in (-1,1):
                for y in (-.544,.548):
                    pipe(f(x+s*.426,h+y,.205),f(x+s*.426,h+y,.231),.014,BRASS)
    for side in (-1,1):
        for h in (1.147,2.982,4.464,5.931):
            torus(f(8.756*side,h,.141),Z,.062,.009,CAST)
        u=side*1.109
        for k in range(3):
            r=.162-.013*k
            torus(f(u,2.815,.365),f.along,r,.013,CAST)
    checked_export(234)
    start()
    f=Wall(Y,0)
    for side in (-1,1):
        for x in (2.12,2.37,2.62):
            for t in (.316,2.603,3.014,7.363):
                turned(f(x*side,t,.36),Z,[(0,.125),(.039,.149),(.061,.151),(.083,.131),(.089,.122)],IVORY,24)
        for x in (5.38,6.03):
            for i in (-1,1):
                f.jamb(side*x+i*.25,1.625,4.09,.444,.104,.064,IVORY,.009)
            for h in (1.676,4.046):
                f.across(side*x-.306,side*x+.306,h,.458,.122,.076,80,.012)
        for i in range(14):
            # Jointed stone voussoirs following the two original pointed arches.
            for h,r,rise,offset in ((2.89,1.91,1.39,.525),(7.647,1.858,2.44,.365)):
                def curve(t):
                    a=pi*t/42
                    return f(side*r*(2*cos(a)-1),h+rise*sin(a)/.8660254,offset)
                bar(curve(i+.018),curve(i+.982),.092,.082,f.out,121 if i%4 else 120,.008)
    checked_export(235)


def ishikawa():
    start()
    # Identify reveals from the actual glazing geometry, including stepped
    # floors and the separate buildings contained in this single street mesh.
    raw,groups=original(87)
    windows={}
    for m,idx in groups:
        if m!=84:continue
        for tri in raw[idx,:3]:
            span=np.ptp(tri,0)
            if not .91<span[1]<2.18:continue
            if span[0]<.004 and 1.0<span[2]<2.12:
                axis=0;sign=1
            elif span[2]<.004 and 1.0<span[0]<2.12:
                axis=2;sign=-1 if tri[0,2]>0 else 1
            else:continue
            horizontal=tri[:,2] if axis==0 else tri[:,0]*sign
            l,r=float(horizontal.min()),float(horizontal.max())
            b,t=float(min(tri[:,1])),float(max(tri[:,1]))
            key=axis,sign,*(round(q,2) for q in (l,r,b,t))
            plane=sign*float(tri[0,axis])
            windows[key]=max(plane,windows.get(key,-100))
    for (axis,sign,l,r,b,t),plane in windows.items():
        # A side face looks along +X, with local right in Blender +Y.
        if axis==0: l,r=-r,-l
        f=Wall(X if axis==0 else -Y*sign,plane)
        for x in (l,r):
            f.jamb(x,b,t,.016,.072,.048,CAST,.004)
        for h in (b+.021,t-.018):
            f.across(l,r,h,.017,.063,.037,CAST)
        f.across(l-.051,r+.051,b-.029,.069,.222,.034,STEEL)
        f.across(l-.048,r+.048,b-.049,.172,.029,.036,CAST)
        f.jamb((l+r)/2,b,t,.037,.046,.029,CAST)
        for s in (-1,1):
            x=(l+r)*.5+s*.04
            pipe(f(x,b+.58,.051),f(x,b+.673,.051),.007,STEEL,8)
    print('Ishikawa window assemblies:',len(windows))
    checked_export(87)


roomkit=root/'Tools'/'YamateRooms.py'
exec(compile(roomkit.read_text(encoding='utf-8-sig'),str(roomkit),'exec'))

machine()
shelves()
salon()
dining()
dining_wall()
washroom()
for leaf_id in range(124,129):leaf(leaf_id)
heritage()
ishikawa()


def bedrooms():
    for id,locations in ((105,((-4.74,2.6),(-4.74,5.0))),(111,((-10.70,11.429),(9.37,11.429)))):
        start()
        for x,z in locations:
            # Face of the headboard on local +x. Inset timber field and a curved top rail.
            f=Wall(X,-x-1.048)
            wood=HONEY if id==105 else WAL
            if x>-12 and x<-9:
                for u in range(-5,6):
                    a=z+.11*u
                    turned(f(a,.36,.033),Z,[(0,.015),(.172,.012),(.227,.024),(.271,.012),(.571,.012)],HONEY,12)
            else:
                edged(f,z,.864,.041,1.208,.302,.044,wood,.038)
                edged(f,z,.864,.065,1.171,.269,.025,IVORY,.034)
                for j in range(3):
                    a=z+.383*(j-1)
                    edged(f,a,.86,.081,.358,.218,.015,121 if id==105 else 111,.026)
                    for u in (-.151,.151):
                        for h in (.777,.944):
                            pipe(f(a+u,h,.085),f(a+u,h,.095),.006,BRASS,10)
            for a in (-1,1):
                for u in (-1,1):
                    front=Vec((-x-a*1.052,z+u*.682,0))
                    for h,r in ((.074,.053),(.236,.056),(.61 if a<0 else 1.001,.058)):
                        torus(front+Z*h,Z,r,.006,BRASS,20)
                    turned(front,Z,[(0,.057),(.014,.062),(.026,.055),(.089,.052)],wood,16)
            # Mortised side rails and brass bed bolts below the fall of the quilt.
            for s in (-1,1):
                g=Wall(Y*s,z*s+.671)
                u=x*s
                g.across(u-1.028,u+1.028,.243,.004,.019,.052,wood)
                for k in (-1,1):
                    pipe(g(u+k*.974,.248,.01),g(u+k*.974,.248,.024),.017,BRASS,16)
        checked_export(id,revise=bedroom_trim if id==111 else None)


def kitchen():
    start()
    f=Wall(-X,-14.04)
    for j in range(4):
        z=4.887-j*1.104
        for s in (-1,1):
            x=-z+s*.267
            for h,height,d in ((.438,.791,.019),):
                edged(f,x,h,d,.511,height,.036,IVORY,.013)
                edged(f,x,h,d+.021,.446,height-.083,.016,73,.016)
                v=h+(.275 if h<1 else -.313)
                pipe(f(x-.112,v,d+.072),f(x+.112,v,d+.072),.009,STEEL,12)
                for t in (-.094,.094):
                    pipe(f(x+t,v,d+.024),f(x+t,v,d+.072),.012,CHROME)
    # A vented hood in the pier between the two west kitchen windows.
    # Worktop height, burners, gas controls and cooking targets stay fixed.
    mid=2.937
    for z in (1.69,4.18):
        box(-14.854,z,.956,.152,1.559,.043,120,.009)
        box(-14.841,z,.992,.038,1.537,.04,IVORY,.006)
    box(-14.864,mid,1.461,.059,.808,1.042,STEEL,.009)
    for s in (-1,1):
        box(-14.827,mid+s*.389,1.466,.032,.021,1.039,CHROME,.005)
    box(-14.682,mid,3.066,.429,.434,2.094,IVORY,.019)
    box(-14.506,mid,1.978,.763,.846,.127,IVORY,.019)
    box(-14.509,mid,1.918,.761,.845,.024,STEEL,.006)
    box(-14.55,mid,1.903,.518,.678,.018,CAST,.003)
    for k in range(15):
        box(-14.776+k*.032,mid,1.891,.012,.646,.013,STEEL,.003)
    for k in range(4):
        box(-14.119,mid+.151+k*.041,1.982,.018,.028,.026,CAST,.004)
    box(-14.231,mid,1.898,.054,.563,.021,81,.006)
    f=Wall(X,11.017)
    for h in np.arange(.125,.285,.019).tolist():
        f.across(5.626,6.59,h,.005,.011,.012,CAST)
        f.across(5.626,6.59,h+.006,.011,.006,.006,STEEL)
    edged(f,6.109,.867,-.026,1.097,.017,.035,RECESS)
    for u in (5.631,6.587):
        for h in (.168,1.954):
            pipe(f(u,h,-.009),f(u,h,.007),.009,STEEL)
    # Cooktop set into the opposite countertop. Burner rings and trivets sit on the glass.
    edged_top=Vec((14.426,3.18,.935))
    bar(edged_top-Y*.548,edged_top+Y*.548,.024,.721,Z,CAST,.007)
    for v in (-.263,.263):
        p=edged_top+Y*v
        for radius in (.179,.15,.078):torus(p+Z*.019,Z,radius,.008,IRON,40)
        turned(p+Z*.014,Z,[(0,.074),(.024,.074),(.026,.07),(.033,.071)],STEEL,32)
        for t in angles(6):
            u=X*cos(t)+Y*sin(t)
            bar(p+u*.086+Z*.049,p+u*.18+Z*.049,.016,.018,Z,IRON)
            pipe(p+u*.171+Z*.022,p+u*.171+Z*.048,.009,IRON)
        turned(p-X*.283+Z*.012,Z,[(0,.046),(.014,.046),(.018,.034),(.042,.034)],CHROME,24)
    checked_export(108,revise=kitchen_trim)


def face_hall_rug(buf, triangles):
    """Rotate just the hall stand about its glass. BG005 also contains the rug and lamps."""
    x, height, depth = buf[:,0].copy(), buf[:,1], buf[:,2].copy()
    room_x, room_z = 4.39-depth, 5.17+x
    stand = (room_x>7.23) & (height<2.8)
    island = stand[triangles]
    assert island.any() and not (island.any(1) & ~island.all(1)).any()
    # The receiver in AnzuMirrors uses the same room-space centre as this pivot.
    new_x = 6.70 + (room_z[stand]-3.732)
    new_z = 2.640 - (room_x[stand]-8.595)
    buf[stand,0] = new_z-5.17
    buf[stand,2] = 4.39-new_x
    buf[stand,3], buf[stand,5] = buf[stand,5].copy(), -buf[stand,3].copy()


def open_stair_hall(raw, parts):
    # BGStairs has its own rotated pivot. Remove the partition behind the
    # salon beam, including the wainscot and cornice attached to its far face.
    # Use whole triangles so the adjacent return and stair posts stay intact.
    x, h, depth = 4.39-raw[:,2], raw[:,1], 5.17+raw[:,0]
    panel = ((x>7.32) & (x<10.95) & (depth>8.01) & (depth<8.23)
             & (h>-.01) & (h<4.11))
    trimmed = []
    for mat, tri in parts:
        if mat in (OAK,WAL,143):
            tri = tri[~panel[tri].all(axis=1)]
        trimmed.append((mat,tri))
    return raw,trimmed


def landing_guard():
    x=2.608
    end=6.282
    def rail(a,b,h,t,w,wood,bevel):
        bar(Vec((x,a,h)),Vec((x,b,h)),t,w,Z,wood,bevel)
    rail(4.328,end,.751,.068,.103,WAL,.008)
    rail(4.328,end,.792,.022,.114,OAK,.005)
    rail(4.328,end,1.572,.051,.086,WAL,.009)
    rail(4.328,end,1.614,.056,.105,OAK,.015)
    rail(4.328,end,1.649,.018,.084,WAL,.007)
    post=Vec((x,end,0))
    for low,high,size,wood in [
            (.711,1.751,.137,OAK),(.715,.878,.175,WAL),(.852,.902,.195,OAK),
            (1.479,1.531,.171,WAL),(1.658,1.708,.188,WAL),(1.706,1.761,.163,OAK),
            (1.762,1.807,.199,WAL),(1.804,1.863,.162,OAK)]:
        bar(post+Z*low,post+Z*high,size,size,X,wood,.008)
    for y in np.linspace(4.382,end-.077,11)[1:-1]:
        foot=Vec((x,float(y),0))
        turned(foot,Z,[(.789,.033),(.836,.033),(.853,.026),(1.269,.026),
                       (1.316,.043),(1.342,.045),(1.353,.039),(1.375,.028),
                       (1.516,.027),(1.537,.033),(1.562,.033)],OAK,16)
        turned(foot,Z,[(1.315,.043),(1.322,.046),(1.342,.046),(1.348,.042)],WAL,16)


def fittings():
    start()
    f=Wall(-Y,-4.207)
    for i in range(3):
        w=.384+.017*i
        h=.548+.017*i
        for s in (-1,1):
            f.across(-1.438-w,-1.438+w,1.711+s*h,.01*i,.043,.019,BRASS if i==1 else WAL)
            f.jamb(-1.438+s*w,1.711-h,1.711+h,.01*i,.043,.019,BRASS if i==1 else WAL)
    checked_export(106,place=face_hall_rug)
    start()
    # Oak tread nosings, inset wear strips and joint pins. Retain the collision ramp.
    for j in range(20):
        p=Vec((1.3-j*.233+.024,5.36,.72+(j+1)*.18))
        bar(p-Y*.964-Z*.014,p+Y*.964-Z*.014,.034,.021,Z,HONEY,.007)
        for k in (-.064,-.092):
            bar(p-Y*.89+X*k+Z*.006,p+Y*.89+X*k+Z*.006,.003,.005,Z,WAL,.001)
        for s in (-1,1):
            o=p+Y*.867*s-X*.042
            pipe(o+Z*.002,o+Z*.009,.009,BRASS,12)
    for j in range(4):
        p=Vec((1.972,2.909+.33*j,(1+j)*.18-.012))
        bar(p-X*.688,p+X*.688,.029,.025,Z,HONEY,.006)
    landing_guard()
    checked_export(121,revise=open_stair_hall)
    start()
    # Upholstery welt follows the seat, and new brass tacks line the backrest.
    f=Wall(X,-.157)
    for u in (-.197,.197):
        for j in range(11):
            h=.639+j*.04
            pipe(f(u,h,-.042),f(u,h,.006-(h-.848)*.1),.0057,BRASS,10)
    for u in (-.213,.213):
        for v in (-.217,.217):
            torus(Vec((u,v,.071)),Z,.02,.003,BRASS,20)
    for z in (-.232,.232):
        pipe(Vec((-.22,z,.39)),Vec((.223,z,.39)),.021,OAK)
    checked_export(129)
    start()
    # Keep the porcelain well open down to its 167 mm floor. The district
    # simulates the liquid and foam independently of the collision mesh.
    drain=Vec((-9.917,11.699,.167))
    turned(drain,Z,[(0,.057),(.002,.057),(.004,.05),(.0045,.041)],CHROME,36)
    turned(drain,Z,[(.004,.040),(.005,.040)],CAST,36)
    turned(drain,Z,[(.005,.035),(.008,.035),(.010,.031)],STEEL,36)
    torus(drain+Z*.004,Z,.048,.0017,STEEL,36)
    for k in (-1,1):
        v=Vec((-9.917+.184*k,12.151,.793))
        turned(v,Z,[(0,.064),(.013,.065),(.023,.055),(.103,.054)],CHROME,24)
        for a in angles(4):
            w=X*cos(a)+Y*sin(a)
            pipe(v+Z*.128,v+Z*.128+w*.079,.012,STEEL,12)
        turned(v+Z*.112,Z,[(0,.027),(.027,.027),(.032,.022)],BLUE if k==1 else RED,20)
    checked_export(123,lambda m,x,z,h:(h>0)&(m in (138,144)))


bedrooms()
kitchen()
fittings()
