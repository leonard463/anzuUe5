"""Takakura house joinery, tiles and domestic props for StreetFacades.

Coordinates in this file are (house X, depth from street, height above
the current storey), in metres. Use proper rotations for each FBX pivot.
Existing door, mirror, seating and clothing sockets remain in place.
"""

def room(x,d,h):
    return Vec((-x,d,h))


def block(p,w,d,h,m,bevel=.002):
    bar(p-X*w*.5,p+X*w*.5,h,d,Z,m,bevel)


def box(x,d,h,w,l,t,m,bevel=.002):
    block(room(x,d,h),w,l,t,m,bevel)


def lip(ring,top,m):
    """Open underside seated in mortar. No unseen backs or coplanar caps."""
    n=len(ring)
    start=len(vertices)
    vertices.extend(ring)
    vertices.extend(top)
    for i in range(n):
        j=(i+1)%n
        faces.append((start+i,start+j,start+n+j,start+n+i))
        finishes.append(m)
    faces.append(tuple(range(start+n,start+n+n)))
    finishes.append(m)


def octagon_floor(a,b,c,d,spacing,drain=None):
    # White octagons and blue-black dot insets as in the Yamate bathrooms.
    # The narrow grout gap is a lower continuous bed, never open to the floor.
    nx,ny=round((b-a)/spacing),round((d-c)/spacing)
    dx,dy=(b-a)/nx,(d-c)/ny
    box((a+b)*.5,(c+d)*.5,.010,b-a,d-c,.019,97)
    fx,fy=dx*.5-.0012,dy*.5-.0012
    r=.149*min(dx,dy)
    def tile(p,profile,m,lift=0.):
        lip([p+X*x+Y*y for x,y in profile],
            [p+X*(x*.975)+Y*(y*.975)+Z*(.0026+lift) for x,y in profile],m)
    for j in range(ny):
        for i in range(nx):
            p=room(a+(i+.5)*dx,c+(j+.5)*dy,.01925)
            z=[]
            for sx,sy in ((1,1),(-1,1),(-1,-1),(1,-1)):
                l=r if 0<=i-sx<nx and 0<=j+sy<ny else 0.
                if l:
                    pts=[(sx*fx,sy*(fy-l)),(sx*(fx-l),sy*fy)]
                    z.extend(pts if sx==sy else pts[::-1])
                else:
                    z.append((sx*fx,sy*fy))
            if drain and (i,j)==drain:
                block(p,.983*dx,.983*dy,.005,CHROME)
                block(p+Z*.003,.83*dx,.83*dy,.003,RECESS)
                for k in range(-5,6):
                    block(p+X*(k*dx*.074)+Z*.005,.042*dx,.872*dy,.004,STEEL,.001)
                for sx in (1,-1):
                    for sy in (1,-1):
                        u=p+X*(sx*.45*dx)+Y*(sy*.45*dy)+Z*.002
                        pipe(u,u+Z*.001,.003,CAST,8)
            else:
                tile(p,z,120 if (i*7+13*j)%19 else 94)
            if i and j:
                u=room(a+dx*i,c+dy*j,.01925)
                tile(u,[(r,0),(0,r),(-r,0),(0,-r)],130 if min(i,nx-i,j,ny-j)>1 else 98,-.0003)


def glazed_wall(f,l,r,top=1.664,b=.223,grid=.134,clay=(98,130,131,131),key=0):
    if r-l<.004 or top-b<.004:return
    # Tiles end at a return or a jamb. The top sanitary rail is continuous
    # on each pier. Every window sill splits the fascia as well as the field.
    nx=max(1,round((r-l)/grid))
    ny=max(1,round((top-b)/(grid*1.12)))
    dx,dh=(r-l)/nx,(top-b)/ny
    f.across(l,r,(b+top)/2,-.006,.014,top-b,97)
    for j in range(ny):
        for i in range(nx):
            w=dx/2-.0013
            h=dh/2-.0013
            u=l+dx*(i+.5)
            v=b+dh*(j+.5)
            m=clay[((i+17)*(j+31)*15013+key+i*551+j*7727)%127%len(clay)]
            lip(*[[f(u+x*(w-t),v+y*(h-t),s) for x,y in ((-1,-1),(1,-1),(1,1),(-1,1))]
                  for s,t in ((.00070,0),(.0035,.00145))],m)
    f.across(l,r,top+.008,.001,.020,.020,clay[0],.004)
    f.across(l,r,top+.022,-.001,.015,.009,clay[-1],.002)


def bottle(p,r,h,finish,cap,band=True):
    n=16
    turned(p,Z,[(0,r*.79),(.004,r*.96),(.012,r),(.69*h,r),
                (h*.76,r*.93),(h*.845,r*.52),(h*.91,r*.51)],finish,n)
    turned(p,Z,[(h*.88,r*.57),(h*.909,r*.57),(h*.916,r*.545),
                (h*.986,r*.54),(h,r*.48)],cap,n)
    if band:
        turned(p,Z,[(h*.29,r+.0006),(h*.595,r+.0006)],PAPER,n)
        turned(p,Z,[(h*.37,r+.001),(h*.403,r+.001)],cap,n)


def towel(f,x,h,d,w,l,mat):
    # Cloth falls around the bar with a bound hem, distinct front and back.
    for i in range(36):
        a=(i/36-.5)*w
        b=((i+1)/36-.5)*w
        def fold(u,t):
            return f(x+u,h-t+.007*cos(u*21),d+.008*sin(39*u)+.003*sin(83*u)+.009*t)
        profile=[]
        for u in (a,b):
            ring=[fold(u,l)-f.out*.007,fold(u,.02)-f.out*.007]
            for k in range(9):
                angle=pi*k/8
                ring.append(fold(u,.02-.03*sin(angle))-f.out*(.037-.03*cos(angle)))
            ring.extend([fold(u,.02)-f.out*.067,fold(u,.62*l)-f.out*.067,
                         fold(u,.62*l)-f.out*.075,fold(u,.02)-f.out*.075])
            for k in range(1,9):
                angle=pi-pi*k/8
                ring.append(fold(u,.02-.037*sin(angle))-f.out*(.037-.037*cos(angle)))
            ring.append(fold(u,l))
            profile.append(ring[::-1])
        join(profile,mat)
        for level,th in ((l-.048,.009),(l-.031,.004),(l-.007,.008)):
            bar(fold(a,level),fold(b,level),.002,th,f.out,63 if level<l-.01 else mat,.0005)


def cross_tap(p,out,span=.202,brass=False):
    normal=out.cross(Z)
    finish=BRASS if brass else CHROME
    for side in (-1,1):
        base=p+normal*(span*side)
        turned(base,Z,[(0,.043),(.01,.046),(.022,.034),(.026,.028),(.046,.019),
                       (.058,.018),(.075,.029),(.083,.023)],finish,20)
        for u in (normal,out):
            pipe(base+Z*.075-u*.048,base+Z*.075+u*.048,.008,finish,12)
            for direction in (1,-1):
                pt=base+Z*.075+direction*u*.048
                turned(pt-Z*.011,Z,[(0,.006),(.006,.010),(.016,.010),(.022,.006)],finish,10)
        turned(base+Z*.082,Z,[(0,.019),(.005,.016),(.009,.011)],120,14)
        pipe(base+Z*.091,base+Z*.092,.006,98 if side>0 else 90,12)
    turned(p,Z,[(0,.043),(.009,.046),(.013,.037),(.035,.027),(.052,.019)],finish,24)
    path=[p+Z*.043]+[p+Z*(.099+.098*sin(q*pi/20))+out*(.098-.098*cos(q*pi/20)) for q in range(21)]
    bend(path,normal,.015,finish,16)
    turned(path[-1]-Z*.022,Z,[(0,.016),(.002,.018),(.022,.018),(.024,.016)],finish,16)


