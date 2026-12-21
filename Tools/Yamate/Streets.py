from Grade import *
from Houses import Facade
from StreetMirrors import align_mirrors
from random import Random

def hardware(k):
    m=Mesh('Storm')
    m.box(66,(0,0,-.014),(.637,.221,.059))
    for s in [-1,1]:
        m.box(99,(0,s*.10,.014),(.637,.021,.017))
        m.box(99,(s*.307,0,.014),(.023,.209,.017))
    for j in range(17):m.box(70,(-.287+.0358*j,0,.012),(.016,.192,.017))
    m.box(99,(0,0,.018),(.604,.018,.016))
    m.export(k)
    m=Mesh('WaterCover')
    for z,r,mat in [(.005,.344,99),(.008,.312,66),(.012,.289,99),(.013,.242,70),(.014,.09,99)]:
        m.tube(mat,(0,0,z-.034),(0,0,z),r,36)
    for j in range(32):
        a=axis(360*j/32.)
        m.beam(99,move((0,0,.014),a,.101),move((0,0,.014),a,.221),.011,.004)
        m.box(66,move((0,0,.014),a,.27),(.028,.022,.006),face_angle(a))
    for j in range(4):m.beam(118,move((0,0,.016),axis(90*j),.011),move((0,0,.016),axis(90*j+29),.079),.014,.005)
    m.export(k)
    m=Mesh('CurbPole')
    m.tube(159,(0,0,-.15),(0,0,.839),.053,10,.049)
    m.tube(91,(0,0,.677),(0,0,.748),.054)
    m.tube(99,(0,0,.838),(0,0,.87),.061,10)
    m.tube(77,(0,0,-.11),(0,0,.026),.098,10)
    m.export(k)
    m=Mesh('BluffPole')
    m.tube(79,(0,0,-.413),(0,0,9.945),.173,16,.104)
    for h in [.403,1.568,3.71,5.31,6.4,7.242,8.86,9.672]:m.tube(99,(0,0,h),(0,0,h+.071),.151 if h>4 else .178,12)
    for h in [6.624,8.942]:
        m.box(70,(0,0,h),(1.974,.078,.083))
        for s in [-1,1]:
            m.beam(99,(0,0,h-.52),(s*.73,0,h),.036)
            for j in range(2):
                x=s*(.378+.423*j)
                for a in range(4):m.tube(73,(x,0,h+.026+a*.051),(x,0,h+.073+a*.051),.051+.008*(a%2),8)
    for sign in (-1,1):
        p=(sign*.377,.112,7.37)
        m.tube(95,p,move(p,Z,.736),.251,16)
        for h in [.052,.633,.691]:m.tube(99,move(p,Z,h),move(p,Z,h+.032),.267,16)
        m.beam(70,(0,0,7.387),p,.096)
        m.wire(70,[move(p,Z,.721),(sign*.512,.163,8.394),(sign*.802,0,9.115)],.021,6)
    m.box(95,(0,-.17,5.391),(.358,.229,.615))
    m.box(130,(.159,0,1.894),(.028,.172,.396))
    for j in range(4):m.box(73,(.18,0,1.814+.059*j),(.022,.105,.027))
    m.tube(70,(.142,0,4.758),(1.016,0,5.087),.042)
    m.roundbox(99,(1.221,0,5.098),(.58,.257,.116),.047)
    m.roundbox(81,(1.217,0,5.038),(.51,.197,.048),.019)
    m.export(k)
    m=Mesh('Hydrant')
    m.tube(90,(0,0,-.08),(0,0,2.391),.034)
    m.tube(73,(0,0,.757),(0,0,1.029),.035)
    m.wire(90,[(0,-.34+.34*cos(i*pi/24),2.391+.34*sin(i*pi/24))for i in range(25)],.035)
    m.tube(73,(-.052,-.343,2.361),(.052,-.343,2.361),.29,28)
    m.tube(90,(-.055,-.343,2.361),(.055,-.343,2.361),.271,28)
    for s in [-1,1]:
        for j in range(3):
            a=(s*.056,-.469+.125*j,2.351)
            m.box(73,a,(.006,.023,.118))
            for z in (-.039,.026):m.box(73,move(a,Z,z),(.006,.089,.012))
    m.export(k)

