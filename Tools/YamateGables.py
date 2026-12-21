def dormer(center,depth,base,incline,double):
    f=Wall(-Y,depth)
    w=.766 if double else .626
    top=base+.94
    peak=top+.42
    face=[(-w,-.06),(w,-.06),(w,.94),(0,1.36),(-w,.94)]
    join([[f(center+x,base+h,d) for x,h in face] for d in (-1.19,0.)],87)
    f.across(center-w-.08,center+w+.08,base+.033,.016,.308,.106,80,.008)
    f.across(center-w+.075,center+w-.075,base+.51,.042,.097,.798,66)
    for x in (center-w+.095,center+w-.095,center):
        f.jamb(x,base+.057,top,.096,.133,.084,71,.005)
    for h in (.129,.512,.882):
        f.across(center-w+.04,center+w-.04,base+h,.096,.127,.063,71)
    for side in (-1,1):
        if double:
            f.across(center+.064*side,center+(w-.152)*side,base+.51,.106,.015,.683,68)
            f.jamb(center+.358*side,base+.124,top-.071,.126,.053,.035,71)
        else:
            for n in range(14):
                h=base+.166+n*.05
                sweep(f(center+side*.04,h,.128),f(center+side*(w-.115),h,.128),f.out,
                      [(-.049,.018),(.034,-.024),(.042,-.008),(-.043,.035)],64)
        corner=f(center+side*(w+.13),top-.02,.232)
        apex=f(center,peak+.041,.232)
        bar(apex+Y*(.004*side),corner+Y*(.004*side),.112,.172,Y,71,.007)
        bar(apex+Z*.079+Y*(.004*side),corner+Z*.079+Y*(.004*side),.194,.063,Y,72,.005)
        bar(corner-Y*.021,corner+Y*(1.16/incline+.25),.123,.139,X,71)
        for n in range(5):
            u=(n+.5)/5
            start=apex.lerp(corner,u)+Z*(.149-.005*n)+Y*(.006*n+.003*side)
            length=.24+(1.492-.433*u)/incline
            bar(start,start+Y*length,(apex-corner).length/5+.009,.077,(apex-corner).normalized(),72,.005)
        bar(f(center+side*w,top-.06,.218),f(center+side*w,top-.381,.015),.064,.064,X,69)
    pipe(apex+Z*.189-Y*.141,apex+Z*.189+Y*(1.52/incline+.18),.068,72,16)
    turned(apex+Z*.187-Y*.116,Z,[(-.12,.033),(.057,.06),(.116,.092),(.164,.076),(.328,.015)],72)

def slates(model,w,d,kind):
    peak,low,end,cx,left,right={
        68:(8.614,5.946,4.376,2.89,-2.23,1.51),
        72:(7.816,6.022,4.095,1.94,-4.43,-.82),
        174:(7.96,6.022,4.455,3.29,-2.26,1.77)}[model]
    slope=(peak-low)/(end-.42)
    half=w+.476
    tile=89 if model==72 else 85
    for sign in (-1,1):
        edge=Vec((0,sign*end,low))
        run=Vec((0,-sign,slope))
        normal=Vec((0,sign*slope,1)).normalized()
        strips=[(-half,half)] if sign>0 else [(-half,left),(right,half)]
        for l,r in strips:
            if kind in (0,2):
                n=ceil((r-l)/.264)
                step=(r-l)/n
                for j in range(n):
                    x=l+(j+.5)*step
                    origin=edge+X*x
                    count=ceil((end-.42)/.279)
                    delta=run*((end-.42)/count)
                    for k in range(count):
                        a=origin+delta*k+normal*.032
                        b=a+delta*1.13-normal*.027
                        sweep(a,b,normal,[(-.036,-step*.501),(.008,-step*.501),(.01,-step*.33),(.006,0),(.018,step*.18),
                                         (.042,step*.23),(.063,step*.34),(.053,step*.44),(.026,step*.508),(-.032,step*.508)],tile)
                    turned(origin-delta*.069+normal*.05,run,[(-.012,.042),(0,.055),(.047,.055)],tile,12)
            else:
                for x in np.linspace(l+.064,r-.064,ceil((r-l)/.36)).tolist():
                    o=edge+X*x
                    bar(o,o+run*(end-.411),.055,.032,normal,72,.005)
            if kind in (0,3):
                for x in np.linspace(l+.047,r-.047,ceil((r-l)/.408)).tolist():
                    o=edge+X*x-Z*.145
                    bar(o,o+run*.61,.166,.084,normal,71 if kind==0 else 69,.008)
    if kind==0 or kind==1:
        depth=end-.686
        dormer(cx,depth,low+slope*.686,slope,kind==0)
    if kind==2 or kind==1:
        o=Vec((min(w-.74,2.88),.544,peak))
        pipe(o-Z*.56,o+Z*2.345,.021,70)
        for level in (1.59,2.17):
            p=o+Z*level
            bar(p-X*.574,p+X*.72,.026,.023,Z,95)
            for j in range(8):
                a=p+X*(j*.17-.535)+Z*.017
                b=Y*(.38-j*.02)
                pipe(a-b,a+b,.008,95,8)
            pipe(p-X*.54+Z*.239-Y*.37,p-X*.54-Z*.239-Y*.37,.014,70)
        for s in (-1,1):
            pipe(o+Z*1.34,o+X*(s*.86)+Y*1.862-Z*(slope*2.018),.006,70,6)
    if kind==3:
        o=Vec((1.68,-1.125,peak))
        bar(o-Z*.79,o+Z*.584,.772,.602,X,86,.009)
        for h,v in ((.434,.86),(.584,.92)):
            bar(o+Z*h,o+Z*(h+.11),v,v-.162,X,80,.009)
        for s in (-1,1):
            turned(o+X*(s*.194),Z,[(.687,.142),(.867,.122),(.893,.148),(.949,.148)],113,20)

