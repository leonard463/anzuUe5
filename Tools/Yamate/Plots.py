from Grade import *
from Houses import homes, Facade
from Motorworks import park, templates
from Gardens import railing
from random import Random
from collections import Counter

heritage={64:(8.95,10.405),68:(9.4,10.2),72:(8.81,9.8),174:(9.64,11.06),76:(10.04,13.8),170:(9.55,13.8)}
def dimensions(key):
    return heritage[key] if isinstance(key,int) else homes[key][:2]

def villa(t,key,x,y,angle,scale=1,level_z=None,register=True):
    k=t.kit
    v=dimensions(key)
    d,w=v[0]*scale,v[1]*scale
    z=level(x,y) if level_z is None else level_z
    model=key if isinstance(key,int) else 'House_'+key
    tall=key in ('College','Kiri',76,170)
    k.put(model,(x,y,z),angle,(scale,scale,scale),range_m=420)
    top=scale*(9.15 if tall else 6.19)
    k.block((x,y,z+top*.5-.544),(d*(.838 if isinstance(key,int) else .984),w*(.85 if isinstance(key,int) else .98),top+1.2),angle)
    plot=parcel((x,y,0),angle,d+1.67,w+1.38)
    if register:t.reserve(plot)
    t.land.append((str(key),plot))
    return (x,y,z)