def signage(t):
    k=t.kit
    rng=Random(9134)
    # Roadside pairs without obstructing the crossing, turning path or a garage door.
    t.vending(-25.17,-65.37,90)
    t.vending(-26.523,-65.37,90)
    t.drive.append(rect(-27.32,-66.04,-24.286,-62.01))
    t.reserve(rect(-27.508,-66.3,-24.148,-62.97))
    stations=[('HonDori',x,s)for x,s in [(54,-1),(132,1),(224,-1),(300,1),(361,-1),(531,-1)]]
    stations.extend([('Bluff',54,1),('Bluff',109,-1),('Motomachi',211,-1)])
    for key,u,s in stations:
        l,r,w,_=t.roads[key]
        for a in range(22):
            d=min(u+a*1.47,l.length-4)
            c,f,left=locate(l,d)
            n=mul(left,-s)
            angle=face_angle(n)
            p=move(c,left,s*(r+w+.969))
            pad=parcel(move(p,n,.48),angle,2.71,1.725)
            if not pad.intersects(t.gutter) and not any(pad.intersects(r)for r in t.furniture):
                t.reserve(pad)
                t.drive.append(pad)
                t.vending(*p[:2],angle)
                break
        else:raise ValueError(key)
    for l,u,s in [('HonDori',158.,1),('HonDori',382.,-1),('Bluff',103,1),('Motomachi',161.,1)]:
        line,r,w,_=t.roads[l]
        q,f,out=locate(line,u)
        n=mul(out,-s)
        yaw=face_angle(n)
        c=move(q,n,-r-w-1.284)
        pad=parcel(c,yaw,3.4,6.01)
        if pad.intersects(t.kerb):continue
        if any(pad.intersects(g)for g in t.furniture):continue
        t.stone.append(pad)
        t.reserve(pad)
        p=at(c,level(*c[:2]))
        k.put(81,p,yaw,range_m=192)
        k.put(82,move(p,f,2.65),yaw,range_m=157)
        k.block(move(move(p,n,-.737),Z,1.23),(.114,4.625,2.471),yaw)
        for j in (-1,1):t.kit.seats.append([*move(move(move(p,Z,.438),n,-.196),f,j*.872),yaw])
        k.block(move(move(p,n,-.196),Z,.192),(.534,3.35,.39),yaw)
        t.furniture.append(pad)

def school_mark(t,point,angle):
    # Stroke centres for a vertical 止まれ marking. The top kanji points towards the stop bar.
    c=axis(angle)
    a=cross(Z,c)
    chars=[
        [[(.52,.05),(.52,.925)],[(.52,.367),(.917,.367)],[(.172,.436),(.172,.925)],[(.048,.925),(.961,.925)]],
        [[(.127,.18),(.865,.18)],[(.16,.414),(.834,.414)],[(.535,.025),(.536,.74),(.442,.873),(.276,.902),(.161,.827),(.185,.709),(.346,.65),(.57,.668),(.901,.878)]],
        [[(.308,.032),(.294,.967)],[(.018,.375),(.364,.26),(.046,.748),(.436,.306),(.684,.139),(.784,.17),(.778,.399),(.712,.784),(.763,.884),(.928,.816)]]]
    for j,character in enumerate(chars):
        for stroke in character:
            l=Line([move(move(point,c,-(j*1.561+v*1.39)),a,(u-.5)*.915)[:2]for u,v in stroke])
            t.white.append(l.buffer(.046,quad_segs=2))
def crossing(t,road,point,length=3.14,signals=False):
    l,r,s,_=t.roads[road]
    u=l.project(Point(point))
    p,x,y=locate(l,u)
    yaw=face_angle(x)
    n=round((2*r-.28)/.884)
    for j in range(n):
        q=move(p,y,(j-(n-1)*.5)*.884)
        t.white.append(parcel(q,yaw,length,.444))
    for sign in [-1,1]:
        q=move(p,y,sign*(r+.86))
        t.tactile.append(parcel(q,yaw,2.056,.424))
        if signals:
            h=move(move(p,x,sign*(length*.5+.493)),y,sign*(r+.659))
            if road=='Motomachi' and sign==1:
                h=(-13.89,-285.74,0.)
            pos=at(h,level(*h[:2]))
            t.kit.put(179 if road=='HonDori' else 180,pos,yaw+(180 if sign==1 else 0),range_m=250)
            t.kit.block(move(pos,Z,1.72),(.128,.128,3.48))