def bathroom_details():
    octagon_floor(-14.89,-12.45,.103,3.075,.113)
    octagon_floor(-12.265,-5.125,.103,6.388,.136,(47,8))
    # Wet rooms: window glass and timber frames belong to the exterior shell.
    for f,l,r,k in ((Wall(Y,.13),-14.866,-14.718,0),(Wall(Y,.13),-13.370,-12.475,1),
                    (Wall(-X,-14.852),-3.075,-.122,2),(Wall(-Y,-3.045),13.899,14.866,3),
                    (Wall(-Y,-3.045),12.477,12.540,4),
                    (Wall(X,12.493),.13,.724,5),(Wall(X,12.493),2.076,3.06,6),
                    (Wall(-X,-12.222),-.724,-.13,7),(Wall(-X,-12.222),-6.349,-2.075,8),
                    (Wall(Y,.148),-12.234,-9.848,9),(Wall(Y,.148),-8.075,-5.152,10),
                    (Wall(X,5.153),.131,6.365,11),(Wall(-Y,-6.35),5.133,8.32,12),
                    (Wall(-Y,-6.35),9.779,12.231,13)):
        glazed_wall(f,l,r,key=k)
    glazed_wall(Wall(Y,.13),-14.718,-13.370,.852)
    glazed_wall(Wall(Y,.148),-9.848,-8.075,.692)
    # Porcelain sills with a drip edge. A sash lock is visible on the meeting rail.
    f=Wall(Y,.148)
    f.across(-9.89,-8.034,.739,.007,.182,.058,120,.008)
    f.across(-9.859,-8.065,.708,.036,.092,.012,94)
    for x,h in ((-8.96,1.835),(-14.05,1.551)):
        base=room(x,.128,h)
        block(base,.113,.024,.038,BRASS,.006)
        pipe(base,base+Y*.029,.012,CHROME)
        pipe(base+Y*.032,base+Y*.034-X*.065+Z*.022,.009,BRASS)
    # Soaps, face cloth and tap detailing at the original sink.
    f=Wall(-X,-14.864)
    edged(f,-1.812,1.162,.018,.072,.102,.03,120,.018)
    turned(f(-1.812,1.163,.028),-X,[(0,.027),(.026,.019),(.043,.011),(.049,.017)],CHROME,16)
    for u,m in ((-.744,83),(-.835,125),(-.910,98)):
        bottle(f(u,1.169,.184),.023,.096 if m==83 else .071,m,BRASS)
    for j in range(2):
        u=-1.507+.057*j
        bottle(f(u,1.37,.122),.021,.098+j*.029,120 if j else 63,CHROME)
    for s in (-1,1):
        pos=room(-14.767,.97+.169*s,1.071)
        pipe(pos,pos+Z*.011,.013,120)
        pipe(pos+Z*.010,pos+Z*.012,.006,90 if s<0 else 98)
    # Sconce with twin opal globes and ribbed shades.
    for cx,depth in ((-14.83,.974),(-12.19,4.58)):
        p=room(cx,depth,2.264)
        turned(p,-X,[(0,.076),(.019,.081),(.033,.072),(.038,.031),(.174,.023)],BRASS)
        for s in (-1,1):
            e=p-X*.17+Y*s*.235
            pipe(p-X*.17,e,.009,BRASS)
            turned(e-Z*.043,Z,[(0,.053),(.011,.059),(.024,.053),(.046,.035)],BRASS)
            turned(e-Z*.198,Z,[(0,.069),(.009,.076),(.027,.078),(.118,.063),(.157,.044)],81,24)
            torus(e-Z*.192,Z,.074,.003,BRASS,24,5)
    # A shallow shower caddy on the wall and an actual latch on the glass.
    for h in (1.19,1.55):
        p=room(-5.305,.59,h)
        block(p,.298,.364,.016,CHROME)
        for side in (-1,1):
            pipe(p+X*.14+Y*(side*.17),p+X*.14+Y*(side*.17)+Z*.062,.005,CHROME)
            pipe(p-X*.149+Y*(side*.17)+Z*.06,p+X*.14+Y*(side*.17)+Z*.06,.005,CHROME)
        pipe(p+X*.14+Y*.17+Z*.061,p+X*.14-Y*.17+Z*.061,.005,CHROME)
        for k in range(3):
            bottle(p+Y*((k-1)*.104)+Z*.009,.038,.207-.039*k,
                   (63,120,125,130)[k+int(h>1.4)],94 if k==0 else BRASS)
    for u in (.478,1.755):
        box(-6.503,.178,u,.067,.095,.097,CHROME,.005)
        pipe(room(-6.483,.176,u-.053),room(-6.483,.176,u+.053),.013,STEEL)
    for z in (.872,1.246):
        pipe(room(-6.60,2.189,z),room(-6.437,2.189,z),.014,CHROME)
        for side in (-1,1):
            pos=room(-6.51+side*.021,2.189,z)
            pipe(pos,pos-X*(side*.009),.025,CHROME,20)
    for a in (-6.60,-6.437):
        pipe(room(a,2.189,.856),room(a,2.189,1.262),.012,CHROME)
    # A folded bath sheet hung on the existing hook rail. Below the shelf,
    # rolled and folded towels replace the book-like cuboids of the old asset.
    towel(Wall(-X,-12.239),-2.948,1.586,.164,.437,.564,120)
    for shelf in (.561,1.236,2.005):
        for k in range(3):
            for t in range(2):
                u=2.773+k*.477
                w=.399-.011*t
                p=room(-5.53,u,shelf+.049+t*.096)
                mat=(137,133,63,121,110,94)[k*2+t]
                block(p,.501,w,.092,mat,.026)
                for j in range(2):
                    torus(p+Y*(.119+j*.019)+X*.186,Y,.045,.0025,94,20)
                pipe(p+X*.241-Y*(w*.5),p+X*.241+Y*(w*.5),.043,mat,16)
                for j in (-1,1):
                    torus(p+X*.241+Y*j*(w*.5-.018),Y,.043,.003,120,20)
    # Shower bench, dovetailed stiles, slatted cedar top.
    p=room(-6.002,4.78,.023)
    for sx in (-1,1):
        for sy in (-1,1):
            u=p+X*.203*sx+Y*.377*sy
            bar(u,u+Z*.427-X*.033*sx,.045,.041,X,HONEY,.004)
    for sy in (-1,1):
        bar(p-X*.207+Y*.377*sy+Z*.408,p+X*.207+Y*.377*sy+Z*.408,.053,.042,Z,OAK,.004)
    for j in range(-3,4):
        q=p+X*j*.070+Z*.445
        bar(q-Y*.467,q+Y*.467,.029,.065,Z,HONEY,.008)
        for s in (-1,1):pipe(q+Y*.377*s+Z*.014,q+Y*.377*s+Z*.0155,.004,BRASS,10)
    # Window-side bath tray and a comb.
    for j in range(-3,4):
        box(-8.99+.051*j,1.151,.804,.045,1.606,.023,HONEY,.004)
    for s in (-1,1):
        box(-8.99,1.151+s*.57,.785,.384,.041,.035,OAK,.004)
    for j,m in enumerate((63,125,94)):
        bottle(room(-9.069+.083*j,.634+.062*(j%2),.816),.034,.178-.026*j,m,BRASS)
    for j in range(22):
        box(-8.94,1.294+j*.006,.818,.059,.003,.004,WAL,.0008)
    box(-8.97,1.365,.818,.011,.169,.007,OAK,.0015)


