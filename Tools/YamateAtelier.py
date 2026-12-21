import random
from math import ceil

INK, PORCELAIN, COPING, VERT, CLAY, CAST, BRICK = 66, 73, 80, 64, 113, 99, 86
LEAF = 179
paints = {}

def start_kit():
    glazing.clear()
    vertices.clear()
    faces.clear()
    finishes.clear()
    paints.clear()

def blade(base, axis, side, rise, color, cup=.18):
    up=axis.cross(side).normalized()
    reverse=up.z<0
    if reverse: up=-up
    petal=cup<0
    seed=base.x*327+base.y*176+axis.z*137+side.y*200
    twist=sin(seed)*.22
    ribs=9 if petal else 10
    half=3 if petal else 2
    n=2*half+1
    for i in range(ribs+1):
        t=i/ribs
        width=(.06+.94*sin(t*2.37)**.79) if petal else (.026+.974*sin(t*pi)**.81)
        for j in range(-half,half+1):
            u=j/half
            v=abs(u)
            if petal:
                curl=.106*sin(7.7*u+seed)*t**3-.53*max(0.,t-.79)**1.6
                tip=t-.153*u*u*t**3+.026*t*sin(3.7*u+seed)
                fold=cup*width*u*u+twist*t*u+curl
                bulb=rise*(.5*t+.5*sin(t*1.67))
            else:
                tip=t+.027*(i%2)*v*v*width-.023*width*u*u
                fold=cup*width*v+twist*t*u+.103*sin(4.8*t+seed)*width
                bulb=rise*t*t
            p=base+axis*tip+side*(u*width)+up*(bulb+side.length*fold)
            shade=(.43+.62*t if petal else .58+.45*t)*(.96+.065*u+.052*sin(seed))
            paints[len(vertices)]=[min(255,int(c*shade)) for c in color]
            glazing[len(vertices)]=((4. if petal else 0.)+.5+.5*u,1.-t)
            vertices.append(p)
        if i:
            for j in range(n-1):
                a=len(vertices)-2*n+j
                faces.append((a,a+1,a+1+n,a+n) if reverse else (a,a+n,a+1+n,a+1))
                finishes.append(LEAF)

def stalk(a,b,r,rgb):
    i=len(vertices)
    pipe(a.lerp(b,-.015),b.lerp(a,-.008),r,LEAF,6)
    for j in range(i,len(vertices)):
        paints[j]=rgb
        glazing[j]=(8.+(j-i)%6/6.,int(j<i+6))

def flower(p,v,r,color,rng):
    normal=(v*rng.uniform(.07,1.62)+Z).normalized()
    u=normal.orthogonal().normalized()
    e=normal.cross(u)
    bud=rng.random()<.21
    if bud:r*=.64
    count=12 if bud else 27
    for i in range(count):
        a=i*2.39996+rng.uniform(-.101,.101)
        ray=u*cos(a)+e*sin(a)
        span=e*cos(a)-u*sin(a)
        t=i/count
        radius=(.52 if bud else 1.02)*r*(1.-t*.89)
        blade(p+ray*(.055*r)+normal*(.42*t*r),ray*radius+normal*r*(.26+.29*t),
              span*r*(.40 if bud else .618)*(1.-.76*t),r*(.74 if bud else .3+.06*t),color,-.49)

def bush(seed,scale,palette,potted,flowering=True):
    rng=random.Random(seed)
    U=rng.uniform
    top=Vec((0,0,0))
    if potted:
        finish=[CLAY,VERT,COPING][seed%3]
        turned(top,Z,[(0,.127),(.012,.128),(.022,.119),(.189,.154),(.202,.162),(.207,.178),(.245,.18),
                      (.254,.173),(.254,.162),(.24,.156),(.223,.155)],finish,36)
        torus(top+Z*.052,Z,.127,.004,finish)
        turned(top,Z,[(.216,.154),(.229,.157),(.235,.084)],INK,28)
        top+=Z*.229
    for j in range(17 if potted else 38):
        a=j*2.39996
        out=X*cos(a)+Y*sin(a)
        along=Z.cross(out)
        h=U(.23,.58)*scale
        end=top+out*(U(.095,.39)*scale)+Z*h
        pos=top+out*U(.01,.084)
        for k in range(1,7):
            t=k/6
            q=top.lerp(end,t)+Z*(.072*sin(t*pi)*scale)+along*U(-.032,.032)*scale
            stalk(pos,q,.0042*scale*(1.18-.48*t),(88,99,46))
            for sign in (-1,1):
                vec=(along*sign*U(.5,1.)+out*U(-.07,1.)+Z*U(-.51,1.06)).normalized()
                side=Z.cross(vec).normalized()
                size=U(.067,.124)*scale
                tint=rng.choice([(22,43,14),(44,68,19),(24,58,16),(72,90,29),(17,39,12),(49,74,18)])
                blade(q.lerp(pos,.024+.021*sign),vec*size,side*(size*.34),-size*U(.05,.39),tint)
            pos=q
        if flowering and j%3!=1:
            flower(pos,out,U(.028,.055)*scale,rng.choice(palette),rng)