def special(t):
    k=t.kit
    t.reserve(rect(-92.35,-367.4,-49.19,-295),rect(-31.25,-287,-2.8,-265.42),rect(-14.4,-254.9,4.63,-228.3),rect(-24.3,-263,-11.4,-229.7))
    t.drive.extend([rect(-13.55,-241.88,-.747,-230.06),rect(-22.257,-287.5,-13.33,-230.2),rect(-22.79,-276.16,-19.79,-266.75),rect(-15.02,-286.1,-4.13,-275.46),rect(-51.881,-312.72,-48.22,-309.55)])
    # Match the pedestrian shoulder and slab grade at the original shelter.
    for y in (-239.44,-232.39):
        t.lamp(-14.746,y)
        k.put(86,(-12.93,y,level(-12.93,y)-.018),range_m=100)
    k.put(84,(-11.328,-233.11,level(-11.328,-233.11)+.012),90,range_m=95)
    t.lots.append(rect(-30.85,-285.1,-19.24,-275.009))
    t.stone.append(rect(-72.9,-296.37,-68.844,-294.77))
    t.stone.append(rect(-51.68,-364.13,-48.22,-294.775))
    # The parking entrance is flush with the channel. No sidewalk lip across
    # the car doors, and the long bay has clearance for a sedan.
    apron=rect(-30.18,-284.337,-20.324,-275.459)
    t.kerb=clean(t.kerb.difference(apron))
    t.verge=clean(t.verge.difference(apron))
    t.drive=[clean(g.difference(apron)) for g in t.drive]
    signs=Mesh('PostBays')
    def ground(x,y,d=0):return (x,y,level(x,y)+d)
    def mark(a,b,width,material=106,depth=.009):
        count=max(1,ceil(dist(a,b)/.333))
        points=[ground(*(lin(u,v,i/count)for u,v in zip(a,b)),.015)for i in range(count+1)]
        for u,v in zip(points,points[1:]):signs.beam(material,u,v,width,depth)
    for i in range(4):
        y=-284.029+2.391*i
        mark((-27.876,y),(-22.602,y),.097,91)
        mark((-22.602,y),(-21.85,y),.097,91)
        if i==3:continue
        yc=y+1.1955
        for s in (-1,1):
            signs.roundbox(77,ground(-27.212,yc+s*.575,.061),(.191,.53,.114),.022,steps=2)
        mark((-27.876,y),(-27.876,y+2.391),.082,91)
        if i==1:continue
        # The recessed flap lock lies flat between the axles.
        signs.roundbox(99,ground(-24.816,yc,.023),(.378,1.54,.049),.016,steps=2)
        signs.roundbox(90,ground(-24.806,yc,.057),(.298,1.46,.031),.012,steps=2)
        for side in [-1,1]:signs.box(73,ground(-24.805,yc+side*.436,.076),(.302,.128,.007))
        kind,color,yaw=[('Touring','Carbon',-.35),('Hybrid','Pearl',-.46),('Kei','Cypress',.85)][i]
        x=[-25.23,-25.38,-25.74][i]
        p=(x,yc,post_surface(x,yc)+.003)
        park(k,kind,color,p,yaw,*slope(p,axis(yaw),post_surface))
    # Raised edge, guard and sign remain on the cross street only.
    for i in range(4):
        y=-284.156+2.414*i
        q=(-20.216,y,grade(-20.216,y)+.008)
        k.put('Storm',q,90,range_m=86,shadow=False,pitch=slope(q,Y,grade)[0],roll=slope(q,Y,grade)[1])
    for j in range(44):
        y=-284.618+.212*j
        for x in (-20.305,-20.152):
            signs.beam(99,(x-.063,y,grade(x-.063,y)+.006),(x+.063,y,grade(x+.063,y)+.006),.009,.007)
    for side in (-1,1):
        mark((-30.31,-284.315+side*.049),(-26.374,-284.315+side*.049),.19,77,.107)
    # A stepped retaining course supports the uphill neighbour behind the meter.
    # Keep the sign legible and leave the entrance and leave a clear approach.
    a,b=-30.46,-21.85
    yy=-275.678
    z=-7.985
    top=-6.253
    signs.box(79,((a+b)*.5,yy,(z+top)*.5),(b-a,.162,top-z))
    k.block(((a+b)*.5,yy,(z+top)*.5),(b-a,.224,top-z),0)
    k.palette('PostPorcelain',77,(1.115,1.03,.941),.548)
    for row in range(7):
        for col in range(19):
            dx=(b-a)/19
            px=a+(col+.5)*dx
            pz=top-.124-row*.246
            signs.roundbox('PostPorcelain',(px,yy-.087,pz),(dx-.009,.034,.236),.005,steps=1)
    for i in range(10):
        dx=(b-a)/10.
        signs.roundbox('PostPorcelain',(a+(i+.5)*dx,yy,top+.027),(dx-.006,.252,.055),.009,steps=1)
    for x in [-28.32,-23.34,-22.45]:
        signs.tube('Vinyl',(x,yy-.086,-7.608),(x,yy-.116,-7.608),.037,12)
    # A return at the rear of the stalls, clear of the cars' overhang.
    for j in range(14):
        u=-284.34+.597*j
        mark((-28.23,u),(-28.23,u+.59),.163,77,.187)
    k.put(signs,range_m=139)
    # Residential corner and the public route from the church to the park rose beds.
    villa(t,'Bluff',79.6,-26.62,176,1.045)
    villa(t,'Camellia',74.,-46.2,122,.925)
    t.reserve(rect(58.,-54.,91.,-9.2))
    t.path([(64.711,-24.5),(70.28,-24.5),(74.56,-26.32)],2.37)
    t.path([(63.79,-38.02),(68.67,-38.81),(71.53,-42.48)],1.92)
    t.stone.extend([rect(71.39,-33.4,76.66,-19.39),Point(71.28,-41.17).buffer(3.16)])
    for x,y in [(71.6,-17.06),(62.8,-13.39),(73.75,-34.31),(84.,-37.67)]:
        t.tree(x,y,.93,angle=y*41,cherry=True)
    for x,y,a in [(68.75,-18.86,172),(64.5,-41.3,76)]:
        t.seat(x,y,a)
        t.stone.append(parcel((x,y,0),a,2.6,3.1))
    # Retain the school arrival point and frame it with a gate, gym wing and playing court.
    t.reserve(rect(-451,-88.1,-390,-38.6))
    villa(t,'College',-418.55,-58.24,-90,1.075)
    villa(t,'Consulate',-397.56,-59.35,-108,.837)
    t.plaza(rect(-434.93,-71.52,-403.4,-63.2))
    t.path([(-417.86,-86.04),(-417.86,-69.15),(-418.55,-63.5)],4.71)
    m=Mesh('SchoolYard',True)
    for x in (-421.12,-414.52):
        m.box(86,(x,-83.77,.552),(.758,.781,2.641))
        m.box(77,(x,-83.77,1.864),(.931,.924,.174))
        m.box(67,(x,-84.171,.634),(.474,.063,.663))
        for q in range(5):m.box(99,(x,-84.205,.436+q*.076),(.237,.016,.024))
    for a,b in [(-432,-421.45),(-414.16,-403.86)]:
        railing(m,Line([(a,-83.72),(b,-83.72)]),1.546,2.9)
    for x in (-426.67,-408.73):
        for y in (-79.62,-73.33):
            t.tree(x,y,1.013,x*23,True)
    for q in (-1,1):
        x=-440.993+q*4.992
        for j in range(6):
            a=(x,-75.3+j*5.71,-.75)
            m.tube(159,a,move(a,Z,3.613),.041,8)
        for z in [-.61,1.018,2.83]:
            m.beam(159,(x,-75.31,z),(x,-46.75,z),.036)
    t.lots.append(rect(-446.,-75.42,-435.98,-46.67))
    k.put(m,range_m=391)
    for y in [-72.44,-69.99]:k.put(84,(-430.69,y,-.709),-90,range_m=89)