def terrace(model,w,d,kind):
    h={64:6.7,76:9.64,170:12.58}[model]
    f=Wall(-Y,d)
    a,b=-w+.386,w*.24
    if kind==0 or kind==3:
        mat=69 if kind==0 else 70
        for x in (a,(a+b)*.5,b):
            for u in (.46,2.09):
                f.jamb(x,h-.74,h+2.063,-u,.131,.131,mat)
                f.jamb(x,h-.06,h+.273,-u,.174,.174,72)
                for sign in (-1,1):
                    bar(f(x,h+1.45,-u),f(x+sign*.427,h+1.921,-u),.074,.082,Y,mat)
        for u in (.46,2.09):
            f.across(a-.14,b+.14,h+1.945,-u,.188,.149,mat,.007)
        for j,x in enumerate(np.linspace(a-.12,b+.12,ceil((b-a)/.235)).tolist()):
            bar(f(x,h+2.001,-2.386),f(x,h+2.132,-.184),.083,.173,X,mat,.005)
        if kind==3:
            for u in [a+(b-a)*i/21 for i in range(21)]:
                f.jamb(u,h-.08,h+1.919,-2.049,.072,.067,69)
    if kind in (1,3):
        o=Vec((w*.492,.91,h))
        for u in (-1,1):
            for v in (-1,1):
                p=o+X*(u*.59)+Y*(v*.59)
                bar(p-Z*.62,p+Z*1.083,.108,.115,X,70)
                pipe(p,o-X*(u*.59)+Y*(v*.59)+Z*1.03,.026,70)
                for z in ((.13,.96) if u<0 else ()):
                    bar(p+Z*z,p+Z*z-X*(u*1.18),.076,.081,Z,70)
            bar(o+X*(u*.59)-Y*.76+Z,o+X*(u*.59)+Y*.76+Z,.145,.148,Z,70)
        turned(o,Z,[(1.,.731),(1.125,.907),(1.182,.921),(2.611,.911),(2.774,.803),(2.858,.524),(2.879,.071)],73,48)
        for z in [1.133,1.57,2.013,2.43,2.601]:
            torus(o+Z*z,Z,.92,.021,95,48,8)
        for u in (-.201,.201):
            pipe(o-Y+X*u-Z*.145,o-Y+X*u+Z*3.08,.019,95)
        for n in range(12):
            p=o-Y+Z*(n*.242+.184)
            pipe(p-X*.201,p+X*.201,.016,95)
        pipe(o+Y*.734+Z*1.2,o+Y*1.056+Z*1.2,.062,70)
        pipe(o+Y*1.056+Z*1.218,o+Y*1.056-Z*.63,.061,70)
    if kind==2:
        f.across(-w-.062,w+.062,h+.17,-.139,.486,.46,86,.009)
        for k in range(4):
            f.across(-w-.152,w+.152,h+.441+k*.082,-.087,.492+k*.061,.087,80,.008)
        for x in np.linspace(-w+.12,w-.12,ceil(2*w/.224)).tolist():
            f.jamb(x,h+.18,h+.408,.139,.188,.122,80,.008)
        for x in (-w+.237,-w*.332,w*.332,w-.237):
            f.jamb(x,h-.169,h+1.117,-.159,.518,.522,86)
            f.jamb(x,h+1.078,h+1.227,-.159,.632,.638,80)
            turned(f(x,h+1.21,-.159),Z,[(0,.193),(.077,.215),(.136,.098),(.228,.161),(.343,.123),(.403,.038)],80,24)

def millwork(model,w,d,kind):
    if model in (68,72,174):
        slates(model,w,d,kind)
    else:
        terrace(model,w,d,kind)
    openings=list(glass(model))
    for axis,side in ((2,1),(2,-1),(0,-1),(0,1)):
        f=Wall(side*X if axis==2 else -side*Y,w if axis==2 else d)
        half=d if axis==2 else w
        windows=[g[2:6] for g in openings if g[0]==axis and g[1]==side]
        if kind in (0,2) and (axis or side<0):
            for i in range(16):
                h=3.236+i*.15
                intervals=[(-half+.036,half-.036)]
                for l,r,b,t in windows:
                    if h<b-.187 or h>t+.19:continue
                    intervals=[part for a,e in intervals for part in [(a,min(e,l-.124)),(max(a,r+.124),e)] if part[1]-part[0]>.067]
                for a,b in intervals:
                    sweep(f(a,h,.008),f(b,h,.008),f.out,[(-.021,-.077),(.026,-.077),(.008,.075),(-.021,.075)],71 if kind==0 else 69)
        if kind in (1,3):
            for sign in (-1,1):
                for k in range(22):
                    z=.248+.249*k
                    u=half-.186 if k%2 else half-.113
                    f.across(sign*u-(half-u),sign*u+(half-u),z+.116,.01,.067,.235,80 if kind==1 else 86,.006)
        if axis==2:
            for l,r,b,t in windows:
                if b>3. and kind==1:
                    hood(f,l,r,t,89)
                if b<3. and kind==3:
                    for i in range(13):
                        f.jamb(l+(r-l)*i/12,b-.07,t+.04,.137,.052,.029,69)
                    for h in [b+.11,b+.926,t-.14]:
                        f.across(l-.084,r+.084,h,.166,.038,.044,69)

def rooflines():
    for i,(model,w,d) in enumerate([(64,4.49,3.48),(68,4.40,3.89),(72,4.18,3.62),(174,4.79,3.98),(76,5.62,4.11),(170,5.55,3.89)]):
        for kind in range(4):
            start_kit()
            millwork(model,w,d,kind)
            export(2600+4*i+kind)
    start_kit()