def creeper():
    rng=random.Random(4993)
    U=rng.uniform
    for j in range(8):
        pos=Vec((U(-.07,.07),0,0))
        for k in range(rng.randint(19,46)):
            branch=Vec((U(-.088,.088)+.016*sin(j*3.31),U(-.025,.025),U(.067,.137)))
            q=pos+branch
            q.y=U(-.043,-.01)
            q.x=min(.35,max(-.35,q.x))
            stalk(pos,q,.005,(81,80,43))
            for a in (-1,1):
                u=Vec((a*U(.03,.108),-U(.012,.075),U(-.08,.06)))
                blade(q.lerp(pos,.022+.017*a),u,Vec((-u.z,0,u.x)).normalized()*U(.022,.05),-.013,rng.choice([(70,100,37),(88,111,38),(44,89,36),(92,127,52)]))
            pos=q

def balcony(f,x,b,width,finish,deep):
    r=width*.5
    reach=.63 if deep else .394
    height=b-.157
    f.across(x-r-.06,x+r+.06,height,.5*reach,reach+.088,.082,finish,.005)
    f.across(x-r-.067,x+r+.067,height-.043,reach+.04,.028,.024,CAST)
    for i in (-1,1):
        u=x+r*i
        bar(f(u,height-.414,.026),f(u,height-.037,reach),.05,.055,f.along,finish)
        f.jamb(u,height-.36,height+.78,.034,.068,.062,finish)
        for h in (height+.152,height+.73):
            bar(f(u,h,.03),f(u,h,reach+.054),.047,.047,f.along,finish)
        for d in np.linspace(.136,reach+.014,ceil(reach/.123)):
            f.jamb(u,height+.03,height+.752,float(d),.025,.023,finish)
    for h in (.154,.673,.742):
        f.across(x-r-.042,x+r+.042,height+h,reach+.018,.055,.044,finish,.005)
    for u in np.linspace(x-r,x+r,ceil(width/.125)+1):
        f.jamb(float(u),height+.042,height+.74,reach+.021,.031,.029,finish,.003)
    if deep:
        for u in (x-r+.043,x+r-.043):
            bar(f(u,b+1.20,.02),f(u,b+1.594,.49),.044,.035,f.along,CAST)
            bar(f(u,b+1.59,.01),f(u,b+1.568,.811),.055,.052,f.along,finish)
        pipe(f(x-r,b+1.509,.56),f(x+r,b+1.509,.56),.012,95)
        for side in (-1,1):
            pipe(f(x+side*r,b+1.515,.56),f(x+side*r,b+1.61,.56),.008,CAST)

def shutters(f,l,r,b,t,mat):
    for pos,side in ((l,-1),(r,1)):
        x=pos+.274*side
        for u in (x-.164,x+.164):
            f.jamb(u,b-.043,t+.044,.097,.056,.049,mat)
        for h in (b-.019,(t+b)*.5,t+.019):
            f.across(x-.146,x+.146,h,.097,.056,.059,mat)
        for h in np.linspace(b+.039,t-.036,28).tolist():
            sweep(f(x-.142,h,.098),f(x+.142,h,.098),f.out,[(-.024,.013),(.021,-.026),(.028,-.016),(-.019,.025)],mat)
        for h in (b+.16,t-.16):
            f.across(x-.161,x+.161,h,.127,.017,.026,CAST)
            pipe(f(x-side*.151,h-.049,.126),f(x-side*.151,h+.049,.126),.012,BRASS)

def hood(f,l,r,t,tile):
    pitch=math.atan2(.228,.717)
    start=f(l-.178,t+.372,-.016)
    step=math.ceil((r-l+.356)/.147)
    dx=(r-l+.356)/step
    axis=f.out*cos(pitch)-Z*sin(pitch)
    normal=f.out*sin(pitch)+Z*cos(pitch)
    bar(start-normal*.038+axis*.372,start+f.along*dx*step-normal*.038+axis*.372,.061,.744,normal,CEDAR)
    for j in range(step):
        base=start+f.along*(dx*(j+.5))
        for row in range(3):
            pos=base+axis*(row*.241)+normal*(.027-row*.011)
            sections=[]
            for d in (0,.288):
                rim=[f.along*(dx*(.496-.011*row)*cos(a*pi/10))+normal*(.056*sin(a*pi/10)) for a in range(11)]
                sections.append([pos+axis*d+v for v in rim]+[pos+axis*d+v-normal*.023 for v in rim[::-1]])
            join(sections,tile)
    for x in (l+.036,r-.036):
        bar(f(x,t-.297,.04),f(x,t+.129,.553),.064,.049,f.along,CEDAR)
        bar(f(x,t+.319,-.01),f(x,t+.093,.736),.071,.07,f.along,CEDAR)
    f.across(l-.184,r+.184,t+.09,.692,.073,.068,CEDAR)
    f.across(l-.184,r+.184,t+.438,.011,.054,.106,CAST)