def parking(t):
    k=t.kit
    m=Mesh('GardenParking')
    # Two irregular rows enter directly from the road, with a side exit for the garden.
    center=(23.55,-76.049,0.)
    a=-2.64
    F=Facade(m,center,a)
    def pv(u,v,d=0):
        p=F.pt(u,v,0)
        return at(p,level(*p[:2])+d)
    t.reserve(parcel(center,a,25.2,22.53))
    car_park=Polygon([pv(x,y)[:2] for x,y in [(-10.83,10.77),(-10.79,-7.66),(-6.84,-9.59),(8.22,-9.63),(10.72,-6.71),(10.72,7.29),(8.26,10.67)]]).buffer(.345)
    t.lots.extend([car_park,parcel(pv(-1.66,10.62),a,6.3,6.02)])
    t.drive.append(parcel(pv(-1.66,12.42),a,6.12,3.54))
    t.path([pv(8.61,4.)[:2],pv(8.4,10.48)[:2],(31.68,-62.54)],1.97)
    t.parking_mirror=(pv(-5.23,11.56),pv(-2.15,9.15),pv(-1.66,16.61))
    for s in (-1,1):
        x=5.679*s-.86
        for j in range(7):
            y=-7.44+j*2.61
            if s==1 and j==6:continue
            m.beam(106,pv(x-2.675,y,.012),pv(x+2.675,y,.012),.094,.007)
            if j==6 or (j==5 and s>0):continue
            if j==0 and s==-1:continue
            y+=1.307
            for d in (-1,1):m.box(77,pv(x+1.752*s,y+d*.58,.058),(.189,.537,.124),a)
            plan={
                (-1,1):('Grand','Pearl','AnriOffice'),
                (-1,2):('Kei','Port',''),
                (-1,3):('Supra','Modena',''),
                (-1,5):('Hybrid','Celeste','AnzuAlice'),
                (1,0):('Touring','Quartz','AnriSchool'),
                (1,1):('Hybrid','Carbon',''),
                (1,2):('Kei','Pewter',''),
                (1,3):('Touring','Pearl',''),
                (1,4):('Kei','Pearl','AnzuSchool'),
            }
            if (s,j) not in plan:continue
            kind,color,wrap=plan[s,j]
            q=pv(x-(.112 if kind!='Kei' else -.147)*s,y,.005)
            yaw=a+(180 if s==1 else 0)+sin(j+7*s)*.68
            park(k,kind,color,q,yaw,*slope(q,axis(yaw)))
            if wrap:k.traffic[-1]['wrap']=wrap
        for j in range(11):
            y=-6.88+1.382*j
            t.shrub(pv((-10.39 if s<0 else 10.19),y,-.063),(.673,.915,.969),j*53)
    # Open-sided meter, illuminated parking sign, bollards and wheel stops.
    p=pv(2.46,9.54)
    U=Facade(m,p,a+90)
    U.box(79,0,0,.1,.869,1.433,.201)
    U.box(73,0,0,.84,.552,.767,1.64)
    U.box(130,0,0,1.695,.59,.794,.19)
    U.box('Vinyl',.284,0,1.19,.052,.424,.394)
    U.box(95,.312,0,1.111,.027,.392,.022)
    U.box(70,.301,.121,.722,.071,.289,.137)
    U.box(130,0,0,2.189,1.319,1.518,.136)
    for s in (-1,1):U.box(95,-.141,s*.619,1.104,.061,.077,2.202)
    k.block(move(p,Z,.92),(.837,1.261,1.789),a+90)
    p=pv(-5.786,10.876)
    U=Facade(m,p,a+90)
    U.tube(95,(0,0,0),(0,0,3.117),.088,10)
    U.box(130,0,0,2.756,.181,.914,.994)
    for s in (-1,1):
        U.box(73,.1*s,-.193,2.73,.024,.081,.683)
        for z in (2.756,3.036):U.box(73,.1*s,-.022,z,.021,.334,.082)
        U.box(73,.1*s,.157,2.897,.022,.091,.278)
        U.box(81,.1*s,0,2.369,.013,.693,.043)
    k.block(move(p,Z,1.2),(.185,.18,2.49))
    for j in range(6):
        a0=pv(-9.8+j*1.29,-9.18)
        t.plant(2505,a0,.751,j*72)
    t.vending(*pv(8.37,6.611)[:2],a+180)
    k.put(m,range_m=205)
    for j in [-1,1]:
        point=pv(9.96,-7.84+j*1.959)
        t.tree(*point[:2],.342,j*67)

