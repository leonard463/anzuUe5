from Grade import *
from Motorworks import park
from Coachwork import line
from SingleSeater import formula

def hoop(m,mat,p,r,tube):
    line(m,mat,lambda u:add(p,(r*cos(tau*u),0,r*sin(tau*u))),tube,52,8,True)

def spokes(k,kind,p,index):
    m=Mesh('Roll%d_'%index+kind)
    r=p[2]
    small=r<.15
    tyre=.018 if not small else .022
    hoop(m,'Tire',p,r-tyre,tyre)
    hoop(m,'Alloy',p,r-tyre*2,.009)
    m.tube('Titanium',move(p,Y,-.041),move(p,Y,.041),.018 if not small else .034,18)
    if kind=='Chair' and not small:
        s=copysign(1,p[1])
        hoop(m,'Titanium',move(p,Y,s*.047),r-.072,.009)
        for j in range(8):
            a=add(p,((r-.072)*cos(j*pi/4),0,(r-.072)*sin(j*pi/4)))
            m.tube('Alloy',a,move(a,Y,.047*s),.005)
    if not small:
        for j in range(28):
            a=tau*j/28
            d=(cos(a),0,sin(a))
            m.tube('Alloy',move(p,Y,.024*(-1)**j),move(p,d,r-.038),.0017,5)
            if not j%14:m.roundbox('Amber',move(p,d,r-.083),(.038,.012,.017),.005,steps=2)
    m.export(k)

def bicycle(k):
    kind='Bike'
    body=Mesh('Auto_Bike')
    bar=Mesh('Helm_Bike')
    crank=Mesh('Crank_Bike')
    a,b=(-.538,0,.333),(.538,0,.333)
    centre=(-.092,0,.296)
    saddle=(-.214,0,.792)
    fork=(.364,0,.708)
    for j,p in enumerate([a,b]):spokes(k,kind,p,j)
    print_disc=Mesh('Disc_Bike')
    for s in [-1,1]:
        c=move(a,Y,.029*s)
        for j in range(80):
            t,u=tau*j/80,tau*(j+1)/80
            points=[move(add(c,(.293*cos(v),0,.293*sin(v))),Y,-.016*s) for v in [t,u]]
            uv=[(.5+.5*s*cos(v),.5+.5*sin(v))for v in [t,u]]
            print_disc.face('Pearl',[c,*points],(0,s,0),[(.5,.5),*uv])
    print_disc.export(k)
    body.tube('Pearl',centre,saddle,.017,12)
    body.tube('Alloy',saddle,move(saddle,Z,.038),.013,12)
    body.roundbox('Upholstery',move(saddle,Z,.049),(.227,.166,.06),.028,steps=4)
    body.roundbox('Vinyl',add(saddle,(.103,0,.039)),(.136,.077,.044),.02)
    for offset in [0,.083]:
        line(body,'Pearl',lambda t:(-.131+.49*t,0,.381+offset+.291*t*t),.015,24,10)
    body.tube('Pearl',(.391,0,.635),(.306,0,.893),.022,16)
    bar.tube('Alloy',(.309,0,.88),(.281,0,1.019),.013,12)
    for s in [-1,1]:
        p=move(a,Y,s*.047)
        body.tube('Pearl',p,centre,.012)
        body.tube('Pearl',p,move(saddle,Z,-.084),.01)
        bar.tube('Pearl',move(b,Y,.045*s),(.392,0,.64),.013,10)
        line(bar,'Alloy',lambda t:(.281-.12*t*t,.269*s*t,1.019+.024*sin(pi*t)),.011,17)
        bar.tube('Upholstery',(.231,s*.197,1.037),(.156,s*.279,1.02),.018,12)
        bar.beam('Titanium',(.241,s*.181,1.04),(.201,s*.288,1.057),.012,.008)
        line(bar,'Seal',lambda t:(.24+.23*sin(t*pi)+.066*t,.18*s*(1-t),1.032-.291*t),.003,21)
        body.tube('Alloy',p,(-.673,s*.071,.721),.005)
        body.beam('Alloy',(-.739,s*.066,.719),(-.322,s*.066,.719),.011)
        start=move(centre,Y,.079*s)
        end=move(start,X,.154*s)
        crank.tube('Titanium',start,end,.012)
        crank.tube('Vinyl',end,move(end,Y,.091*s),.021,8)
        crank.tube('Amber',move(end,Y,.092*s),move(end,Y,.095*s),.014,8)
        body.beam('Graphite',(-.533,.069,.332+s*.041),(-.092,.069,.296+s*.086),.009,.007)
    body.tube('Titanium',move(centre,Y,-.08),move(centre,Y,.08),.023,12)
    hoop(crank,'Alloy',move(centre,Y,.066),.087,.008)
    for j in range(5):
        c=move(centre,Y,.066)
        crank.tube('Titanium',c,add(c,(.086*cos(tau*j/5),0,.086*sin(tau*j/5))),.006)
    for j in range(5):
        x=-.716+.088*j
        body.beam('Titanium',(x,-.066,.718),(x,.066,.718),.011)
    body.roundbox('Ruby',(-.745,0,.698),(.028,.081,.036),.012)
    for p,m in [(a,body),(b,bar)]:
        off=0 if p==a else .663
        line(m,'Titanium',lambda t:add(p,(.361*cos(off+t*2.72),0,.361*sin(off+t*2.72))),.016,31)
    for z in [.743,.838,.949]:
        for s in [-1,1]:
            bar.beam('Titanium',(.416,.185*s,z),(.673,.185*s,z),.006)
            bar.beam('Titanium',(.547+s*.126,-.185,z),(.547+s*.126,.185,z),.006)
    for j in range(11):
        y=-.182+j*.0364
        bar.tube('Titanium',(.674,y,.743),(.674,y,.949),.0025,5)
        bar.tube('Titanium',(.421,y,.743),(.421,y,.949),.0025,5)
        bar.tube('Titanium',(.421,y,.743),(.674,y,.743),.0025,5)
    for s in [-1,1]:
        for j in range(9):
            x=.421+j*.0315
            bar.tube('Titanium',(x,.185*s,.743),(x,.185*s,.949),.0025,5)
        bar.tube('Alloy',(.387,0,.656),(.519,s*.147,.743),.007)
    bar.tube('Titanium',(.597,0,.724),(.687,0,.724),.037,16)
    bar.tube('Lens',(.687,0,.724),(.701,0,.724),.033,16)
    body.export(k)
    bar.export(k)
    crank.export(k)
    k.motors[kind]=dict(size=[1.744,.56,1.068],seat=(-.192,0,.936),helm=(.204,0,1.037),rim=.234,tilt=0,wheels=[a,b],hinge=centre,style='bike')

