def frond(origin,axis,side,arc,tint,bend):
    vertical=axis.cross(side).normalized()
    if vertical.z<0:vertical=-vertical
    idx=len(vertices)
    for k,w in enumerate((.08,.851,1.,.72,.032)):
        t=k*.25
        mid=origin+axis*t+Z*(arc*t*t)+side*(bend*sin(pi*t))
        for sign in (-1,0,1):
            p=mid+side*(w*sign)+vertical*(side.length*abs(sign)*.34*w)
            glazing[len(vertices)]=(.5+.5*sign,1.-t)
            paints[len(vertices)]=tuple(max(1,min(255,int(c*(.54+.56*t+.08*sign)))) for c in tint)
            vertices.append(p)
        if k:
            for j in range(2):
                i=idx+(k-1)*3+j
                faces.append((i,i+3,i+4,i+1) if axis.cross(side).z>=0. else (i,i+1,i+4,i+3))
                finishes.append(LEAF)

def cypress(seed):
    rng=random.Random(seed)
    U=rng.uniform
    top=8.46
    turned(-Z*.27,Z,[(0,.241),(.406,.152),(.796,.113),(1.32,.105),(4.62,.071),(8.6,.016)],166,18)
    for k in range(226):
        t=(k+.36)/226.
        h=.33+t*7.78
        theta=k*2.39996+U(-.114,.114)
        axis=X*cos(theta)+Y*sin(theta)
        side=Z.cross(axis)
        reach=(.092+.847*sin((.096+.904*t)*pi)**.54*(1.-.31*t))*U(.74,1.026)
        length=U(.55,1.28)*min(1.,(1.-t)*5+.17)
        base=Z*h
        mid=base+axis*(.77*reach)+Z*(.23*length)
        finish=base+axis*reach+Z*length+side*U(-.116,.116)
        pipe(base,mid,.017*(1.-.63*t),166,6)
        pipe(mid,finish,.009*(1.-.44*t),166,5)
        for j in range(12):
            u=(j+U(0,.75))/12
            a=base.lerp(mid,.52+1.2*u) if u<.4 else mid.lerp(finish,(u-.4)/.6)
            direction=Z*U(.53,1.15)+axis*U(.13,.42)+side*U(-.71,.71)
            size=U(.15,.36)*(.98-.43*t)
            b=a+direction*size
            stalk(a,b,.0039,(55,68,33))
            color=rng.choice([(36,65,29),(41,74,42),(74,103,49),(47,82,45),(58,90,46)])
            for n in range(7):
                angle=2.39996*n+k
                v=side*cos(angle)+axis*sin(angle)
                span=(v*.56+direction)*size*U(.4,.875)
                frond(a.lerp(b,n/7),span,Z.cross(span).normalized()*(size*.112),size*.067,color,U(-.43,.43))

def boxwood(seed):
    rng=random.Random(seed)
    U=rng.uniform
    for j in range(106):
        a=j*2.39996
        v=X*cos(a)+Y*sin(a)
        across=Z.cross(v)
        root=Vec((U(-.318,.318),U(-.878,.878),.77))
        if j%3:
            root.x=(1. if j%3==1 else -1.)*.345
            root.z=U(.26,.763)
            v=(X*(1 if root.x>0 else -1)+v*.47).normalized()
            across=Z.cross(v)
        shoot=Z*U(.091,.25)+v*U(.089,.175)
        stalk(root,root+shoot,.0031,(94,111,55))
        for i in range(9):
            pos=root+shoot*(.24+i*.093)
            angle=i*2.39996
            direction=v*cos(angle)+across*sin(angle)
            length=U(.047,.096)
            tint=rng.choice([(37,68,25),(77,108,37),(99,124,39),(56,84,23),(60,94,32)])
            frond(pos,(direction+Z*U(.12,.97))*length,Z.cross(direction)*(.34*length),-length*.22,tint,U(-.44,.39))

def liriope(seed):
    rng=random.Random(seed)
    U=rng.uniform
    for j in range(18):
        origin=Vec((U(-.407,.407),U(-.127,.127),-.031))
        for k in range(16):
            theta=k*2.39996+j
            v=X*cos(theta)+Y*sin(theta)
            length=U(.24,.49)
            frond(origin+v*U(.001,.03),v*U(.092,.324)+Z*length,Z.cross(v)*U(.007,.015),-length*U(.37,1.02),
               rng.choice([(78,104,34),(52,79,22),(62,84,39),(119,125,56)]),U(-.77,.72))

def marker():
    o=Vec((0,0,0))
    bar(o,o+Z*.033,.369,.369,X,66,.015)
    bar(o+Z*.029,o+Z*.053,.342,.342,X,90,.018)
    turned(o,Z,[(.052,.157),(.07,.157),(.078,.139),(.661,.039),(.681,.038),(.69,.032),(.69,.025),(.645,.026)],90,48)
    for h in (.337,.493):
        r=.14-(h-.078)*.17153
        turned(o,Z,[(h,r),(h+.069,r-.01183)],73,48)
    torus(o+Z*.074,Z,.149,.008,90,48)

def nursery():
    for j,fn in enumerate([cypress,boxwood,liriope]):
        start_kit()
        fn(7247 if j==2 else 7231+j)
        export(2510+j)
    start_kit()
    marker()
    export(2513)
    start_kit()
