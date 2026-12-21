from Grade import *
from random import Random
from functools import cache
import subprocess

@cache
def lettering():
    data=subprocess.check_output(['pwsh.exe','-NoLogo','-NoProfile','-NonInteractive','-File',str(Path(__file__).with_name('PostalType.ps1'))],
        creationflags=subprocess.CREATE_NO_WINDOW)
    result={}
    for label,paths in json.loads(data).items():
        g=Polygon()
        for path in paths:
            if len(path)<3:continue
            p=Polygon(path).buffer(0)
            if p.area>.005:g=g.symmetric_difference(p)
        g=clean(g)
        a,b,c,d=g.bounds
        triangles=sh.get_parts(sh.constrained_delaunay_triangles(g))
        p=sh.get_coordinates(triangles).reshape(-1,4,2)[:,:3]
        result[label]=((p-[(a+c)/2,(b+d)/2])/[c-a,d-b]).tolist()
    return result

def words(m,label,mat,pos,w,h,along=Y):
    front=cross(Z,along)
    for triangle in lettering()[label]:
        m.face(mat,[move(move(pos,along,u*w),Z,v*h) for u,v in triangle],front)

def preserve_beyond(k,data,scene):
    origin=(-17.8625,-285.,-7.92)
    a=scene['nodes'][143]
    assert a['label']=='Ishikawa' and a['mesh']==87
    mesh=scene['meshes'][87]
    raw=(data/mesh['file']).read_bytes()
    count,indices=struct.unpack_from('<ii',raw)
    rows=np.frombuffer(raw,'<f4',count*9,offset=16).reshape(-1,9)
    tri=np.frombuffer(raw,'<i4',indices,offset=16+36*count).reshape(-1,3)
    slots=np.repeat(a['slots'],np.array(mesh['sections'])//3)
    world=rows[:,[2,0,1]]*[-1.,-1.,1.]+origin
    normal=rows[:,[5,3,4]]*[-1.,-1.,1.]
    # Post office, postbox, paving, planters and pavement poles share an imported
    # combined mesh with the apartment blocks and the house behind the coin lot.
    p=world[tri]
    keep=(p[:,:,0].max(1)<-20.45)|(p[:,:,1].min(1)>-275.18)
    keep&=~((p[:,:,0].min(1)<-15.3)&(p[:,:,0].max(1)>-15.89)&(p[:,:,1].max(1)<-252.))
    wall=Mesh('OmaruNeighbours',True)
    for ids,material in zip(tri[keep],slots[keep]):
        n=normal[ids].tolist()
        wall.face(int(material),world[ids].tolist(),n[0],rows[ids,6:8].tolist(),n)
    k.put(wall,range_m=0)
    print('Ishikawa high street retained %d neighbour triangles; replaced %d old faces'%(int(keep.sum()),int((~keep).sum())))

def post_office(t):
    k=t.kit
    for key,src,rgb,r,metal in [
        ('JPWall',65,(1.056,1.014,.923),.79,0.),
        ('JPPlinth',79,(.73,.682,.62),.74,0.),
        ('JPSoffit',73,(.354,.367,.407),.427,.26),
        ('JPTrim',73,(.61,.62,.627),.315,.48),
        ('JPJoint',70,(.166,.151,.132),.74,.16),
        ('JPInk',70,(.014,.017,.019),.48,.19),
        ('JPMail',73,(.631,.018,.019),.298,.285),
        ('JPDeep',73,(.227,.009,.014),.419,.08),
        ('JPAqua',73,(.021,.212,.096),.32,.16),
        ('JPHeavy',73,(.034,.055,.071),.341,.36),
        ('JPReflect',73,(.103,.148,.176),.124,.52),
        ('JPBlock',73,(.254,.328,.332),.193,.342),
        ('JPBright',73,(.52,.602,.596),.141,.31),
        ('JPBlue',73,(.044,.266,.49),.43,.121),
        ('JPFrost',73,(.492,.508,.521),.223,.177),
        ('JPShadow',73,(.168,.191,.219),.253,.24),
        ('JPCard',73,(.895,.876,.786),.72,.045),
        ('JPBlack',70,(.031,.036,.044),.55,.15)]:
        k.palette(key,src,rgb,r,metal)
    wall,trim,metal='JPWall','JPSoffit','JPTrim'
    plinth,red,dark='JPPlinth','JPMail','JPInk'
    black,joint,white='JPBlack','JPJoint','JPCard'
    body=Mesh('IshikawaBranch')
    m=Mesh('IshikawaEntrance')
    plant=Mesh('IshikawaPlant')
    sign=Mesh('IshikawaLetters')
    street=Mesh('OmaruStreet')
    rng=Random(20400)
    x0,x1,y0,y1=-13.236,-5.473,-284.948,-275.52
    xc,yc=(x0+x1)*.5,(y0+y1)*.5
    w,d=x1-x0,y1-y0
    z0=-7.77
    def wallpoint(u,h,offset=0):return (x0-offset,y0+u,z0+h)
    def plate(key,u,h,width,height,proj,depth=.023,mesh=m):
        mesh.box(key,wallpoint(u,h,proj),(depth,width,height))
    def jp(mesh,c,width,height,depth,ink=red,along=Y):
        out=cross(Z,along)
        def stroke(u,v,w,h):
            mesh.box(ink,move(move(c,along,u*width),Z,v*height),(width*w,height*h,depth),axes=(along,Z,out))
        stroke(0,.382,1.,.197)
        stroke(0,.084,1.,.19)
        stroke(0,-.239,.149,.52)
    def label(key,color,u,h,proj,width,height):
        words(sign,key,color,wallpoint(u,h,proj),width,height)
    # Frame of the three-storey corner branch. The uphill and downhill
    # elevations have different reveals, service pipes and window groupings.
    body.box(plinth,(xc,yc,z0-.31),(w+.09,d+.09,.657))
    body.box(wall,(xc+.108,yc,z0+5.04),(w-.216,d,10.085))
    body.box(wall,(x0+.10,yc,z0+6.684),(.2,d,6.714))
    body.box('JPShadow',(xc,yc,z0+10.098),(w+.242,d+.205,.151))
    body.box('JPPlinth',(xc,yc,z0+10.206),(w+.053,d+.04,.121))
    k.block((xc+.079,yc,z0+4.33),(w-.158,d,11.25))
    k.block((x0-.041,yc,z0+1.47),(.27,d,3.148))
    for i in range(9):
        y=y0+(i+.5)*d/9
        body.box(wall,(x0-.016,y,z0+6.988),(.042,d/9-.014,6.09))
    for i in range(8):
        x=x0+(i+.5)*w/8
        body.box(wall,(x,y0-.018,z0+5.03),(w/8-.014,.04,9.983))
    for s in (-1,1):
        x=xc+s*(w*.5-.063)
        y=yc+s*(d*.5-.063)
        body.box(wall,(x,yc,z0+10.431),(.123,d,.49))
        body.box(wall,(xc,y,z0+10.431),(w,.123,.49))
        body.box(trim,(x,yc,z0+10.711),(.19,d+.034,.074))
        body.box(trim,(xc,y,z0+10.711),(w+.064,.19,.074))
        for level_z in (3.393,6.545,9.801):
            body.box(metal,(xc+s*w*.5,yc,z0+level_z),(.11,d+.09,.046))
            body.box(metal,(xc,yc+s*d*.5,z0+level_z),(w+.092,.112,.046))
    def window(start,along,out,L,H,n,mode):
        center=move(start,along,L*.5)
        def box(material,dx,dz,u,v,p,b=.021):
            body.box(material,move(move(move(center,along,dx),out,p),Z,dz),(u,v,b),axes=(along,Z,out))
        box('JPJoint',0,0,L+.159,H+.156,.051,.019)
        box(trim,0,0,L+.102,H+.104,.064,.023)
        for i in range(n):
            dx=(i+.5)*L/n-L*.5
            pane=['JPFrost','JPReflect','JPShadow','JPHeavy','JPBlock'][(i+mode)%5]
            box(pane,dx,0,L/n-.032,H-.025,.09+.018*(i%2),.012)
            if mode+i in (0,2,5):
                for j in range(12):
                    if mode==0 or mode+i==5:box('JPBright',dx,H*(j/12-.445),L/n-.052,.012,.101+.018*(i%2),.007)
                    else:box(trim,dx+L/n*(j/12-.455),0,.012,H-.051,.102+.018*(i%2),.006)
            box(metal,dx+L/n*.5,0,.044,H+.064,.123,.069)
        for s in (-1,1):
            box(metal,s*L*.5,0,.061,H+.098,.122,.066)
            box(metal,0,s*H*.5,L+.094,.063,.134,.084)
        box(trim,0,-.5*H-.048,L+.163,.041,.152,.168)
        box(white,0,.5*H+.053,L+.156,.023,.129,.083)
    for row in range(2):
        z=z0+5.253+row*3.156
        for i,(u,L,n) in enumerate([(1.013,2.196,2),(4.982,3.424,3)]):
            window((x0,y0+u,z),Y,mul(X,-1),L,1.648,n,2*row+i*2)
        for i in range(2):
            window((x0+1.018+i*3.379,y0,z),X,mul(Y,-1),2.188,1.43,2,1+row+2*i)
            window((x1,y0+1.312+i*4.271,z),Y,X,1.761,1.135,2,2+row+i)
            window((x0+1.103+i*3.243,y1,z),X,Y,1.653,1.216,2,4+i+row)
    for i in range(2):
        window((x0+2.012+2.286*i,y0,z0+1.73),X,mul(Y,-1),1.812,1.276,2,3)
    body.box(trim,(x1-1.986,y1-2.271,z0+11.267),(2.559,3.271,2.012))
    body.box(metal,(x1-1.986,y1-2.271,z0+12.306),(2.839,3.47,.09))
    for i in range(2):
        c=(x0+2.014,y0+1.958+i*1.69,z0+10.579)
        body.roundbox(metal,c,(1.708,1.288,.649),.052)
        body.tube(dark,move(c,Z,.317),move(c,Z,.336),.521,32)
        for a in range(8):
            v=axis(22.5*a)
            body.beam(trim,move(move(c,v,-.52),Z,.343),move(move(c,v,.52),Z,.343),.021,.012)
    for x,y in ((x1+.072,y0+.31),(x0+.183,y0-.081),(x1-.401,y1+.076)):
        body.tube(metal,(x,y,z0-.016),(x,y,z0+10.194),.061,12)
        for i in range(7):body.tube(trim,(x,y,z0+i*1.501+.11),(x,y,z0+i*1.501+.185),.071,12)

    # The zinc fascia continues around the corner. Its lower fold projects
    # further over the doors than over the glass blocks.
    plate(trim,4.295,3.763,8.637,1.022,.166,.464,body)
    plate(metal,4.294,4.281,8.674,.032,.174,.502,body)
    plate('JPShadow',4.294,3.24,8.688,.046,.174,.493,body)
    for u in [1.643,3.714,5.802,7.828]:plate('JPShadow',u,3.761,.011,1.006,.401,.008,body)
    plate(trim,1.887,2.812,4.643,.794,.421,1.138,body)
    plate('JPShadow',2.103,2.407,4.236,.045,.472,1.091,body)
    plate(metal,1.911,2.463,4.66,.063,1.003,.029,body)
    plate('JPShadow',1.905,2.951,4.661,.026,.995,.025,body)
    body.box(trim,(x0+.654,y0-.233,z0+3.756),(2.015,.392,1.028))
    body.box(trim,(x0+.603,y0-.236,z0+2.821),(2.517,.401,.832))
    for i in range(3):
        m.tube('JPJoint',wallpoint(.712+i*1.421,2.451,.636),wallpoint(.712+i*1.421,2.391,.636),.092,16)
        m.tube('LEDOpal',wallpoint(.712+i*1.421,2.392,.636),wallpoint(.712+i*1.421,2.375,.636),.078,16)
    jp(sign,wallpoint(1.342,3.757,.442),1.217,.876,.058)
    label('branch',dark,5.068,3.618,.421,4.568,.352)
    plate(wall,6.391,2.927,4.325,.628,.068,.281,body)
    label('post',dark,5.392,2.907,.219,1.722,.223)
    jp(sign,(x0+.612,y0-.461,z0+3.763),.911,.722,.072,along=(-1,0,0))
    # Glazed entry, decals, brushed aluminium tracks, transom and ATM lightbox.
    plate(wall,.662,1.192,1.385,2.401,.029,.423)
    plate(wall,4.348,1.283,.296,2.568,.029,.38)
    plate(wall,8.943,1.636,.965,3.369,.029,.38)
    plate(black,2.887,1.214,2.672,2.436,-.114,.092)
    for j in range(2):
        q=2.27+1.188*j
        plate('JPReflect' if j==0 else 'JPHeavy',q,1.122,1.134,2.204,.016,.064)
        for z,h,c in ((1.21,.125,red),(1.074,.086,white),(.504,.339,'JPShadow'),(1.742,.119,'JPShadow'),(2.006,.057,'JPReflect')):
            plate(c,q,z,1.131,h,.052,.014)
        for edge in (-1,1):plate(metal,q+edge*.59,1.167,.057,2.32,.09,.086)
        plate(metal,q,.095,1.158,.177,.106,.05)
        plate(metal,q,2.283,1.21,.064,.092,.081)
        label('brand',white,q,1.21,.075,.418,.081)
        plate(trim,q+.23*(-1 if j else 1),.894,.154,.119,.101,.021)
        plate(white,q+.23*(-1 if j else 1),.894,.12,.083,.123,.012)
    plate(metal,2.878,2.367,2.667,.188,.084,.194)
    plate(black,2.927,2.361,.381,.063,.184,.043)
    plate(metal,2.873,.013,2.49,.028,.149,.37)
    plate('JPFrost',1.333,1.195,.509,2.349,.131,.235)
    for u,z,a,h,key,col in [(1.333,1.599,.506,.422,'hours','JPAqua'),(1.333,1.322,.466,.131,'service','JPAqua'),(1.333,.536,.344,.895,'jp','JPBlue')]:
        plate(white,u,z,a,h,.258)
        label(key,col,u,z,.28,a*.82,min(h*.74,.141))
    for j in range(9):
        u=1.952+(j%3)*.253
        z=.602+(j//3)*.381
        plate(white,u,z,.209,.281,.079,.007)
        plate(red if j%3 else 'JPBlue',u,z+.099,.198,.061,.084,.008)
        for q in range(4):plate('JPJoint',u,z+.03-q*.037,.16-q*.008,.012,.09,.004)
    for c in [-1,1]:
        plate(metal,1.334+c*.259,1.174,.029,2.398,.206,.131)
        plate(metal,2.882+c*1.297,1.174,.157,2.394,.05,.227)
    m.box(red,(x0+.477,y0-.104,z0+1.18),(.51,.152,1.956))
    jp(sign,(x0+.48,y0-.188,z0+1.855),.308,.238,.02,white,(-1,0,0))
    for i in range(4):m.box(white,(x0+.477,y0-.189,z0+.401+.045*i),(.406,.011,.019))
    # Twenty-one by eleven cast glass units. The recessed centres reflect the sky,
    # and each bevel and mortar joint has a different roughness.
    u0=4.286
    plate(trim,6.371,1.224,4.259,2.359,.016,.154)
    bw,bh=4.172/21,2.204/11
    for j in range(11):
        for i in range(21):
            u=u0+(i+.5)*bw
            h=.128+(j+.5)*bh
            front=wallpoint(u,h,.149)
            c='JPBlock' if rng.random()<.48 else ('JPShadow' if rng.random()<.73 else 'JPReflect')
            def corners(off,a,b):
                return [move(move(move(front,X,off),Y,a*s),Z,b*t)for s,t in [(-1,-1),(1,-1),(1,1),(-1,1)]]
            outer=corners(.052,.48*bw,.48*bh)
            bevel=corners(0,.43*bw,.431*bh)
            core=corners(.018,.36*bw,.36*bh)
            for r in range(4):
                e=(r+1)%4
                m.face('JPBright' if r in (1,2) else 'JPBlock',[outer[r],outer[e],bevel[e],bevel[r]],mul(X,-1))
                m.face('JPBlock' if r in (1,2) else 'JPBright',[bevel[r],bevel[e],core[e],core[r]],mul(X,-1))
            m.face(c,core,mul(X,-1))
    for j in range(3):
        u=4.973+1.395*j
        plate(metal,u,2.491,1.39,.352,.124,.138)
        plate('JPShadow',u,2.485,1.313,.266,.216)
        for a in range(4):plate(trim,u,2.401+a*.062,1.312,.027,.243,.025)
    for i in range(2):
        u=5.52+i*.446
        plate(white,u,1.525,.421,.68,.182,.021)
        plate('JPBlue',u,1.729,.401,.081,.202,.021)
        for q in range(5):plate('JPShadow',u,1.604-.047*q,.326-q*.024,.016,.196,.011)
    plate('JPBlue',5.756,1.984,1.817,.219,.189,.024)
    label('branch',white,5.756,1.986,.214,1.656,.137)
    # Condensers and condensate pipes at the uphill edge.
    for u,h,big in [(7.262,.49,False),(8.419,.552,True),(8.419,1.357,True)]:
        plant.roundbox('JPCard',wallpoint(u,h,.44),(.582,1.076,.768),.038,steps=2)
        p=wallpoint(u-.075,h,.741)
        plant.tube(joint,move(p,X,.017),p,.332,28)
        for q in range(5):
            a=q*tau/5
            v=(0,cos(a),sin(a))
            mid=move(move(p,v,.168),X,-.011)
            plant.box(trim,mid,(.018,.242,.079),axes=(X,v,cross(X,v)))
        for q in range(9):
            a=(q+1)*.0353
            plant.wire(black,[(p[0]-.027,p[1]+a*cos(tau*j/22),p[2]+a*sin(tau*j/22))for j in range(23)],.0065,5)
        for q in range(11):
            plant.box(trim,wallpoint(u+.393,h-.286+q*.057,.741),(.029,.168,.012))
        plant.tube(black,p,move(p,X,-.041),.055,14)
        if h<1.:
            plant.box('JPPlinth',wallpoint(u,h*.5-.184,.441),(.562,.721,h-.309))
            k.block(wallpoint(u,.85 if big else .429,.445),(.595,1.095,1.733 if big else .848))
    for du in [0.,.084]:
        plant.wire(metal,[wallpoint(9.252+du,.13,.598),wallpoint(9.252+du,2.,.598),
                    wallpoint(9.202+du,2.06,.471),wallpoint(9.178+du,2.06,.092),wallpoint(9.178+du,8.42,.092)],.036,9)

    # The postbox is on a single fluted pedestal. Set the face back from
    # the curb to leave clearance for wing endplates turning up the hill.
    def ground(x,y,dz=0.):
        return (x,y,level(x,y)+dz)
    post=ground(-14.934,-281.022)
    street.roundbox(plinth,move(post,Z,.038),(.642,.718,.124),.043)
    street.tube(black,post,move(post,Z,.566),.131,16,.148)
    for z,r in ((.086,.179),(.491,.154),(.546,.193)):
        street.tube('JPHeavy',move(post,Z,z),move(post,Z,z+.048),r,16)
    street.roundbox('JPDeep',move(post,Z,1.036),(.62,1.212,1.024),.058)
    street.roundbox(red,move(post,Z,1.058),(.65,1.251,1.014),.057)
    street.roundbox(red,move(post,Z,1.553),(.689,1.277,.119),.034)
    for j in (-1,1):
        c=add(post,(-.353,.297*j,1.334))
        street.roundbox('JPDeep',c,(.106,.502,.187),.023)
        street.box(black,move(c,X,-.056),(.016,.454,.093))
        street.box(metal,add(c,(-.078,0,.031)),(.047,.428,.035))
        words(sign,'letter' if j<0 else 'other',white,add(c,(.013,0,-.155)),.407,.052)
    jp(sign,add(post,(-.336,0,.987)),.298,.209,.017,white)
    words(sign,'post',white,add(post,(-.346,0,.815)),.493,.082)
    words(sign,'mail',white,add(post,(-.346,0,.69)),.255,.084)
    for dy in [-.633,.633]:
        street.box('JPDeep',add(post,(0,dy,.91)),(.503,.012,.539))
        street.box(red,add(post,(0,dy*1.015,.911)),(.474,.016,.517))
        street.tube(metal,add(post,(-.122,dy,.918)),add(post,(-.122,dy*1.053,.918)),.032,10)
    k.block(move(post,Z,.823),(.663,1.254,1.611))
    for i in range(3):
        p=ground(-15.142,-284.448+.813*i)
        street.tube('JPHeavy',move(p,Z,-.021),move(p,Z,.839),.069,16,.06)
        street.tube('JPBlack',move(p,Z,.795),move(p,Z,.853),.067,16,.058)
        street.tube('JPHeavy',move(p,Z,.848),move(p,Z,.889),.058,16,.021)
        street.tube(red,add(p,(-.063,0,.759)),add(p,(-.072,0,.759)),.029,12)
        street.tube(trim,p,move(p,Z,.026),.102,12)
        k.block(move(p,Z,.418),(.138,.138,.857))
    for i,(x,y) in enumerate([(-15.139,-282.68),(-15.155,-273.4),(-15.179,-256.73),(-13.467,-285.535)]):
        p=ground(x,y,-.068)
        street.tube(plinth,p,move(p,Z,9.862),.128,16,.091)
        street.tube(metal,move(p,Z,.373),move(p,Z,1.491),.131,18,.127)
        for z in [.355,1.52,3.44,4.298,5.483,6.59,7.066,8.48]:
            street.tube(black,move(p,Z,z),move(p,Z,z+.058),.145-.003*z,14)
        if i<3:
            street.box(white,add(p,(-.125,0,1.909)),(.045,.274,1.038))
            street.box('JPAqua',add(p,(-.15,0,1.526)),(.021,.278,.176))
            street.box('JPBlue',add(p,(-.15,0,2.343)),(.023,.278,.103))
        k.block(move(p,Z,2.117),(.252,.252,4.216))
    p=ground(-14.832,-278.856)
    street.tube('JPHeavy',p,move(p,Z,3.995),.069,12,.054)
    for j,(key,turn) in enumerate([('hill',1),('station',-1)]):
        q=add(p,(-.093,turn*.12,3.735-.324*j))
        street.box('JPHeavy',q,(.064,1.562,.279))
        v=move(q,Y,.775*turn)
        street.face('JPHeavy',[add(v,(-.032,0,.139)),add(v,(-.032,.199*turn,0)),add(v,(-.032,0,-.139))],(-1,0,0))
        words(sign,key,white,add(q,(-.041,-turn*.062,.013)),1.112,.142)
        for dy in [-.075,.075]:
            street.beam(white,add(q,(-.046,turn*.615,dy)),add(q,(-.046,turn*.718,0)),.027,.016)
    k.block(move(p,Z,1.68),(.145,.145,3.391))
    p=ground(-14.435,-277.362)
    for s in [-1,1]:
        street.box(metal,add(p,(0,s*.376,1.068)),(.122,.078,2.138))
        street.beam(trim,add(p,(0,s*.469,2.071)),add(p,(0,0,2.251)),.218,.053)
    street.box('JPHeavy',move(p,Z,1.083),(.094,.718,1.96))
    street.box('JPCard',add(p,(-.054,0,1.462)),(.026,.637,.961))
    for i in range(5):
        a=add(p,(-.083,.12*cos(i*1.01),1.126+i*.137))
        b=add(p,(-.083,.12*cos((i+1)*1.01),1.126+(i+1)*.137))
        street.beam('JPBlue',a,b,.018,.019)
    for i in range(13):street.box(metal,add(p,(-.059,0,.214+i*.048)),(.018,.674,.01))
    k.block(move(p,Z,1.082),(.163,.861,2.164))
    for j in range(3):
        p=ground(x0+1.513+j*.658,y0-.365)
        street.roundbox(plinth,move(p,Z,.208),(.534,.473,.422),.027)
        street.box(dark,move(p,Z,.414),(.488,.426,.018))
        t.shrub(move(p,Z,.385),.386+.055*j,53*j,84)
    k.put(body,range_m=348)
    k.put(m,range_m=157)
    k.put(plant,range_m=127)
    k.put(sign,range_m=112,shadow=False)
    k.put(street,range_m=195)

