from Fabricate import *

def wheel(k):
    for name,c in [('Snow',(.788,.811,.821)),('Tangerine',(.741,.136,.013)),('Cassis',(.422,.042,.119)),('Turquoise',(.008,.381,.496)),
                   ('Leaf',(.059,.37,.138)),('Saffron',(.939,.553,.028)),('SkyBlue',(.069,.178,.508)),('Marine',(.013,.276,.297))]:
        k.palette(name,73,c,.297,.264)
    k.palette('LEDClock',73,(.994,.227,.071),.221)
    fixed=Mesh('Cosmo')
    ring=Mesh('Rim')
    cabin=Mesh('Cabin')
    base=(423.,67.,-8.24)
    yaw=11.4
    bearing=62.5
    hub=move(base,Z,bearing)
    def p(t,x,r):
        angle=t*tau/60.
        return (x,r*sin(angle),r*cos(angle))
    # Double rim trusses, triangulated cross braces, radial suspension and pivot axles.
    rainbow=['Cassis','Tangerine','Saffron','Leaf','Turquoise','SkyBlue']
    for j in range(60):
        shade=rainbow[(j//5)%6]
        for s in (-1,1):
            for r,x,d in [(49.75,2.1,.176),(47.55,2.57,.211),(46.57,2.598,.096)]:
                ring.tube('Snow',p(j,s*x,r),p(j+1,s*x,r),d,8,caps=False)
            ring.tube(95,p(j,s*2.57,47.55),p(j+.5,s*2.1,49.75),.099,6)
            ring.tube(95,p(j+.5,s*2.1,49.75),p(j+1,s*2.57,47.55),.099,6)
            ring.tube('Snow',p(j,s*2.601,46.56),p(j,s*2.09,49.75),.124,7)
            ring.tube('Snow',p(j,s*3.94,4.1),p(j,s*2.56,47.55),.121,7,caps=False)
            ring.tube(95,p(j-.83,s*3.36,6.42),p(j,s*2.57,47.55),.059,6,caps=False)
            ring.tube(shade,p(j,s*4.02,8.27),p(j,s*2.81,46.47),.078,6,caps=False)
            for r in [18.1,32.7,39.52]:
                x=s*lin(3.94,2.56,(r-4.1)/43.45)
                ring.beam(95,p(j,x,r),p(j+1,x,r),.099)
        ring.tube(99,p(j,-2.55,49.75),p(j,2.55,49.75),.173,8)
        ring.tube('Snow',p(j,-2.55,47.55),p(j+1,2.55,47.55),.125,7)
    fixed.tube('Marine',(-7.4,0,bearing),(7.4,0,bearing),6.828,36)
    for s in (-1,1):
        fixed.tube(95,(s*6.91,0,bearing),(s*7.97,0,bearing),6.136,36)
        for sign in (-1,1):
            a,b=(s*11.84,26.31*sign,1.),(s*5.478,0,bearing)
            fixed.tube('Marine',a,b,1.44,14,1.066)
            fixed.box(79,at(a,.74),(6.45,8.73,4.35))
            for step in range(1,7):
                c=blend(a,b,step/7)
                fixed.tube(95,c,move(c,unit(sub(b,a)),.32),1.51-step*.052,12)
            fixed.tube('Marine',(s*11.84,26.31*sign,4.5),(s*10.55,0,17.54),.79,10)
        fixed.tube('Marine',(s*10.55,-20.117,15.47),(s*10.55,20.117,15.47),.79,10)
        # Stationary dial, both faces. The live clock is attached to the
        # unrotated hub in AnzuDistrict, with no baked digits behind it.
        fixed.box('Alloy',(s*8.034,0,bearing),(.648,16.19,6.13))
        fixed.box('Vinyl',(s*8.327,0,bearing),(.353,15.88,5.91))
        for edge in (-1,1):
            fixed.box(99,(s*8.543,0,bearing+edge*2.986),(.182,16.12,.181))
            fixed.box(99,(s*8.536,edge*7.956,bearing),(.157,.134,5.97))
        fixed.box('Marine',(s*8.494,0,bearing+3.073),(.879,16.32,.155))
    # Central rotating axes stay separate from the level gondola cabins.
    cabin.roundbox('Cassis',(0,0,-3.412),(3.08,2.572,1.034),.379,steps=4)
    cabin.roundbox('Wind',(0,0,-2.458),(2.935,2.453,1.591),.351,steps=4)
    cabin.roundbox('Cassis',(0,0,-1.624),(3.082,2.572,.38),.171,steps=3)
    for s in (-1,1):
        cabin.beam(95,(s*1.304,0,-.025),(s*1.338,0,-1.553),.233)
        for side in (-1,1):
            cabin.beam(73,(s*1.39,side*.826,-1.684),(s*1.411,side*.907,-3.117),.092)
            cabin.beam(95,(s*1.283,0,-.37),(s*1.332,side*.915,-1.597),.111)
        cabin.box(73,(s*1.489,0,-2.446),(.069,.088,1.479))
        cabin.box(95,(0,s*1.242,-2.447),(.082,.082,1.481))
    cabin.roundbox(95,(0,0,-1.353),(1.086,.766,.257),.095)
    cabin.export(k)
    for i in range(60):
        paint='Lens' if i%15==3 else rainbow[(i//5)%6] if i%5 else 'Cassis'
        u=49.75*sin(i*tau/60.)
        q=move(hub,axis(yaw+90),u)
        q=move(q,Z,49.75*cos(i*tau/60.))
        k.put('Cabin',q,yaw,range_m=0,shadow=False,slot=paint)
    for z,h,d,w,m in [(-2.3,4.66,52,81,79),(1.,2.1,25.,58.,77),(3.12,2.28,19.,42.,65),
                        (5.12,1.805,18.65,41.,84),(6.12,.42,21.,45.,73),(8.12,3.7,13.,20.,84)]:
        fixed.box(m,(0,0,z),(d,w,h))
    for i in range(21):fixed.box(73,(-9.51,-20+i*2,4.69),(.238,.171,3.11))
    k.put(fixed,base,yaw,range_m=0)
    k.put(ring,hub,yaw,range_m=0,shadow=False)
    for i in range(16):
        if i in [3,4,7,12]:continue
        k.put(['Auto_Hybrid','Auto_Touring','Auto_Kei','Auto_Grand'][i%4],(322.75+i*3.5,129.7,-8.13),90 if i%3 else -90,range_m=624,shadow=False,slot=['Pearl','Carbon','Pewter','Quartz'][i%4])
        k.put(['Glass_Hybrid','Glass_Touring','Glass_Kei','Glass_Grand'][i%4],(322.75+i*3.5,129.7,-8.13),90 if i%3 else -90,range_m=624,shadow=False)
    skyline(k)

def skyline(k):
    m=Mesh('MinatoMirai')
    # Concave inner bay, a curved white sail and the stepped roofs behind the wheel.
    for i in range(3):
        x,y=(106.+i*31.,-159.-i*53.)
        h=101.+26.*i
        m.box(79,(x,y,h*.5),(38.1,46.1,h))
        for j in range(int(h/4)):
            z=j*4.05+1.552
            m.box(84,(x,y,z),(38.85,46.98,2.89))
        for a in [1,-1]:
            for s in [-1,1]:
                m.box(71,(x+a*18.5,y+s*22.45,h*.5),(2.4,2.4,h+.97))
        m.box(95,(x,y,h+.9),(26.,33.,3.76))
    center=(105.,209.,0.)
    for j in range(30):
        t=j/30
        length=77.*(1-t**1.43)+6.
        for s in (-1,1):
            for a in range(8):
                def loc(t,u):
                    y=(1-t**1.43)*77.*u+6*u
                    return add(center,(s*(8.5+4.68*sin(u*pi)),y,t*111.))
                a0,b0=loc(t,a/8),loc(t,(a+1)/8)
                a1,b1=loc(t+1/30,a/8),loc(t+1/30,(a+1)/8)
                m.face(84,[a0,b0,b1,a1],(s,0,0))
                m.beam(71,a1,b1,.56,.915)
            m.beam(73,loc(t,1),loc(t+1/30,1),1.748,1.78)
            m.beam(73,loc(t,0),loc(t+1/30,0),2.76,2.856)
        m.box(71,add(center,(0,0,111*t)),(18.22,1.58,3.72))
        m.box(73,add(center,(0,length,111*t)),(18.23,1.637,3.82))
    m.box(163,(69.,238.,.12),(163,142,8.2))
    k.put(m,(475.,-29.,-8.14),range_m=0)