def scallop(f,mid,b,t,span,m,cut=.15):
    """Gathered pleats with sewn hems, rings, rosette and tassel."""
    side=-1 if span<0 else 1
    w=abs(span)
    f.across(min(mid,mid+span),max(mid,mid+span),t+.059,.093,.025,.023,BRASS)
    for j in range(6):
        torus(f(mid+span*(j+.5)/6,t+.047,.095),f.along,.027,.004,BRASS,12,6)
    P=[]
    for q in [0,.054,.21,.409,.45,.478,.49,.536,.722,.882,.961,1.]:
        row=[]
        for i in range(37):
            k=i/36.
            y=(1.-abs(q-.478)*1.855)
            gathers=.76*y**2+.18*y
            u=mid+side*((w-cut)*.178*gathers+k*(w-(w-cut)*gathers))
            wave=sin(k*10*pi+q*.36)
            o=.095+wave*(.031-.018*gathers)+.047*(k-.5)**2
            row.append(f(u,b+(t-b)*q+.008*wave,o))
        P.append(([p-f.out*.005 for p in row]+row[::-1])[::side])
    join(P,m)
    v=b+(t-b)*.478
    u=mid+side*(w*.157+.29*cut)
    a=f(u,v,.145)
    f.across(u-.09,u+.09,v,.108,.043,.042,BRASS,.004)
    turned(a-f.out*.034,f.out,[(0,.026),(.024,.03),(.038,.017)],BRASS)
    bend([a,a-Z*.151+f.out*.016,a-Z*.225-side*f.along*.028],f.along,.004,BRASS)
    turned(a-Z*.225-side*f.along*.028,-Z,[(0,.01),(.021,.021),(.038,.015),(.099,.028)],HONEY)


def plate(p,r,m=120):
    turned(p,Z,[(0,r*.54),(.003,r*.57),(.005,.64*r),(.011,r*.89),
                (.018,r),(.022,r),(.021,.912*r),(.009,r*.579)],m,36)
    torus(p+Z*.021,Z,r*.94,.0019,BRASS,36,5)


def cup(p,r=.046,h=.075,m=120):
    turned(p,Z,[(0,.68*r),(.006,.702*r),(.012,.86*r),(.032,.956*r),
                (h-.004,r),(h,r),(h,.93*r),(.018,.88*r),(.012,.69*r)],m,32)
    torus(p+Z*h,Z,r,.0012,BRASS,32)
    bend([p+X*(r*(.872+.612*sin(t*pi/12)))+Z*h*(.513+.33*cos(t*pi/12)) for t in range(13)],Y,.004,m)
    turned(p,Z,[(h-.012,.921*r),(h-.011,.921*r)],113,24)


def kitchen_trim(raw,old):
    result=[]
    for m,idx in old:
        if m in (73,71,128):
            # Remove the enamel wall units and tiled backing above the
            # worktop on the west wall. Keep the opposite cabinet run.
            pts=raw[idx,:3]*(-1,1,-1)
            west=(pts[:,:,0]<-13.77)&(pts[:,:,1]>.921)&(pts[:,:,2]>.85)&(pts[:,:,2]<5.62)
            idx=idx[~west.all(1)]
        if m==94:
            x,h,d=(raw[idx,:3].mean(axis=1)*(-1,1,-1)).T
            idx=idx[~((d>8.82)&(d<9.88)&(x<-13.12)&(h<.99))]
        if len(idx):result.append((m,idx))
    return raw,result


def pantry_door(raw,old):
    # The swinging leaf is shared. Its gallery side is walnut in the dining room.
    result=[]
    for m,idx in old:
        if m==64:
            back=raw[idx,2].mean(1)>.0001
            result.append((117,idx[back]))
            idx=idx[~back]
        result.append((m,idx))
    return raw,result


def kitchen_details():
    # The old solid worktop under the interior borrowed light is cut out
    # rather than drawing a rectangle over it. Soft porcelain rolled rim.
    f=Wall(-Y,-9.78)
    for x,d,w,l in ((-14.635,9.375,.37,.91),(-13.365,9.375,.37,.91),
                    (-14.,9.008,.904,.176),(-14.,9.712,.904,.236)):
        box(x,d,.925,w,l,.088,94,.012)
    rings=[]
    for z,w,d,cut in ((.944,.496,.297,.041),(.983,.501,.298,.046),(.998,.495,.293,.057),
                      (.998,.431,.229,.075),(.985,.413,.211,.086),(.785,.386,.184,.095),
                      (.761,.362,.161,.097),(.754,.339,.145,.094)):
        ring=[]
        for i,(u,v) in enumerate(((1,1),(-1,1),(-1,-1),(1,-1))):
            for j in range(7):
                a=(i+j/6)*pi/2.
                ring.append(room(-14.,9.353,z)+X*((w-cut)*u+cut*cos(a))+Y*((d-cut)*v+cut*sin(a)))
        rings.append(ring)
    join(rings,120)
    turned(room(-14.,9.353,.754),Z,[(0,.04),(.003,.04),(.004,.032)],CHROME)
    for j in range(7):
        box(-14+.005*(j-3),9.353,.759,.0023,.034,.002,CAST,.0005)
    cross_tap(room(-14.,9.708,.967),-Y,.189)
    box(-14.,9.767,1.054,1.645,.084,.177,120,.005)
    for i in range(7):
        p=room(-13.481+i*.039,9.364,.968)
        bar(p-Y*.248,p+Y*.248,.009,.017,Z,120,.004)
    # Fluted glazing bars, blue gathered curtain ends and a brass draw rail.
    for x in (13.221,13.627,14.012,14.412,14.80):
        f.jamb(x,1.142,2.974,.009,.044,.028,120)
    for h in (1.136,1.985,2.448,2.966):
        f.across(13.201,14.799,h,.009,.047,.038,120)
    f.across(13.15,14.857,3.04,.13,.034,.034,BRASS)
    scallop(f,13.188,1.215,2.985,.376,133,.089)
    scallop(f,14.818,1.215,2.985,-.36,133,.089)
    bottle(room(-14.668,9.582,.97),.041,.201,63,BRASS)
    # Return of the honey tile backsplash at both doors. Keep hinges free.
    for f,l,r in ((Wall(-Y,-9.864),9.953,11.442),(Wall(X,9.956),8.365,9.865),
                  (Wall(X,9.956),5.41,6.855)):
        glazed_wall(f,l,r,1.622,.239,.154,(128,))
    f=Wall(X,11.067)
    for h in (.341,.871,1.764):
        f.across(5.598,6.623,h,-.023,.016,.019,CAST,.003)
    for h in (.757,1.82):
        f.across(5.642,6.575,h,.037,.061,.056,120,.012)
        for a in (5.682,6.535):
            pipe(f(a,h,-.049),f(a,h,.048),.016,CHROME)
    edged(f,6.372,1.661,.008,.198,.042,.014,STEEL,.004)
    for a in range(5):
        f.jamb(6.315+.027*a,1.651,1.669,.018,.005,.011,CAST)
    # Herb jars and a maple chopping board outside the active burner/plate area.
    for i in range(5):
        p=room(-14.636,1.269+i*.209,.935)
        h=.186+.035*(i%3)
        turned(p,Z,[(0,.064),(.01,.067),(h-.019,.067),(h,.06)],120 if i!=3 else 63,24)
        turned(p+Z*h,Z,[(0,.067),(.014,.071),(.021,.061),(.026,.017),(.04,.012),(.056,.025)],OAK,20)
        for z in (.014,.033,h-.033):torus(p+Z*z,Z,.067,.0025,BRASS,24,5)
        block(p+X*.067+Z*(h*.52),.004,.067,.046,64,.003)
        for k in range(i+1):
            block(p+X*.070+Z*(h*.51)+Y*((k-.5*i)*.011),.002,.003,.018,94,.001)
    q=room(-14.241,1.544,.947)
    block(q,.351,.547,.025,HONEY,.009)
    for i in range(5):block(q+X*(i*.061-.122)+Z*.0125,.003,.538,.001,OAK,.0004)
    for j in range(3):
        b=q+X*(.074-.056*j)+Y*(j*.099-.143)+Z*.012
        turned(b,Z,[(0,.017),(.014,.033),(.042,.04),(.073,.024),(.078,.008)],91 if j else 90,16)
        pipe(b+Z*.073,b+Z*.092+X*.011,.003,93)
    # Right-hand sink fittings and the under-cabinet diffuser.
    f=Wall(X,9.984)
    f.across(3.29,5.369,1.876,.213,.144,.018,STEEL,.004)
    f.across(3.36,5.31,1.862,.213,.096,.013,81,.004)
    for i in range(3):
        bottle(room(-10.15,4.932+i*.15,.981),.039,.188+i*.024,(63,120,125)[i],STEEL)
    # Marble pastry slab, flour bowl and a tea service, clear of both hobs.
    q=room(-14.356,4.272,.937)
    block(q,.682,1.043,.008,137)
    for i in range(-8,9):
        block(q+Y*(i*.059)+Z*.0042,.674,.009,.0009,113,.0002)
    for i in range(-5,6):
        block(q+X*(i*.058)+Z*.0048,.009,1.035,.0009,113,.0002)
    plate(room(-14.342,3.991,.944),.193)
    plate(room(-14.344,4.541,.944),.114)
    cup(room(-14.344,4.541,.954))
    # Separate ingredients on the back ledge.
    for j,m in enumerate((125,64,113)):
        bottle(room(-14.686,3.98+j*.176,.936),.052,.21+.049*j,m,94)
    p=room(-14.371,2.301,.936)
    turned(p,Z,[(0,.073),(.019,.087),(.075,.131),(.138,.157),
                (.143,.151),(.076,.122),(.014,.066)],120,36)
    turned(p,Z,[(.092,.132),(.095,.133)],128,32)
    torus(p+Z*.138,Z,.155,.004,64,32)
    a=room(-14.375,2.31,1.039)
    b=a+X*.125+Z*.194
    pipe(b,b+(b-a)*.46,.012,HONEY,12)
    for j in range(5):
        t=j*pi/5
        u=(Y*cos(t)+Vec((.84,0,-.54))*sin(t))
        bend([b+(a-b)*(1-k/19)*.9+u*.035*sin(k*pi/19) for k in range(20)],u.cross(b-a).normalized(),.0016,CHROME,6)