def arch(f,x,h,r):
    join([[f(x+cos(a)*R,h+.37*sin(a)*R+.062*(R-r),d+.33*(R-r)) for R,d in [(r+.007,.071),(r+.129,.071),(r+.129,-.028),(r+.007,-.028)]] for a in np.linspace(0,pi,43)],COPING)
    for i in range(21):
        left=i*pi/21+.003
        right=(i+1)*pi/21-.003
        width=.197 if i==10 else .143
        outline=[(left,r),(left,r+width),(right,r+width),(right,r)]
        join([[f(x+cos(a)*R,h+.37*sin(a)*R+.062*(R-r),d+.33*(R-r)) for a,R in outline] for d in (.043,.149)],CLAY if i!=10 else COPING)
    for side in (-1,1):
        f.jamb(x+side*(r+.073),h-1.605,h+.01,.118,.115,.148,CLAY)
        f.across(x+side*(r+.073)-.134,x+side*(r+.073)+.134,h-.013,.151,.185,.115,COPING)

def dress_model(model,variant,openings):
    for axis,sign,l,r,b,t,plane in openings:
        if axis!=0 or sign!=1:continue
        f=Wall(-Y,plane)
        x=(l+r)*.5
        if model==64:
            if b>3. and (variant==0 or abs(x)<1.):
                balcony(f,x,b,r-l+.284,CEDAR,False)
            if variant and b>3. and abs(x)>1.:shutters(f,l,r,b,t,VERT)
        elif model==68:
            if b>3.:
                if variant==0:shutters(f,l,r,b,t,VERT)
                else:balcony(f,x,b,r-l+.208,CAST,False)
            elif x< -2.:shutters(f,l,r,b,t,VERT if variant==0 else 71)
        elif model==72:
            if b>3. and x>-1.:
                if variant==0:hood(f,l,r,t,89)
                else:shutters(f,l,r,b,t,64)
                if x>1.:balcony(f,x,b,r-l+.21,CEDAR,True)
            elif b<3. and x>1.:hood(f,l,r,t,89 if variant==0 else CLAY)
        elif model==174:
            if b>3.:
                hood(f,l,r,t,CLAY if variant==0 else 89)
                if abs(x)<1. or variant:balcony(f,x,b,r-l+.284,CAST,False)
            elif x< -1.5:arch(f,x,t+.111,(r-l)*.5+.09)
        elif model==76:
            if b<2.:arch(f,x,t+.115,(r-l)*.5+.083)
            if x< -3. and b>2. and variant:shutters(f,l,r,b,t,VERT)
        elif model==170:
            if x< -3. and b>2.:
                hood(f,l,r,t,89 if variant else CLAY)
                for u in (l+.026,r-.026):
                    bar(f(u,t-.41,.036),f(u,t+.084,.681),.029,.031,f.along,CAST)
                f.across(l-.083,r+.083,t+.071,.714,.059,.058,CAST)
            elif b<2. and variant:shutters(f,l,r,b,t,CAST)
    if model in (170,76):
        d=3.89 if model==170 else 4.11
        f=Wall(-Y,d)
        for u in (-5.19,-2.69,.031):
            for floor in range(4 if model==170 else 3):
                z=.31+floor*2.94
                if floor and u>-5:continue
                f.jamb(u,z,z+2.86,.081,.212,.214,COPING,.012)
                for h,w in ((.19,.297),(.27,.253),(2.63,.278),(2.732,.317)):
                    f.jamb(u,z+h,z+h+.078,.093,.253,w,COPING,.008)

gable_source=atelier.with_name('YamateGables.py')
exec(compile(gable_source.read_text(encoding='utf-8-sig'),str(gable_source),'exec'))

nursery_source=atelier.with_name('YamateNursery.py')
exec(compile(nursery_source.read_text(encoding='utf-8-sig'),str(nursery_source),'exec'))

def make_atelier():
    for model in (64,68,72,76,170,174):
        for variant in range(2):
            start_kit()
            dress_model(model,variant,list(glass(model)))
            export(2000+model*2+variant)
    hues=[[(233,133,144),(246,191,160),(200,67,96)],[(250,214,128),(251,234,196)],[(190,43,62),(229,86,118),(247,210,198)]]
    for k in range(6):
        start_kit()
        bush([72,76,14,45,34,53][k],.79 if k<3 else 1.51 if k<5 else .90,hues[k%3],k<3,k!=5)
        export(2500+k)
    start_kit()
    creeper()
    export(2506)
    start_kit()
    bush(42,1.3,[(192,56,48),(168,29,61),(239,122,79)],False)
    export(2507)
    start_kit()
    bush(386,1.15,[(242,213,195),(218,209,177)],False)
    export(2508)
    start_kit()
    rng=random.Random(97)
    U=rng.uniform
    for j in range(62):
        a=U(-pi,pi)
        length=U(.058,.112)
        base=Vec((U(-1.,1.),U(-.46,.46),U(.002,.006)))
        leaf=X*cos(a)+Y*sin(a)
        blade(base,leaf*length,Z.cross(leaf)*(.29*length),U(.003,.016),rng.choice([(132,96,37),(175,115,44),(167,137,55),(109,121,40),(103,71,35)]),.33)
    export(2509)
    rooflines()
    nursery()