def parcel_stock(k):
    cap=Mesh('GatePost')
    cap.box(79,(0,0,.626),(.426,.677,1.517))
    cap.box(77,(0,0,1.394),(.493,.76,.079))
    cap.box(70,(.222,0,1.066),(.115,.467,.173))
    cap.box(95,(.29,0,1.094),(.024,.39,.064))
    cap.box(66,(.305,0,1.076),(.029,.368,.022))
    cap.box(99,(.231,.114,1.263),(.04,.115,.176))
    cap.box(118,(.257,.119,1.238),(.019,.043,.048))
    cap.box(67,(.231,-.109,1.263),(.041,.253,.132))
    cap.tube(159,(0,0,1.433),(0,0,1.523),.057,10)
    cap.roundbox(81,(0,0,1.594),(.134,.167,.18),.016,steps=2)
    cap.box(159,(0,0,1.714),(.193,.225,.065))
    cap.export(k)
    lattice=Mesh('TimberScreen')
    for s in [-1,1]:
        lattice.box(70,(0,.968*s,.637),(.061,.057,1.437))
        lattice.box(70,(0,0,.73+.529*s),(.067,1.986,.046))
    for i in range(18):lattice.box(69,(.066,-.91+i*.107,.721),(.067,.067,1.28))
    lattice.export(k)
    shell=Mesh('Carport')
    for i in (-1,1):
        shell.box(95,(i*1.856,1.262,1.031),(.134,.094,2.487))
        shell.beam(95,(i*1.856,1.251,1.879),(i*1.856,.629,2.276),.071,.092)
    for j in range(12):
        x=(j-5.5)*.457
        shell.box(95,(x,0,2.317),(.052,2.846,.074))
        if j<11:shell.box(84,(x+.228,0,2.348),(.409,2.818,.016))
    for i in (-1,1):shell.box(70,(0,i*1.428,2.327),(5.141,.061,.098))
    shell.export(k)