# Rear bedroom. Both skins, the lining and the outer clapboards have to be
# trimmed by the same reveals, including their collision triangles.
rear_windows=((-11.76,.66,1.765,2.455),(-10.505,1.224,.928,2.795))

def reveal_cut(raw,groups,limits,materials):
    points=[raw]
    count=len(raw)
    added=[]
    output=[]
    for mat,tris in groups:
        if not len(tris) or mat not in materials:
            output.append((mat,tris))
            continue
        tri=raw[tris,:3]
        mask=(tri.max(1)>limits[0]).all(1)&(tri.min(1)<limits[1]).all(1)
        new=[]
        for face in tris[mask]:
            poly=[raw[i] for i in face]
            for axis in (0,1,2):
                for s,bound in ((1,limits[0][axis]),(-1,limits[1][axis])):
                    if len(poly)<3: break
                    inside,outside=[],[]
                    a=poly[-1]
                    da=(float(a[axis])-bound)*s
                    for b in poly:
                        db=(float(b[axis])-bound)*s
                        if (da>0)!=(db>0):
                            p=a.copy()
                            p[:8]=a[:8]+(b[:8]-a[:8])*(da/(da-db))
                            p[axis]=bound
                            p[3:6]/=max(np.linalg.norm(p[3:6]),.00001)
                            inside.append(p)
                            outside.append(p)
                        (inside if db>0 else outside).append(b)
                        a,da=b,db
                    for j in range(2,len(outside)):
                        a,b,c=outside[0],outside[j-1],outside[j]
                        if np.linalg.norm(np.cross(b[:3]-a[:3],c[:3]-a[:3]))<1e-9:continue
                        new.append((count,count+1,count+2))
                        added.extend((a,b,c))
                        count+=3
                    poly=inside
        kept=tris[~mask]
        if new:kept=np.concatenate((kept,np.asarray(new,dtype='<i4')))
        if len(kept):output.append((mat,kept))
    if added:points.append(np.array(added,dtype='<f4'))
    return np.concatenate(points),output


def close_hall_headers(raw,groups):
    # Two walnut surrounds share the x=-1.80 partition. Their cap is at
    # 2.511 m but the original plaster was cut for a 2.81 m opening.
    # Move the bevel with the soffit, preserving UVs and both wall faces.
    raw=raw.copy()
    x,h,d=-raw[:,0],raw[:,1],-raw[:,2]
    plaster=np.zeros(len(raw),bool)
    for mat,tri in groups:
        if mat==143:plaster[tri]=True
    lower=plaster&(abs(x+1.8)<.106)&(abs(h-2.81)<.004)
    for lo,hi in ((.7835,3.2165),(6.9943,12.7137)):
        ends=lower&(d>lo-.004)&(d<hi+.004)
        assert ends.any() and np.ptp(d[ends])>hi-lo-.006
        raw[ends,1]-=.308  # 8 mm engagement in the crown, clear of the opening
    return raw,groups


def rear_reveals(raw,groups,shell):
    if shell:raw,groups=close_hall_headers(raw,groups)
    height=4.32 if shell else 0.
    for cx,w,b,t in rear_windows:
        raw,groups=reveal_cut(raw,groups,
            ((-cx-w/2,height+b,-14.31),(-cx+w/2,height+t,-13.74)),
            {137,143} if shell else {134,129})
    return raw,groups


def bedroom_trim(raw,groups):
    raw=raw.copy()
    output=[]
    # The shade stripes and the opal glass share vertices. Move complete
    # connected islands once, before any per-material filtering.
    x,h,d=(raw[:,:3]*(-1.,1.,-1.)).T
    tri=np.concatenate([idx for m,idx in groups])
    lights=(x<-12.31)&(x>-14.6)&(h>1.765)&(h<2.52)&(d>13.35)&(d<13.791)
    picture=(x<-10.1)&(x>-11.09)&(h>1.671)&(h<2.72)&(d>13.596)&(d<13.796)
    for ids,mid in ((lights,13.44),(picture,10.585)):
        mask=ids[tri]
        assert mask.all(1).any() and not (mask.any(1)&~mask.all(1)).any()
        raw[ids,0],raw[ids,2]=9.566+13.84+raw[ids,2].copy(),-11.429-(raw[ids,0].copy()-mid)
        raw[ids,3],raw[ids,5]=raw[ids,5].copy(),-raw[ids,3].copy()
    for m,idx in groups:
        if m==129:
            idx=idx[~((d[idx].mean(1)>13.32)&(x[idx].mean(1)>-12.25)&(x[idx].mean(1)<-11.2))]
        if len(idx):output.append((m,idx))
    return rear_reveals(raw,output,False)