def streets(t):
    k=t.kit
    hardware(k)
    t.white=[]
    t.amber=[]
    # White warning diamonds on the slope match the background sightline.
    for y in (-280.37,-265.1):
        markline=Line([(-17.852,y-1.52),(-18.361,y),(-17.852,y+1.52),(-17.343,y),(-17.852,y-1.52)])
        t.white.append(markline.buffer(.084,join_style='mitre'))

    t.tactile=[]
    rng=Random(838311)
    # Accents stay in the same road tessellation. No thin floating markings above the grade.
    for key,point,signal in [('HonDori',(-17.86,-59),True),('HonDori',(-63,-63),False),('Bluff',(-17.85,-65),True),
                         ('Motomachi',(-17.86,-290),True),('HonDori',(-418,-90),False),('HonDori',(38,-61),False),
                         ('HonDori',(-129,-89),False),('HonDori',(-298,-75),False),('Bluff',(-28,-117),False)]:
        crossing(t,key,point,signals=signal)
    junctions=joined([g.buffer(.387) for g in t.white])
    gates=joined(t.drive+t.walks+t.plazas+t.furniture)
    sh.prepare(gates)
    built=joined([a for key,a in t.land])
    sh.prepare(built)
    wires={}
    stations=[]
    for key,(l,r,w,major) in t.roads.items():
        links=joined([other.buffer(span+1.473) for j,(other,span,*_) in t.roads.items() if j!=key])
        avoid=joined([links,junctions])
        if major:
            clear=l.difference(avoid)
            for p in paths(clear):t.amber.append(p.buffer(.059,cap_style='flat',quad_segs=2))
        if major or key in ['Bluff','Saka','Tennis','Omaru','Academy','Elm']:
            for s in (1,-1):
                for line in paths(l.offset_curve(s*(r-.294)).difference(avoid)):
                    t.white.append(line.buffer(.054,cap_style='flat',quad_segs=2))
        if not major:
            for end in [0,l.length]:
                sign=-1 if end<1 else 1
                gap=4.996 if key!='Bluff' else 6.614
                p,f,n=locate(l,end-gap*sign)
                if not links.contains(Point(p[:2])) and t.asphalt.contains(parcel(p,face_angle(f),.25,r*1.676)):
                    t.white.append(parcel(p,face_angle(f),.28,r*1.676))
                    if key in ('Elm','Tennis','Omaru','Academy','Azuma','Minami','Garden'):
                        school_mark(t,move(p,f,-sign*.665),face_angle(f)+180*(sign<0))
                m=move(p,n,-sign*(r+.655))
                if t.asphalt.distance(Point(m[:2]))>.411 and not gates.intersects(Point(m[:2])):
                    stations.append((key,end,gap,m))
        prev=None
        sign=-1 if key in ('HonDori','Azuma','Garden','Bluff','Hiyori') else 1
        if key=='HonDori':sign=-1
        d=3.71
        while d<l.length-2.:
            center,a,b=locate(l,d)
            if key=='Bluff' and center[1]<-229:break
            u=mul(b,sign)
            p=move(center,u,r+.619)
            g=Point(p[:2])
            d+=rng.uniform(19.37,28.86)
            if t.asphalt.distance(g)<.574 or gates.distance(g)<.391 or built.distance(g)<1.141:continue
            yaw=face_angle(u)+180.
            pole=at(p,level(*p[:2]))
            k.put('BluffPole',pole,yaw,range_m=270)
            k.block(move(pole,Z,1.932),(.319,.319,3.98),yaw)
            if prev and dist(prev[0],pole)<49:
                mid=blend(prev[0],pole,.5)
                idx=int((mid[0]+500)//127),int((mid[1]+430)//111)
                if idx not in wires:wires[idx]=Mesh('Line_%d_%d'%idx)
                bundle=wires[idx]
                for offset,height in [(-.807,9.161),(.807,9.161),(.347,9.161),(-.381,6.844),(.813,6.847)]:
                    start=move(move(prev[0],prev[1],-offset),Z,height)
                    end=move(move(pole,u,-offset),Z,height)
                    sag=min(.971,.00082*dist(start,end)**2)
                    chain=[move(blend(start,end,j/9),Z,-sag*j*(9-j)/20.25)for j in range(10)]
                    for a,b in zip(chain,chain[1:]):bundle.beam(159,a,b,.023 if height>8 else .036)
            prev=(pole,u)
        for d in np.arange(3.44,l.length,13.49):
            p,a,b=locate(l,float(d))
            angle=face_angle(a)
            if not avoid.intersects(Point(p[:2])) and rng.random()<.576:
                q=move(p,b,rng.choice([-1,1])*r*.442)
                k.put('WaterCover',at(q,grade(*q[:2])+.009),angle,range_m=70,shadow=False,pitch=slope(q,a,grade)[0],roll=slope(q,a,grade)[1])
            for s in [-1,1]:
                q=move(p,b,s*(r+.126))
                if links.distance(Point(q[:2]))>.21:k.put('Storm',at(q,grade(*q[:2])),angle,range_m=74,shadow=False,pitch=slope(q,a)[0],roll=slope(q,a)[1])
                if w>1 and major:
                    for u in range(5):
                        p2,f2,b2=locate(l,float(d)+u*2.33)
                        q=move(p2,b2,s*(r+.622))
                        g=Point(q[:2])
                        if gates.distance(g)<.436 or avoid.distance(g)<.677 or t.asphalt.distance(g)<.515:continue
                        if rng.random()<.416:k.put('CurbPole',at(q,level(*q[:2])),angle,range_m=128)
            if major or key=='Bluff':
                y=move(p,b,-sign*(r+.986))
                g=Point(y[:2])
                if gates.distance(g)>1.063 and avoid.distance(g)>.828 and t.asphalt.distance(g)>.81:
                    if rng.random()<.193:k.put('Hydrant',at(y,level(*y[:2])),angle,range_m=141)
                    elif w>1.32 and rng.random()<.75:
                        t.tree(*y[:2],rng.uniform(.28,.41),rng.uniform(0,360))
                        t.earth.append(g.buffer(.612,quad_segs=5))
                        for j in range(3):
                            q=move(y,a,(j-1)*.277)
                            t.plant(2512,at(q,level(*q[:2])-.056),rng.uniform(.51,.859),j*123,48)
    align_mirrors(t,stations,built,gates)
    for m in wires.values():k.put(m,range_m=202,shadow=False)