def chair(k):
    jet=Mesh('Exhaust_Chair')
    for s in (-1,1):
        port=(0.,s*.132,0.)
        jet.tube('LEDIce',port,move(port,X,-.534),.046,12,r2=.002)
        for i in range(9):
            d=(0.,cos(i*tau/9),sin(i*tau/9))
            p=move(port,d,.045)
            tip=move(move(port,d,.033),X,-.166-.484*abs(sin(1.22*i)))
            jet.tube('LEDAzure' if i%3 else 'LEDOpal',p,tip,.011,5,r2=.0008)
        for i in range(5):
            d=(0.,cos(i*tau/5),sin(i*tau/5))
            a=move(port,d,.082)
            jet.tube('LEDIce',move(a,X,-.372-.051*i),move(a,X,-.63-.08*i),.006,5,r2=.0007)
    jet.export(k)
    m=Mesh('Auto_Chair')
    wheels=[]
    for s in [-1,1]:
        for p in [(-.194,s*.299,.306),(.267,s*.212,.086)]:
            spokes(k,'Chair',p,len(wheels))
            wheels.append(p)
        y=s*.221
        m.tube('Pearl',(-.201,y,.229),(-.302,y,.942),.014,12)
        m.tube('Vinyl',(-.302,y,.942),(-.434,y,.961),.02,12)
        m.tube('Titanium',(-.184,y,.296),(-.194,s*.321,.306),.023,10)
        m.tube('Pearl',(-.226,y,.307),(.246,y,.297),.015,12)
        m.tube('Alloy',(.262,y,.105),(.23,y,.612),.013,12)
        m.tube('Alloy',(.172,y,.413),(.385,y,.103),.014,12)
        m.roundbox('Graphite',(.412,s*.126,.111),(.181,.183,.03),.009)
        for j in range(4):m.box('Titanium',(.352+j*.036,s*.127,.127),(.009,.157,.004))
        m.beam('Titanium',(-.15,y,.317),(.187,-y,.454),.024)
        m.roundbox('Vinyl',(-.031,y,.646),(.494,.056,.058),.024)
        m.beam('Graphite',(-.251,y,.423),(.212,y,.424),.036,.024)
        m.tube('Pacific',(-.341,s*.132,.227),(-.383,s*.132,.571),.051,18)
        m.tube('Titanium',(-.378,s*.132,.54),(-.387,s*.132,.594),.036,16)
        m.tube('Titanium',(-.396,s*.132,.278),(-.503,s*.132,.278),.044,20,r2=.065)
        m.tube('Intake',(-.505,s*.132,.278),(-.508,s*.132,.278),.051,20)
        m.tube('LEDIce',(-.509,s*.132,.278),(-.511,s*.132,.278),.028,20)
    m.roundbox('Vinyl',(0,0,.452),(.453,.444,.061),.029)
    m.beam('Lagoon',(-.237,0,.428),(-.29,0,.868),.427,.075)
    m.roundbox('Titanium',(.171,.221,.705),(.108,.067,.058),.02)
    m.tube('Seal',(.173,.224,.717),(.181,.227,.793),.014,10)
    m.roundbox('Corsa',(.181,.227,.791),(.041,.039,.043),.018)
    m.export(k)
    k.motors['Chair']=dict(size=[1.018,.708,.987],seat=(-.083,0,.552),helm=(.164,0,.702),rim=.22,tilt=0,wheels=wheels,hinge=O,style='chair')