def rear_joinery():
    f=Wall(-Y,-13.899)
    # Depth relative to the interior face. Return panels go all the way
    # through the exterior boards. Panes share the main shell's glass batch.
    for cx,width,b,t in rear_windows:
        u=-cx
        w=width/2
        v=(t+b)/2
        f.across(u-w,u+w,v,-.102,.012,t-b,132,.0009)
        for s in (-1,1):
            f.jamb(u+s*w,b,t,-.119,.337,.048,121,.005)
            f.across(u-w-.029,u+w+.029,v+s*(t-b)/2,-.119,.337,.056,121,.005)
            if width>1.:
                for q,d,l,m in ((.036,.066,.095,120),(.072,.014,.023,121),(-.305,.052,.128,121)):
                    f.jamb(u+s*(w+.026),b-.055,t+.044,q,d,l,m,.003)
                    f.across(u-w-.078,u+w+.078,v+s*((t-b)/2+.028),q,d,l,m,.004)
        f.across(u-w-.10,u+w+.10,b-.036,.083,.247,.062,120,.009)
        f.across(u-w-.072,u+w+.072,b-.091,.026,.112,.05,121,.007)
        f.across(u-w-.121,u+w+.121,b-.06,-.322,.189,.074,121,.007)
        if width>1.:
            for s in (-1,1):
                f.jamb(u+s*.206,b,t,-.051,.066,.032,121,.004)
            for j in range(1,4):
                f.across(u-w,u+w,b+(t-b)*j/4,-.044,.083,.061 if j==2 else .03,121,.003)
            f.across(u-w-.161,u+w+.161,t+.156,.156,.026,.026,BRASS)
            for s in (-1,1):
                scallop(f,u+s*(w+.11),b-.151,t+.101,-s*.31,63,.078)
        else:
            # Recessed grille behind the existing interior stained timber sash.
            for a in (-1,1):
                f.jamb(u+.107*a,b,t,-.074,.032,.021,121)
                f.across(u-w,u+w,v+.109*a,-.075,.033,.021,121)


def bed_decor():
    # The headboard wall in the green room was bare plaster.
    f=Wall(X,9.567)
    f.across(8.543,13.775,1.681,.004,.019,3.327,134)
    for h,w,d,m in ((.118,.195,.02,WAL),(.218,.031,.042,HONEY),
                    (2.968,.061,.031,OAK),(3.245,.034,.026,IVORY),(3.302,.071,.059,120)):
        f.across(8.543,13.784,h,d,.044,w,m,.004)
    # Turned pull drawer, lower tier and lamp on the street-facing side.
    f=Wall(X,9.673)
    u=10.081
    for side in (-1,1):
        for v in (.067,.487):
            turned(f(u+.292*side,0,v),Z,[(0,.021),(.026,.022),(.039,.016),(.219,.027),(.239,.034)],HONEY,14)
    for h,t,w,d,m in ((.134,.021,.625,.51,IVORY),(.389,.351,.663,.532,121),
                       (.578,.024,.686,.557,120),(.605,.034,.714,.584,IVORY)):
        f.across(u-w*.5,u+w*.5,h,.276,d,t,m,.005)
    for h in (.309,.482):
        edged(f,u,h,.552,.619,.15,.023,120,.011)
        turned(f(u,h,.564),X,[(0,.022),(.008,.024),(.017,.013),(.037,.021),(.048,.007)],BRASS)
    base=f(u,.623,.262)
    turned(base,Z,[(0,.134),(.017,.14),(.033,.114),(.042,.072),(.066,.043),
                   (.107,.021),(.271,.014),(.303,.033),(.385,.017)],BRASS,24)
    turned(base+Z*.343,Z,[(0,.144),(.014,.146),(.272,.114),(.279,.109)],120,30)
    for h,r in ((.351,.146),(.615,.113)):torus(base+Z*h,Z,r,.004,BRASS,30)
    # A pair of bindings on the bedside console.
    for k in range(3):
        p=room(-10.117,12.758,.690+.041*k)
        block(p,.189,.133,.035,112)
        for a in (-1,1):block(p+Z*.019*a,.195,.14,.004,(63,126,64)[k])


def ink(a,b,size,mat):
    offset=(b-a).cross(Z).normalized()*size*.5
    k=len(vertices)
    vertices.extend((a+offset,b+offset,b-offset,a-offset))
    faces.append((k,k+1,k+2,k+3))
    finishes.append(mat)


def writing_book(p,edge=.175):
    # Spine follows the centre fold. The edge and gutter are 2 mm lower.
    block(p+Z*.002,.276,2*edge+.012,.004,64)
    for side in (-1,1):
        for k in range(6):
            u=p+Z*(.0049+.002*k)+Y*(side*(edge*.5+.002))
            block(u,.263-k*.0005,edge+.0004,.002,112 if k%3 else 121,.0006)
        P=p+Z*.016
        def pg(x,y,lift=.00045):
            return P+X*x+Y*y+Z*(lift+.0045*min(abs(y)/.023,1.))
        pts=[(.001,.016),(.011,.019),(.023,.0205),(edge+.003,.0205)]
        for (a,b),(c,d) in zip(pts,pts[1:]):
            k=len(vertices)
            vertices.extend([p+X*x+Y*(y*side)+Z*z for y,z in ((a,b),(c,d)) for x in (-.13,.13)])
            faces.append((k,k+1,k+3,k+2)[::side])
            finishes.append(112)
        if side<0:
            # Geometry exercise, chapter marker, pie chart, ticks and caption.
            ink(pg(.113,-.154),pg(.113,-.041),.009,64)
            ink(pg(.098,-.154),pg(.098,-.032),.0015,117)
            center=pg(.03,-.092)
            for j in range(48):
                def tick(v,r=.041):return center+X*(cos(v*pi/24)*r)+Y*(sin(v*pi/24)*r)
                ink(tick(j),tick(j+1),.0016,99)
                if j in (0,12,28,34):ink(center,tick(j),.0015,64)
                if 12<=j<28:
                    k=len(vertices)
                    vertices.extend([center-Z*.00021,tick(j)-Z*.00021,tick(j+1)-Z*.00021])
                    faces.append((k,k+1,k+2))
                    finishes.append(133)
            for j in range(8):
                x=-.028-j*.0117
                for q in range(18-j%5):
                    y=-.154+q*.0067
                    ink(pg(x,y),pg(x,y+.0046),.0023 if (q+j)%3 else .0045,99 if j!=4 else 126)
        else:
            ink(pg(.106,.026),pg(.106,.158),.0027,126)
            for j in range(14):
                x=.089-.0146*j
                ink(pg(x,.027),pg(x,.157),.0007,133)
                if j<3:
                    for a in range(12+j*2):
                        y=.03+.0065*a
                        ink(pg(x+.004,y,.00072),pg(x+.006,y+.004,.00072),.002,99)
    block(p+X*.003+Z*.015,.309,.005,.002,126,.00045)


def bound_book(p,w,d,t,mat):
    q=p+Z*(t/2)
    block(q,w-.008,d-.012,t-.004,112,.002)
    for side in (-1,1):block(q+Z*side*(t/2-.001),w,d,.0025,mat)
    block(q-X*(w*.5-.003),.009,d,t,mat)
    for side in (-1,1):
        block(q-X*(w*.5+.0014)+side*Y*(d*.5-.026),.002,.005,t,BRASS)
    block(p+Z*(t+.001),.086,.133,.002,94)
    for i in range(5):
        block(p+Z*(t+.002)+X*(.026-i*.013),.004,.096-.018*(i%3),.0012,mat)