def frontages(t):
    t.empty_bays=[]
    k=t.kit
    rng=Random(301416)
    parcel_stock(k)
    # Extend a run only when the entire footprint fits, including the eaves, garden and driveway.
    exclusion=joined(t.reserved+t.walks+t.plazas+t.stone+t.furniture+t.lots+t.drive)
    bounds=site.buffer(-2.41)
    forbidden=sh.prepare(exclusion)
    sh.prepare(bounds)
    occupied=[]
    groups={}
    recent=[]
    count=Counter()
    cuts=Counter()
    fleet=['Hybrid','Grand','Touring','Kei','Touring','Hybrid','Kei','Hybrid','Grand']
    paints=['Pearl','Carbon','Cloud','Pearl','Quartz','Aegean','Carbon','Pewter','Cypress','Pearl','Port']
    def available(region):
        if not bounds.contains(region) or exclusion.intersects(region):return False
        return all(not a.intersects(region)for a in occupied)
    def meshes(p):
        cell=(int((p[0]+500)//84),int(-p[1]//89))
        if cell not in groups:groups[cell]=Mesh('Estate_%d_%d'%cell,True)
        return groups[cell]
    for key in ['Bluff','HonDori','Motomachi','Museums','Omaru','Elm','Garden','Saka','Minami','Seinan','Mizuguchi','Hillside','Academy','Kaido','Tennis','Hiyori','Azuma','Cypress']:
        line,r,side,major=t.roads[key]
        for s in (-1,1):
            progress=rng.uniform(6.35,12.74)
            while progress<line.length-4.05:
                pt,tangent,out=locate(line,progress)
                n=mul(out,-s)
                along=cross(Z,n)
                yaw=face_angle(n)
                # A few formal houses and civic buildings punctuate the individual modern plots.
                residential=['Shiro','Minato','Hinoki','Kasumi','Kiri','Nagi','Aoba','Yuzu']
                if major or key in ('Bluff','Museums'):
                    pool=residential+[64,68,72,174,76,170,'Consulate','Camellia','Bluff']
                else:pool=residential+[72,174,'Kasumi','Yuzu']
                choices=[i for i in pool if i not in recent[-4:]]
                rng.shuffle(choices)
                placed=False
                for kind in choices[:6]:
                    mulscale=rng.uniform(.93,1.07)
                    depth,span=[q*mulscale for q in dimensions(kind)]
                    colonial=isinstance(kind,int) or kind in ('Bluff','Camellia','Consulate')
                    if kind in (76,170) and not major:continue
                    fore=rng.uniform(2.7,4.52) if colonial else rng.uniform(2.124,3.325)
                    carbay=(not colonial and rng.random()<.675 and kind!='Kiri')
                    ramp=carbay and rng.random()<.268 and side<1.16
                    if ramp and any(abs(pt[0]-v)<2 for v in (-17.86,-46)):ramp=False
                    baywidth=(4.85 if ramp else 3.45) if carbay else 0.
                    w=span+1.912+baywidth
                    d=depth+fore+1.039
                    setback=side+r+.47+rng.uniform(.061,.621)
                    pavement_edge=move(pt,n,-setback)
                    ctr=move(pavement_edge,n,-d*.5)
                    region=parcel(ctr,yaw,d,w)
                    if not available(region):continue
                    # Never put a narrow entrance at a sharp tangent discontinuity.
                    mid=move(move(pavement_edge,n,-fore-depth*.5),along,-baywidth*.5)
                    zbase=level(*mid[:2])
                    frontmid=move(mid,n,depth*.5)
                    zfront=level(*frontmid[:2])
                    heights=[level(x,y) for x,y in list(region.exterior.coords)[:4]]
                    if max(heights)-min(heights)>1.814:continue
                    if ramp and max(heights)-min(heights)>.69:ramp=False
                    pad_z=max(zfront,zbase-.036)+.037
                    if isinstance(kind,int) and max(heights)-pad_z>.535:continue
                    occupied.append(region)
                    recent.append(kind)
                    count[kind]+=1
                    cuts[key]+=1
                    # Keep a visible shoulder between drive, opening and edge channel.
                    def p(x,y,z=0):
                        q=move(move(pavement_edge,n,x),along,y)
                        return at(q,level(q[0],q[1])+z)
                    def apply(x,y,sx,sy,lst):
                        q=p(x,y)
                        lst.append(parcel(q,yaw,sx,sy))
                    villa(t,kind,*mid[:2],yaw,mulscale,pad_z,False)
                    apply(-depth/2-fore,-baywidth/2,depth+.872,span+.731,t.earth)
                    entry={64:1,68:1,72:0,174:1,76:0,170:1}[kind] if isinstance(kind,int) else homes[kind][8]
                    door=entry*(span*.31)-baywidth/2
                    apply((1.79-fore)*.5,door,fore+2.87,1.713,t.drive)
                    mat=86 if colonial or kind in ('Kasumi','Minato') else rng.choice((77,79,79,163))
                    mesh=meshes(mid)
                    ht=rng.uniform(.421,.881) if not colonial else rng.uniform(.38,.656)
                    l=-w*.5+.172
                    b=w*.5-.17-baywidth
                    def fence(x,y,x2,y2,height,style):
                        a=p(x,y)
                        end=p(x2,y2)
                        length=dist(a,end)
                        if length<.246:return
                        nn=ceil(length/2.31)
                        for j in range(nn):
                            aa=blend(a,end,j/nn)
                            bb=blend(a,end,(j+1)/nn)
                            volume_wall(mesh,aa,bb,aa[2]+height,bb[2]+height,aa[2]-.36,bb[2]-.36,.189,mat,161)
                            if style==1 and dist(aa,bb)>.861:
                                ang=face_angle(sub(bb,aa))-90
                                k.put('TimberScreen',move(blend(aa,bb,.5),Z,height),ang,(.77,dist(aa,bb)*.494,.632),117)
                            if style==2 and dist(aa,bb)>.525:
                                mpt=move(move(blend(aa,bb,.5),n,-.337),Z,height-.383)
                                t.shrub(mpt,(.48,dist(aa,bb)*.596,.767),yaw,104)
                    style=2 if colonial else rng.choice((1,2,0,2))
                    fence(-.237,l,-.237,door-1.084,ht,style)
                    fence(-.237,door+1.037,-.237,b,ht,style)
                    if not carbay:fence(-.23,b,-fore,b,ht,.0)
                    fence(-.23,l,-fore-depth*.911,l,ht*.868,0)
                    k.put('GatePost',p(-.241,door-.994),yaw,range_m=125)
                    if fore>2.493:
                        for j in range(2):
                            f=(l+door-1.213)*.5 if door>-.05 else (door+1.213+b)*.5
                            t.plant(2503+(j+count[kind])%3,p(-1.484,f+.437*j,-.041),rng.uniform(.51,.83),rng.uniform(0,360),67)
                    if rng.random()<.79 and max(door-1.69-l,b-door-1.69)>1.538:
                        ytree=l+1.032 if door>0 or door-l>3.77 else b-.938
                        t.tree(*p(-1.46,ytree)[:2],rng.uniform(.184,.312),rng.uniform(0,360))
                    if rng.random()<.279 and fore>2.4:
                        q=p(-1.137,(l+door)*.5 if door>0 else (door+b)*.5)
                        k.put(84,q,yaw+76.,range_m=84)
                    if carbay:
                        centerline=b+(1.84 if ramp else 1.714)
                        apply(-2.427,centerline+( .391 if ramp else 0),8.116,4.68 if ramp else 3.142,t.drive)
                        q=p(-3.21,centerline)
                        angle=yaw+rng.uniform(-1.8,1.8)
                        pitch,roll=slope(q,n)
                        if ramp:
                            h0=level(*p(-.339,centerline)[:2])
                            q=at(q,h0+.011)
                            k.put('Garage',q,yaw,range_m=292)
                            q=move(q,Z,.055)
                            pitch=roll=0
                            for j in range(3):t.plant(2500+j,move(move(q,Z,2.391),n,.69+j*.71),.9,yaw+j*27)
                        elif rng.random()<.28:k.put('Carport',q,yaw,range_m=160,pitch=pitch,roll=roll)
                        if rng.random()<.752:
                            family=rng.choice(fleet)
                            park(k,family,rng.choice(paints),q,angle,pitch,roll)
                        else:t.empty_bays.append((q,angle,pitch,roll))
                    if not carbay and not colonial and rng.random()<.447:
                        z=p(-1.5,b-.371)
                        t.plant(2513,z,rng.uniform(.849,1.142),yaw-17)
                    progress+=w+rng.uniform(1.15,4.15)
                    placed=True
                    break
                if not placed:progress+=3.61
    t.reserve(*occupied)
    for m in groups.values():k.put(m,range_m=325)
    print('Buildings',len(t.land),dict(count),'plots',dict(cuts))