def build(k):
    for tag,c in {'LEDAzure':(.014,.223,1.),'GPBlue':(.004,.161,.459),'Modena':(.989,.518,.011),'Rosso':(.78,.013,.008),'Corsa':(.745,.008,.021),'Pacific':(.012,.024,.121),'Ivory':(.854,.858,.823),'Celeste':(.066,.416,.458),'Lagoon':(.034,.138,.192),'LEDRear':(.769,.008,.002),'LEDIce':(.234,.821,.986)}.items():
        k.palette(tag,73,c,.22,.29)
    for name in ['SF26','RB22']:formula(k,name)
    bicycle(k)
    chair(k)

def staging(t):
    k=t.kit
    for paths in sh.get_parts(sh.union_all([a[0]for a in t.roads.values()],grid_size=.001)):
        if paths.length<.04:continue
        width=min(t.roads.values(),key=lambda row:row[0].distance(paths.interpolate(.5,normalized=True)))[1]
        k.lanes.append([round(width,3),[[round(x,3),round(y,3)]for x,y in paths.coords]])
    def add_ride(kind,color,x,y,yaw):
        p=(x,y,level(x,y)+.006)
        park(k,kind,color,p,yaw,*slope(p,axis(yaw)))
    homes=[v for v in k.traffic if v['pose'][1]<-90 or v['pose'][0]<-31 or v['pose'][0]>35]
    homes=[v for v in homes if not(-31<v['pose'][0]<-19 and -286<v['pose'][1]<-275)]
    for i,bay in enumerate((0,1,2,3,4,5,7,8,10,13,14,15,16)):
        park(k,['Hybrid','Touring','Kei','Grand'][i%4],['Pearl','Carbon','Pewter','Quartz'][i%4],*t.empty_bays[bay])
        homes.append(k.traffic[-1])
    models=[(v['kind'],v['paint'])for v in homes]
    for i,v in enumerate(homes):
        v['kind'],v['paint']=models[(i+11)%len(homes)]
    for model,paint,x,y in [('RB22','Pacific',-419,-99),('GTB','Rosso',-165,-86),('SF26','Corsa',-9,-299)]:
        v=min(homes,key=lambda item:hypot(item['pose'][0]-x,item['pose'][1]-y))
        assert hypot(v['pose'][0]-x,v['pose'][1]-y)<1
        v.update(kind=model,paint=paint)
    park(k,'Hybrid','Pearl',*t.empty_bays[11])
    for group in list(k.groups):
        if group[0]==84:k.groups.pop(group)
    add_ride('Chair','Corsa',-50.39,-297.52,81.)
    colors=['Celeste','Carbon','Pearl','Port','Aegean','Cypress','Modena']
    stands=Mesh('CycleParking')
    for i,(x,y,ang) in enumerate([
            (-48,-31,65),(-29,-42,-95),(-30,-11,-100),(20,-43,-15),(61,-32,165),
            (-422,-73,90),(-24,-229,0),(-33,-283,-90),(-115,-315,140),(-169,-83,75),
            (-268,-107,70),(-6,-47,90),(50,-229,-165),(1,-52,95),(-78,-41,150)]):
        def base(f,v,h=0.):
            a,b,_=move(move((x,y,0),axis(ang),f),axis(ang+90),v)
            return (a,b,level(a,b)+h)
        pad=parcel(base(.29,0),ang,3.36,2.67)
        t.furniture.append(pad)
        t.drive.append(pad)
        for side in (-1,1):
            m,n,_=base(0.,side*.594)
            add_ride('Bike',colors[(i*2+int(side>0))%len(colors)],m,n,ang+side*1.41)
            if i<5:
                k.traffic[-1]['wrap']='AnzuDisc' if (i+int(side>0))%2 else 'AnriDisc'
            for j in range(5):
                stands.beam(106,base(j*.41-1.05,side*1.183,.015),base((j+1)*.41-1.05,side*1.183,.015),.046,.008)
            stands.tube('Alloy',base(-1.18,side*1.13,.004),base(-1.18,side*1.13,.574),.026,10)
            stands.tube('Graphite',base(-1.18,side*1.13,.003),base(-1.18,side*1.13,.186),.04,10)
            stands.beam(106,base(-1.05,side*1.16,.015),base(-1.05,0.,.015),.052,.008)
        stands.tube('Alloy',base(-1.18,-1.13,.575),base(-1.18,1.13,.575),.026,10)
        for j in range(5):
            stands.beam(106,base(j*.41-1.05,0,.015),base((j+1)*.41-1.05,0,.015),.046,.008)
    k.put(stands,range_m=148)
    for v in k.traffic:
        if v['kind']=='Bike':continue
        x,y,z,a,*_=v['pose']
        t.furniture.append(parcel(move((x,y,z),axis(a),3.33),a,7.78,2.38))
    print('Road graph',len(k.lanes),'sections, riders',len(k.traffic))