def study_details():
    # The eastern end of the large reading table is used by Anri. These
    # measurements are shared with the writing target in AnzuHomeActivities.
    p=room(-.503,3.061,.7923)
    block(p+Z*.003,.471,.775,.006,78)
    for s in (-1,1):
        block(p+Y*s*.379+Z*.0065,.46,.0023,.001,BRASS)
        block(p+X*s*.229+Z*.0065,.0023,.759,.001,BRASS)
    writing_book(p+Z*.006)
    for k in range(3):
        bound_book(room(-.924-.009*k,2.744+.016*k,.792+.039*k),.233,.289,.039,(64,113,63)[k])
    for j in range(2):
        p=room(-.424-.041*j,2.821,.805)
        turned(p-Y*.076,Y,[(0,.001),(.014,.005),(.142,.005),(.146,.004),(.154,.004)],64 if j==0 else 126,12)
        pipe(p+Y*.026,p+Y*.028,.0056,BRASS,12)
    box(-.592,2.814,.807,.031,.061,.016,120,.003)
    box(-.592,2.812,.807,.0319,.039,.017,64,.003)
    # Ruler, ruled pad and a pen stand on the far corner.
    pt=room(-.541,3.369,.808)
    block(pt,.276,.152,.019,112)
    for k in range(16):
        ink(pt+X*(.102-.014*k)-Y*.064+Z*.0101,pt+X*(.102-.014*k)+Y*.065+Z*.0101,.0011,114)
    block(pt+Z*.011+Y*.062,.292,.024,.003,78)
    for j in range(54):
        a=pt+X*(.132-.005*j)+Y*.051+Z*.0127
        ink(a,a+Y*(.013 if j%5==0 else .007),.00065,117)
    pt=room(-.875,3.399,.7925)
    turned(pt,Z,[(0,.051),(.013,.052),(.022,.049),(.123,.049),(.125,.045),(.014,.044)],64,24)
    torus(pt+Z*.122,Z,.048,.003,BRASS,24)
    for t in range(7):
        a=X*cos(t*2.4)+Y*sin(t*2.4)
        b=pt+Z*(.201+t*.003)+a*(.024+.005*t)
        pipe(pt+Z*.021+a*.009,b,.005,(CAST,128,63,126)[t%4],10)
        turned(b,Z,[(0,.005),(.013,.0006)],HONEY,10)
    # Lambrequins, tall gathered curtains and a low two-tier display cabinet.
    f=Wall(Y,.253)
    for x in (-4.03,-1.65,1.65):
        f.across(x-.974,x+.974,2.965,.074,.032,.028,BRASS)
        for s in (-1,1):
            scallop(f,x+s*.929,.408,2.908,-s*.332,126,.101)
    f=Wall(-X,-4.751)
    for a in (-4.961,-3.797):
        edged(f,a,.538,.189,1.137,1.047,.354,OAK,.016)
        for j in (-1,1):
            u=a+.263*j
            edged(f,u,.529,.384,.511,.931,.043,WAL)
            edged(f,u,.529,.409,.451,.861,.018,OAK)
            pipe(f(u-.179*j,.537,.419),f(u-.179*j,.462,.485),.014,BRASS)
        for h,w,m in ((.11,.061,WAL),(.988,.076,OAK),(1.066,.049,WAL)):
            f.across(a-.583,a+.583,h,.217,.469,w,m,.006)
    for j in range(4):
        bound_book(room(-4.52,4.823,1.091+.034*j),.25,.217,.034,(63,117,126,109)[j])


def bureau_details():
    # Low-profile keyboard, real key spacing, monitor trim, mouse and cables.
    p=room(-6.158,12.89,.8101)
    block(p+Z*.009,.428,.142,.018,CAST)
    block(p+Z*.018,.412,.129,.007,70)
    for y in range(6):
        for x in range(20):
            if y==0 and 5<=x<=12:continue
            block(p+X*((9.5-x)*.0201)+Y*((y-2.5)*.0203)+Z*.023,.017,.018,.008,95 if y==5 else 99)
    block(p+X*.010+Z*.023-Y*.051,.155,.018,.008,95)
    q=room(-5.674,13.011,.81)
    block(q+Z*.002,.308,.32,.004,64)
    turned(q+Z*.005,Z,[(0,.038),(.017,.041),(.029,.031),(.037,.013)],STEEL)
    pipe(q+Y*.003+Z*.037,q+Y*.02+Z*.036,.004,99)
    bend([q+Y*.034+Z*.021,q+Y*.132+Z*.004,q+Y*.318+X*.065+Z*.004,
          q+Y*.423+X*.212+Z*.003,q+Y*.431+X*.387+Z*.003],Z,.0028,CAST)
    block(room(-6.164,13.292,1.005),.416,.018,.241,84)
    for i in range(2):
        bound_book(room(-7.251+.026*i,12.98,.8097+i*.035),.238,.29,.035,64 if i==0 else 117)
    for j in range(3):
        u=room(-5.67,12.763,.186+j*.217)
        for s in (-1,1):
            pipe(u+X*.062*s,u+X*.062*s-Y*.032,.006,CHROME)
        pipe(u+X*.064-Y*.032,u-X*.064-Y*.032,.006,CHROME)
    # Reproduce the warm boxed pelmet and drooped brass fringe of BG002.
    f=Wall(-Y,-13.56)
    f.across(3.041,9.496,2.964,.006,.171,.135,WAL,.008)
    for x in (4.132,6.285,8.482):
        a=f(x,2.899,.111)
        pts=[a+X*((i/16.-.5)*2.144)-Z*(.092*sin(i*pi/16)) for i in range(17)]
        bend(pts,Y,.006,BRASS)
        for b in pts:pipe(b,b-Z*.039,.003,BRASS,6)


def parquet_border(x,d,w,l,z,mat):
    # Inset woven diamonds and twin binding lines, each above its own rug.
    p=room(x,d,z)
    for a,b,span,other in ((X,Y,w,l),(Y,X,l,w)):
        n=max(6,int(span/.155))
        for s in (-1,1):
            for off,gauge in ((.048,.006),(.092,.013),(.211,.005)):
                q=p+a*s*(span*.5-off)
                ink(q-b*(other*.5-off),q+b*(other*.5-off),gauge,mat)
            for j in range(n):
                q=p+a*s*(span*.5-.151)+b*(other-.302)*((j+.5)/n-.5)
                k=len(vertices)
                vertices.extend([q+X*.027,q+Y*.031,q-X*.027,q-Y*.031])
                faces.append((k,k+1,k+2,k+3))
                finishes.append(mat)


def framed_panel(f,u,v,d,w,h,mat):
    edged(f,u,v,d,w,h,.018,mat,.011)
    for side in (-1,1):
        f.jamb(u+side*(w*.5-.011),v-h*.5,v+h*.5,d+.015,.015,.019,OAK)
        f.across(u-w*.5,u+w*.5,v+side*(h*.5-.011),d+.015,.015,.019,OAK)


def hearth(f,u,width,y):
    # Delft blue hearth surround, arched rail and raised panel pilasters.
    for k in range(3):
        pts=[]
        for j in range(33):
            a=j/16.-1.
            pts.append(f(u+a*(width+.018*k),y+.229*(1-a*a)+.035*k,.023+.005*k))
        for a,b in zip(pts,pts[1:]):
            bar(a,b,.078 if k!=1 else .089,.039,f.out,BRASS if k==1 else WAL,.006)
    for s in (-1,1):
        a=u+s*(width+.011)
        f.jamb(a,y-.558,y,.005,.115,.113,OAK,.009)
        for t in (-1,0,1):
            pipe(f(a+.03*t,y-.511,.068),f(a+.03*t,y-.065,.068),.006,WAL,8)
        for h,w,d,v in ((y-.561,.158,.107,.038),(y-.05,.151,.112,.031),(y+.035,.195,.149,.057)):
            f.across(a-w*.5,a+w*.5,h,.015,d,v,WAL,.008)


def dining_trim(raw,groups):
    # These two full-height storage runs covered the dining windows.
    # Rescale the complete joinery (including runners), keeping the
    # tall china cabinet against the perpendicular wall untouched.
    raw=raw.copy()
    x,h,d=raw[:,2]-1.8,raw[:,1],17.2-raw[:,0]
    lower=(x>-9.534)&(x<-1.876)&(h<2.44)&(d>13.34)
    mask=lower[np.concatenate([idx for m,idx in groups])]
    assert mask.all(1).any() and not (mask.any(1)&~mask.all(1)).any()
    raw[lower,1]*=.293
    raw[lower,4]/=.293
    raw[lower,3:6]/=np.maximum(1e-6,np.linalg.norm(raw[lower,3:6],axis=1,keepdims=True))
    return raw,groups


def dining_details():
    for mid,width in ((-8.24,2.58),(-3.20,2.562)):
        box(mid,13.551,.716,width+.026,.448,.044,WAL,.007)
        box(mid,13.353,.666,width,.041,.037,OAK)
        for j in range(5):
            p=room(mid+(j-2)*.472,13.346,.492)
            pipe(p,p-Y*.037,.007,BRASS)
            turned(p-Y*.036,-Y,[(0,.012),(.014,.019),(.024,.012)],BRASS,12)
    # Keep the working mirror exposed within the overmantel.
    f=Wall(-X,-9.292)
    hearth(f,-9.98,1.228,3.047)
    for side in (-1,1):
        x=-9.98+side*.683
        for j in range(8):
            for k in (-1,0,1):
                edged(f,x+k*.084,.104+j*.111,.092,.081,.108,.035,
                      (131,64,130,131,63)[(j*7+k+2)%5],.003)
        f.across(x-.127,x+.127,.971,.092,.052,.042,BRASS)
    f.across(-10.843,-9.13,2.043,.097,.327,.056,WAL,.009)
    for q in (-1,1):
        p=f(-9.974+q*.73,2.073,.135)
        turned(p,Z,[(0,.062),(.012,.065),(.022,.046),(.047,.025),(.127,.014),
                    (.159,.041),(.171,.028),(.183,.029)],BRASS)
        turned(p+Z*.183,Z,[(0,.02),(.16,.02),(.164,.018)],120)
    # Hand-crocheted lace on all four edges of the centre cloth.
    p=room(-5.72,10.01,.8783)
    for a,b,span,c,n in ((X,Y,.563,.506,26),(Y,X,.51,.547,28)):
        for s in (-1,1):
            for j in range(n):
                q=p+a*s*span+b*c*((j+.5)/n*2-1)
                torus(q,Z,.022,.0025,137,12,4)
    # Rim gilding on the porcelain, cutlery and small silver spoon bowls.
    for k in range(4):
        x=-4.237-.989*k
        for side in (-1,1):
            q=room(x,10.01+side*.529,.863)
            for u in (-1,1):
                for z in range(2):
                    a=q+X*(.232*u)+Y*(side*.092)
                    b=q+X*(.232*u)+Y*(side*.235)
                    if z==0:bar(a,b,.006,.013,Z,STEEL)
                    elif u==1:
                        for i in range(4):
                            c=a+X*((i-1.5)*.005)
                            pipe(c+Y*(side*.01),c-Y*(side*.063),.0017,CHROME,6)
                    else:bar(a,a-Y*(side*.073),.003,.022,Z,CHROME)
    parquet_border(-5.671,10.009,5.93,4.524,.0246,111)


def mantel_details():
    f=Wall(X,-4.018)
    for s in (-1,1):
        for j in range(7):
            edged(f,11.208+s*.693,.137+j*.117,.006,.159,.113,.035,
                  (120,121,110)[j%3],.003)
        for k in (-1,0,1):
            f.jamb(11.208+s*.865+.035*k,.151,1.074,-.024,.019,.013,WAL)
    for u in range(-6,7):
        edged(f,11.21+.121*u,.959,.004,.117,.129,.038,120,.003)
    # Two family keepsakes on the mantel, alongside the existing dolls.
    for u,w,h in ((10.516,.211,.268),(10.763,.18,.216)):
        a=1.31+h/2.
        framed_panel(f,u,a,-.233,w,h,WAL)
        edged(f,u,a,-.215,w-.049,h-.051,.007,PAPER)
        edged(f,u,a+.006,-.209,w-.067,h-.083,.005,133)
        for k in range(3):
            v=u+(k-1)*.034
            f.jamb(v,a-.054,a-.013+.01*(k%2),-.202,.004,.026,63)
            pipe(f(v,a-.006+.01*(k%2),-.208),f(v,a-.006+.01*(k%2),-.198),.014,128)
    # Curved inset ornament on the footboard of each bed.
    for x in (-.7,1.7):
        f=Wall(Y,10.854)
        for u in range(-12,12):
            def loc(k):
                return f(x+k*.052,.556+.048*cos(k*pi/12),-.017)
            bar(loc(u),loc(u+1),.041,.051,Y,121,.004)


def hall_details():
    # Hall tree under the return of the stair. Attached to BGStairs so the
    # original rotating mirror assembly and the reflected camera stay aligned.
    f=Wall(Y,2.657)
    for s in (-1,1):
        mid=6.70+s*.846
        p=room(mid,2.918,.025)
        block(p+Z*.046,.722,.637,.092,WAL,.007)
        block(p+Z*.117,.676,.553,.048,OAK,.009)
        block(p+Z*.152,.575,.456,.019,BRASS,.008)
        for j in range(6):
            q=p+X*(j-2.5)*.124+Y*.235
            turned(q,Z,[(.096,.021),(.164,.024),(.205,.019),(.581,.014),
                         (.606,.021),(.661,.017),(.704,.024)],OAK,12)
        for h in (.177,.751):
            block(p+Y*.238+Z*h,.719,.066,.057,WAL,.009)
        for j in (-1,1):
            q=p+X*j*.318+Y*.236
            turned(q,Z,[(.09,.044),(.182,.044),(.196,.039),(.672,.033),(.711,.046),
                         (.766,.049),(.781,.033),(.803,.046),(.841,.034),(.849,.018)],OAK)
            torus(q+Z*.785,Z,.035,.004,BRASS,20)
        for j in (-1,0,1):
            u=mid+j*.164
            edge=1.827+.105*int(j==0)
            f.jamb(u,1.016,edge,.001,.071,.037,WAL)
            bend([f(u,edge,.008),f(u,edge-.105,.117),f(u,edge-.088,.174),f(u,edge-.037,.172)],X,.008,BRASS)
            turned(f(u,edge-.044,.172),Z,[(0,.011),(.015,.016),(.028,.01)],BRASS,12)
    # Match the crest to the actual arch and soften the stepped outline.
    f=Wall(Y,2.669)
    for k in range(2):
        for j in range(36):
            def curve(n):
                x=n/18.-1.
                return f(6.70+x*1.144,2.164+.49*(.5+.5*cos(x*pi))+.037*k,-.053)
            bar(curve(j),curve(j+1),.096,.036,Y,OAK if k==0 else WAL,.003)
    # Inlaid key tray on the cabinet, clear of the active mirror.
    p=room(6.698,2.85,.949)
    block(p+Z*.009,.326,.199,.017,BRASS,.006)
    block(p+Z*.018,.295,.166,.006,126,.002)
    torus(p+Z*.023,Z,.033,.003,BRASS,20)
    for s in (-1,1):
        block(p+X*.063+Y*(s*.017)+Z*.026,.082,.012,.004,STEEL)
        block(p+X*.096+Y*(s*.026)+Z*.027,.016,.016,.006,STEEL)
    parquet_border(5.89,5.178,1.797,1.754,.027,137)


def salon_details():
    for x,d,mat in ((-5.624,3.107,63),(3.32,10.91,126)):
        parquet_border(x,d,3.55,3.282,.027,137)
        for s in (-1,1):
            p=room(x+.593*s,d-.077,.579)
            q=p+Y*(.128*s+.16)
            bar(q-X*.092+Z*.004,q+X*.056+Z*.004,.004,.009,Z,CHROME)
            turned(q+X*.062+Z*.003,Z,[(0,.015),(.005,.019),(.007,.012)],STEEL)
        # Coasters and a pair of folded linen napkins.
        block(room(x-.235,d+.244,.582),.198,.147,.008,137)
        for j in range(2):block(room(x-.235,d+.195+j*.011,.587),.198,.005,.0015,mat)


    # The second pendant lights the morning table, clear of both doors.
    p=room(8.43,10.725,.004)
    turned(p,Z,[(0,1.484),(.012,1.484),(.017,1.476)],111,72)
    for r in (1.254,1.269,1.424):
        torus(p+Z*.018,Z,r,.0065,137,80,5)
    turned(p,Z,[(.016,.266),(.039,.29),(.072,.277),(.11,.154),(.179,.088),
                 (.232,.138),(.296,.127),(.317,.087),(.35,.074),
                 (.647,.092),(.704,.154),(.746,.247)],OAK,36)
    for h,r in ((.075,.219),(.298,.111),(.623,.087)):
        torus(p+Z*h,Z,r,.009,BRASS,32)
    turned(p,Z,[(.67,.469),(.744,.486),(.745,.565),(.758,.599),(.779,.599),
                 (.786,.586),(.792,.536)],WAL,52)
    torus(p+Z*.791,Z,.515,.004,78,56)
    q=p+Z*.792
    turned(q,Z,[(0,.292),(.003,.292)],137,48)
    turned(q+Z*.003,Z,[(0,.075),(.019,.082),(.098,.12),(.146,.114),(.203,.049),
                        (.257,.061),(.264,.061),(.264,.052),(.227,.049)],120,32)
    torus(q+Z*.248,Z,.058,.0037,BRASS)
    for j in range(13):
        a=j*2.4
        v=X*cos(a)+Y*sin(a)
        tip=q+Z*(.556-.019*j)+v*(.019*j)
        pipe(q+Z*.198,tip,.0035,63,8)
        bar(tip-v*.066-Z*.086,tip+v*.082-Z*.047,.006,.057,Z,63,.002)
        for k in range(6):
            d=X*cos(k*pi/3+.3)+Y*sin(k*pi/3+.3)
            turned(tip+d*.029,Z,[(0,.011),(.014,.024),(.027,.018),(.03,.009)],(123,120,126)[j%3],8)
        turned(tip+Z*.019,Z,[(0,.017),(.021,.011)],78,10)
    for s in (-1,1):
        t=q+X*s*.081+Y*s*.404
        plate(t,.116)
        cup(t+Z*.009)
        f=Wall(Y*s,10.725*s+1.086)
        u=8.43*s
        padded(f,u,.458,0.,.582,.109,.537,63)
        padded(f,u,.786,.242,.486,.49,.091,63,.061)
        for side in (-1,1):
            a=u+side*.241
            for v in (-1,1):
                turned(f(a,.016,.207*v),Z,[(0,.032),(.037,.023),(.31,.031),(.334,.041),
                       (.376,.036),(.405,.039)],WAL,14)
            f.jamb(a,.348,1.051,.246,.058,.048,OAK,.006)
            for j in range(9):
                b=f(a-side*.039,.581+j*.05,.197)
                pipe(b,b-f.out*.014,.007,BRASS,8)
        for h,d,depth in ((.394,0.,.543),(.994,.256,.102)):
            f.across(u-.289,u+.289,h,d,depth,.061,OAK,.008)
        for j in range(18):
            a,b=j/9.-1.,(j+1)/9.-1.
            bar(f(u+.289*a,1.041-.045*a*a,.251),f(u+.289*b,1.041-.045*b*b,.251),.043,.067,f.out,WAL,.004)
    # Narrow console on the blank stretch between the parlour doors.
    f=Wall(X,1.935)
    u=4.748
    for s in (-1,1):
        for q in (.083,.367):
            turned(f(u+s*.789,.004,q),Z,[(0,.043),(.107,.028),(.612,.042),(.717,.054),(.771,.047)],OAK,16)
        a=u+s*.425
        edged(f,a,.734,.228,.846,.224,.369,WAL,.006)
        edged(f,a,.747,.42,.797,.173,.023,OAK,.005)
        for q in (-1,1):
            pipe(f(a+.24*q,.75,.426),f(a+.24*q,.75,.473),.017,BRASS)
    f.across(u-.892,u+.892,.872,.226,.459,.056,OAK,.008)
    f.across(u-.814,u+.814,.253,.217,.353,.034,WAL,.006)
    framed_panel(f,u,1.925,.014,1.325,.91,117)
    framed_panel(f,u,1.925,.034,1.227,.822,137)
    edged(f,u,1.925,.047,1.093,.702,.01,64)
    # A marquetry quatrefoil above the console.
    t=f(u,1.925,.069)
    pipe(t,t+X*.018,.312,BRASS,48)
    pipe(t+X*.017,t+X*.023,.291,121,48)
    for j in range(4):
        v=Y*sin(j*pi/2)+Z*cos(j*pi/2)
        for s in (-1,1):
            a=t+v*.139+X.cross(v)*.056
            if s<0:a-=X.cross(v)*.112
            pipe(a+X*.021,a+X*.027,.093,BRASS,24)
            pipe(a+X*.026,a+X*.032,.084,63,24)
        bar(t+X*.031,t+X*.031+v*.136,.012,.126,X,63)
    pipe(t+X*.03,t+X*.057,.044,BRASS)
    for s in (-1,1):
        p=f(u+s*.639,.902,.249)
        turned(p,Z,[(0,.112),(.026,.111),(.029,.077),(.068,.042),(.226,.018),
                    (.244,.048),(.306,.029),(.379,.024)],BRASS)
        turned(p+Z*.316,Z,[(0,.162),(.021,.163),(.174,.091),(.186,.092)],121,20)
        for h,r in ((.318,.16),(.497,.091)):
            torus(p+Z*h,Z,r,.004,78,24)
    plate(f(u,.902,.221),.153,63)


def library_trim(raw,old):
    """Preserve the original green upholstery, but detach the reading chair.
    Its new component carries collision and slides when someone takes the seat.
    """
    # The rail and end post came from the full 25.7 m corridor. The
    # plaster on the stair side ends at house x=6.109. Clip only that run.
    raw,old=reveal_cut(raw,old,((-11.1,-.012,-6.70),(-6.075,2.85,-6.55)),{OAK,WAL})
    desk,chair=[],[]
    for mat,idx in old:
        p=raw[idx,:3]*(-1,1,-1)
        tagged=((p>(-.318,-.001,2.758))&(p<(.355,1.171,3.37))).all((1,2))
        if tagged.any():chair.append((mat,idx[tagged]))
        if not tagged.all():desk.append((mat,idx[~tagged]))
    assert {m for m,_ in chair}=={63,67,78,109,117}
    # Move the local origin to centre of the wood feet on the carpet.
    seat_vertices=raw.copy()
    seat_vertices[:,0]-=.051
    seat_vertices[:,2]+=3.064
    seat_vertices[:,1]*=.90
    seat_vertices[:,4]/=.90
    seat_vertices[:,3:6]/=np.maximum(1e-6,np.linalg.norm(seat_vertices[:,3:6],axis=1,keepdims=True))
    reading_seat.append((seat_vertices,chair))
    return raw,desk


def write_reading_seat(save):
    assert len(reading_seat)==1
    save('Furniture',115,*reading_seat.pop())
    library['nodes'][-1]['colliders']=[dict(mesh=len(library['meshes'])-1)]


reading_seat=[]

def room_detail(model):
    procedures = {
        104:bureau_details,
        105:mantel_details,
        107:dining_details,
        108:kitchen_details,
        111:bed_decor,
        115:study_details,
        119:salon_details,
        120:rear_joinery,
        121:hall_details,
        109:bathroom_details,
    }
    if model not in procedures:return
    mark=len(vertices)
    procedures[model]()
    rotate={
        109:lambda x,y,z: (4.-x,14.-y,z),
        105:lambda x,y,z: (y-5.,3.3-x,z),
        107:lambda x,y,z: (17.2-y,x-1.8,z),
        121:lambda x,y,z: (y-5.17,-x-4.39,z),
        120:lambda x,y,z: (x,y,z+4.32),
    }.get(model)
    if rotate:
        for i in range(mark,len(vertices)):
            vertices[i]=Vec(rotate(*vertices[i]))
