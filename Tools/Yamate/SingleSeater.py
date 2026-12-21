from Fabricate import *
from Coachwork import steps,grid,line,signed_power as power
from Motorworks import radial,sample
import Livery

def slick(k,kind,index,p,s,front):
    m=Mesh('Roll%d_'%index+kind)
    r=p[2]
    d=(.301 if front else .393)*.5/r
    radial(m,'Tire',p,r,s,[(-d,.674),(-d,.863),(-d+.012,.929),(-d+.044,.982),(-d+.094,.998),(0,1),(d-.094,.998),(d-.044,.982),(d-.012,.929),(d,.863),(d,.674)],64)
    radial(m,'Graphite',p,r,s,[(d-.045,.678),(d+.003,.693),(d+.012,.684),(d+.009,.612),(d-.07,.592),(d-.101,.238)],56)
    radial(m,'Titanium',p,r,s,[(d+.013,.641),(d+.013,.633)],56)
    radial(m,'Ivory',p,r,s,[(d+.002,.788),(d+.002,.794)],72)
    out=(0,s,0)
    radial(m,'Vinyl',p,r,s,[(-d+.012,.637),(-d+.066,.646),(d-.09,.636),(d+.001,.662)],56)
    m.tube('Graphite',move(p,out,(-d+.036)*r),move(p,out,(-d+.048)*r),.653*r,56)
    for i in range(16):
        ray=(sin(tau*i/16),0,cos(tau*i/16))
        a=move(p,out,(-d+.026)*r)
        m.beam('Vinyl',move(a,ray,.143),move(a,ray,.216),.014,.012,up=out)
    hub=move(p,out,(d-.152)*r)
    m.tube('Seal',move(hub,out,-.082),hub,.135,32)
    m.tube('Graphite',hub,move(hub,out,.024),.067,24)
    m.tube('Alloy',move(hub,out,.024),move(hub,out,.043),.032,12)
    m.tube('Corsa' if s>0 else 'Pacific',move(hub,out,.043),move(hub,out,.047),.019,10)
    for j in range(16):
        angle=j*tau/16
        direction=(sin(angle),0,cos(angle))
        m.beam('Vinyl',move(hub,direction,.063),move(hub,direction,.201),.018,.015,up=out)
    Livery.tyre(m,p,s,r,d*r)
    m.export(k)

def loft(m,material,table,order=2.6,n=32):
    xx=sorted(set([x[0]for x in table]+steps(40,table[0][0],table[-1][0])))
    def f(x,t):
        y,w,z,h=sample(table,x)
        return x,y+w*power(cos(t),2/order),z+h*power(sin(t),2/order)
    grid(m,material,f,xx,steps(n,0,tau),lambda x,t:(0,cos(t),sin(t)))
    for j,s in [(0,-1),(-1,1)]:
        m.face(material,[f(xx[j],t)for t in steps(n,0,tau)[:-1]],(s,0,0))
    return f

def wing(m,paint,span,leading,chord,base,sweep,rise,camber,bend):
    def skin(v,u,side):
        q=abs(v)
        y=span*v
        x=leading-chord*u-sweep*(q**1.56)
        z=base+rise*u+camber*sin(u*pi)+bend*(q*q*(2-q*q))
        return x,y,z+side*(.003+.012*max(0,sin(u*pi))**.55*(1.36-.87*u))
    for s in (-1,1):
        grid(m,paint,lambda v,u:skin(v,u,s),steps(54,-1,1),steps(13),(0,0,s))
        grid(m,paint,lambda u,t:skin(s,u,t),steps(13),[-1,1],(0,s,0))
    for u in (0,1):grid(m,paint,lambda v,t:skin(v,u,t),steps(54,-1,1),[-1,1],(1-2*u,0,0))
    return skin

def number(m,base,fwd,right,up,digits,h,mat):
    glyphs={'1':[(.1,.84),(.39,1),(.39,0)],'6':[(.515,.954),(.22,.942),(.051,.759),(.05,.141),(.162,.05),(.425,.05),(.511,.147),(.511,.398),(.399,.504),(.05,.504)],'3':[(.06,.953),(.515,.953),(.183,.55),(.401,.55),(.523,.421),(.492,.192),(.297,.051),(.036,.091)]}
    for i,d in enumerate(digits):
        def pt(x,y):return add(base,add(mul(fwd,(y-.5)*h),mul(right,(x+(i-(len(digits)-1)/2)*.686-.28+.17*(y-.5))*h)))
        pts=[pt(*q)for q in glyphs[d]]
        for a,b in zip(pts,pts[1:]):m.beam(mat,a,b,h*.143,.003,up=up)

def formula(k,kind):
    sf=kind=='SF26'
    red='Corsa'
    blue='Pacific'
    base=red if sf else blue
    cap='Ivory' if sf else 'Modena'
    dark='Graphite'
    m=Mesh('Auto_'+kind)
    helm=Mesh('Helm_'+kind)
    wheels=[]
    for s in [-1,1]:
        for front in [False,True]:
            x=1.48 if front else -1.92
            p=(x,(.79492 if front else .74888)*s,.352 if front else .355)
            slick(k,kind,len(wheels),p,s,front)
            wheels.append(p)
            for j in [-1,1]:
                tip=(x-.008,s*(.653 if front else .567),.322+j*.091)
                for delta in [-1,1]:
                    origin=(x+delta*(.359 if front else .316),s*(.159 if front else .122),.303+j*.117+.046*delta)
                    m.beam(dark,origin,tip,.069,.022)
                m.tube('Titanium',move(tip,Z,-.012),move(tip,Z,.012),.026,10)
            m.tube('Seal',(x,s*.103,.341),p,.024,16)
            m.tube('Vinyl',(x-.125,s*.135,.537),(x+.029,s*.642,.243),.018,12)
            m.tube('Titanium',(x-.079,s*.249,.469),(x-.046,s*.361,.405),.019,12)
            m.tube('Vinyl',move(p,Y,-s*.246),move(p,Y,-s*.114),.142,24)
    loft(m,dark,[(-2.54,0,.102,.23,.089),(-1.92,0,.208,.25,.182),(-1.33,0,.364,.252,.187),(-.47,0,.323,.205,.14),(.53,0,.281,.17,.098),(1.07,0,.183,.24,.093)],3.5)
    forward=[(.312,0,.275,.397,.199),(.603,0,.239,.418,.165),(.925,0,.173,.435,.126),
             (1.53,0,.137,.405,.113),(2.01,0,.113,.328,.091),(2.454,0,.092,.213,.069),
             (2.581,0,.071,.18,.052),(2.633,0,.038,.178,.031)]
    if sf:
        forward[3:]=[(1.46,0,.127,.422,.104),(1.746,0,.113,.399,.084),
                     (2.095,0,.099,.328,.079),(2.403,0,.086,.242,.071),
                     (2.532,0,.081,.205,.051),(2.58,0,.041,.183,.032)]
    spine=loft(m,base,forward,3.24)
    if not sf:
        loft(m,cap,[(1.799,0,.115,.379,.096),(2.018,0,.117,.327,.103),(2.458,0,.096,.216,.074),(2.585,0,.082,.183,.053),(2.643,0,.038,.181,.033)],3.12)
    else:
        loft(m,cap,[(.332,0,.204,.579,.028),(.54,0,.195,.581,.023),(.815,0,.167,.563,.007)],3.8)
    Livery.upper(m,sf,spine)
    m.tube('Vinyl',(1.086,0,.534),(1.112,0,.679),.004,8)
    m.tube('Vinyl',(1.112,0,.679),(1.115,0,.827),.0019,6)
    m.roundbox('Seal',(-.037,0,.133),(.846,.478,.093),.036)
    m.beam('Vinyl',(-.156,0,.169),(-.293,0,.582),.376,.064)
    for s in [-1,1]:
        m.beam('Modena' if sf else 'Corsa',(-.091,s*.119,.193),(-.259,s*.132,.559),.042,.022)
        def rail(x,y):
            wide=.183+.03*ease(.183,.425,x)+.022*ease(-.21,-.396,x)
            z=.615-.026*cos(x*4.72)
            return x,s*lin(wide,.392,y),z-.077*y**2+.012*sin(y*pi)
        grid(m,'Ivory' if sf else blue,rail,steps(39,-.453,.452),steps(12),Z)
        grid(m,'Seal',lambda x,q:at(rail(x,0),lin(.176,rail(x,0)[2],q)),steps(25,-.453,.413),[0,1],(0,-s,0))
        grid(m,base,lambda x,t:at(rail(x,1),lin(.153,rail(x,1)[2],t)),steps(27,-.452,.433),[0,1],(0,s,0))
        line(m,base,lambda t:move(rail(lin(-.395,.436,t),.834),Z,.001),.006,36)
        def tub(t):
            return .373*cos(pi*.5*t)-.225*sin(pi*.5*t)**4,s*.303*sin(pi*.5*t)**.853,.826-.031*sin(pi*t)-.202*t**5
        line(m,'Graphite',tub,.028,42,14)
        line(m,'Vinyl',lambda u:move(tub(u*.796),Z,.031),.006,26)
        m.tube(dark,(-.277,s*.308,.591),tub(1),.035,16)
        m.beam(base,(.328,s*.229,.612),(.355,s*.615,.625),.037,.024)
        m.beam(base,(.343,s*.58,.586),(.348,s*.59,.704),.019,.026)
        m.roundbox(base,(.332,s*.577,.689),(.093,.185,.063),.024,yaw=-s*16)
        m.roundbox('Wind',(.296,s*.59,.689),(.017,.157,.048),.008,yaw=-s*16)
        m.beam('Graphite',(.349,s*.681,.591),(.139,s*.595,.491),.016,.012)
    m.tube('Graphite',(.456,0,.583),(.373,0,.826),.014,16,r2=.019)
    m.roundbox(dark,(.361,0,.819),(.066,.102,.056),.023)
    for s in [-1,1]:
        def side(x,c,w,z,h):return x,s*c,w,z,h
        if sf:
            pod=[side(-1.676,.213,.064,.328,.065),side(-1.272,.321,.161,.331,.166),side(-.91,.406,.236,.344,.19),side(-.475,.479,.251,.386,.211),side(-.043,.485,.25,.431,.186),side(.284,.466,.245,.481,.141),side(.478,.43,.214,.522,.094)]
        else:
            pod=[side(-1.688,.21,.049,.28,.055),side(-1.188,.308,.159,.267,.153),side(-.866,.401,.248,.301,.169),side(-.298,.489,.268,.364,.193),side(.103,.499,.242,.44,.155),side(.394,.489,.209,.518,.109),side(.545,.449,.206,.529,.081)]
        surface=loft(m,base,pod,2.78 if sf else 3.41)
        Livery.pods(m,s,sf,surface)
        x,y,w,z,h=pod[-1]
        loft(m,'Intake',[(x-.014,y,w*.941,z-.008,h*.841),(x+.009,y,w*.922,z-.01,h*.872)],3.66)
        line(m,base,lambda u:(x+.012,y+w*.956*power(cos(tau*u),.58),z-.009+h*.923*power(sin(tau*u),.58)),.012,46,8,True)
        if not sf:
            for i in range(4):
                zz=.165+.065*i
                m.beam('Graphite',(.372,s*.674,zz),(.658,s*.696,zz+.028),.065,.022)
        for i in range(11 if sf else 8):
            xx=-.89+i*(.032 if sf else .047)
            a=pi*.5+s*.542
            line(m,dark,lambda u:move(surface(xx+.021*u,a+s*.59*u),Z,.003),.005,6,5)
        def floor(t,u):
            return lin(-1.563,.842,t),s*lin(.14,.653+.177*ease(.51,1,t),u),.049+.031*u**5+.067*(1-t)**6
        for z,d in [(0,1),(-.018,-1)]:
            grid(m,dark,lambda t,u:move(floor(t,u),Z,z),steps(28),steps(12),(0,0,d))
        line(m,'Graphite',lambda t:floor(t,1),.018,31)
        m.beam('Graphite',(.814,s*.832,.063),(.806,s*.827,.346),.025,.133,up=Y)
        m.beam('Graphite',(.81,s*.827,.074),(.55,s*.488,.218),.126,.025)
        for i in range(3):
            y=s*(.111+.129*i)
            m.beam(dark,(-1.664,y,.071),(-2.389,y,.165),.013,.144)
    loft(m,base,[(-2.166,0,.143,.452,.074),(-1.643,0,.295,.462,.118),(-1.215,0,.313,.471,.173),(-.676,0,.366,.449,.238),(-.364,0,.337,.451,.218),(-.25,0,.209,.43,.176)],2.47)
    engine=loft(m,base,[(-1.956,0,.066,.576,.098),(-1.629,0,.104,.607,.138),(-1.253,0,.158,.659,.161),(-.747,0,.192,.721,.21),(-.418,0,.159,.764,.228),(-.319,0,.122,.775,.183)],2.23)
    trim=cap if sf else blue
    cover=engine
    if sf:cover=loft(m,trim,[(-1.195,0,.098,.73,.116),(-.939,0,.173,.712,.185),(-.655,0,.221,.726,.221),(-.421,0,.176,.769,.228),(-.313,0,.126,.781,.191)],2.38)
    for s in (-1,1):
        Livery.cowling(m,s,sf,cover)
        fin=[(-1.811,s*.01,.639),(-1.777,s*.012,.816),(-.574,s*.011,1.017),(-.487,s*.012,.701)]
        m.face(base,fin,(0,s,0))
        m.face(trim,[(-1.151,s*.014,.805),(-1.126,s*.014,.924),(-.53,s*.014,1.017),(-.516,s*.014,.797)],(0,s,0))
        number(m,(-1.588,s*.071,.762),Z,mul(X,s),(0,s,0),'16' if sf else '3',.123,'Ivory')
        for i in range(7):
            x=-1.119+i*.046
            m.box('Graphite',(x,s*.052,.92+(x+1.108)*.169),(.021,.034,.012))
    loft(m,'Graphite' if sf else cap,[(-.584,0,.123,.887,.111),(-.425,0,.142,.886,.123),(-.307,0,.121,.888,.103)],2.04)
    loft(m,'Intake',[(-.309,0,.107,.893,.084),(-.294,0,.105,.893,.082)],2.23)
    m.tube(dark,(-.458,0,.986),(-.458,0,1.057),.018,16)
    m.roundbox(dark,(-.458,0,1.06),(.075,.267,.035),.016)
    for j in range(3):
        front_flap=wing(m,'GPBlue' if sf and j==2 else dark,.716,2.675-j*.189,.23-j*.018,.075+j*.046,.211-j*.043,.042,.013,.069+j*.038)
        rear=wing(m,('GPBlue' if sf else blue) if j==2 else dark,.553,-2.057-j*.175,.217-j*.022,.816+j*.057,.014,.068,-.011,.054-j*.021)
    for s in [-1,1]:
        for j in range(2):
            m.beam(dark,(2.647-.369*j,s*.08,.071+j*.096),(2.498-.346*j,s*.08,.184+j*.104),.023,.051)
        grid(m,dark,lambda u,v:(2.467-.515*u,s*(.698+.016*u),.09+v*(.102+.187*u)),steps(12),[0,1],(0,s,0))
        grid(m,dark,lambda u,v:(2.459-.569*u,s*(.69+.222*v),.117+.075*v*v+.034*sin(u*pi)),steps(14),steps(12),Z)
        line(m,dark,lambda u:(2.451-u*.514,s*.91,.19+.034*sin(u*pi)),.014,14)
        m.beam(dark,(-2.144,s*.106,.425),(-2.332,s*(.106 if sf else .071),.861),.019,.053,up=Y)
        def plate(u,v):
            return -2.068-.508*u+.139*(1-v),s*(.342+.214*ease(0,.795,v)),.365+.643*v-.078*(1-u)**5*v
        for q in (-1,1):
            grid(m,dark,lambda u,v:move(plate(u,v),Y,q*.008),steps(12),steps(18),(0,q,0))
        line(m,'LEDRear',lambda t:plate(1,.784+.209*t),.009,9)
        m.beam('Titanium',(-2.125,s*.391,.322),(-2.134,s*.411,.568),.023,.027)
    Livery.front(m,sf,front_flap)
    Livery.rear(m,sf,rear)
    m.tube('Titanium',(-2.126,0,.49),(-2.458,0,.493),.056,36)
    m.tube('Intake',(-2.459,0,.493),(-2.46,0,.493),.052,36)
    m.roundbox(dark,(-2.446,0,.277),(.465,.119,.155),.029)
    line(m,'LEDRear',lambda t:(-2.682,.032*cos(t*tau),.277+.047*sin(t*tau)),.009,28,7,True)
    c=(.189,0,.504)
    m.tube('Seal',move(c,X,.02),move(c,X,.183),.032,16)
    helm.roundbox(dark,c,(.046,.232,.129),.022)
    helm.roundbox('Wind',move(c,X,-.025),(.011,.117,.07),.005)
    for s in [-1,1]:
        line(helm,'Vinyl',lambda u:add(c,(-.006,s*(.102+.034*sin(pi*u)),.079-.159*u)),.021,18,12)
        for i in range(5):
            p=add(c,(-.026,s*(.072+.023*(i%2)),.046-.018*i))
            helm.tube(['Corsa','Modena','Celeste','Pacific','Alloy'][i],p,move(p,X,-.007),.0068,12)
        helm.beam('Titanium',add(c,(.036,.113*s,.056)),add(c,(.045,.117*s,-.058)),.017,.012)
    for i in range(13):
        helm.box('LEDIce' if i<7 else 'LEDRear',add(c,(-.026,(i-6)*.009,.052)),(.007,.005,.005))
    for j in [-1,0,1]:
        p=add(c,(-.028,j*.047,-.049))
        helm.tube(['Modena','Corsa','Celeste'][j+1],p,move(p,X,-.017),.013,16)
    from Diffuser import kit as aero
    aero(m,sf,base)
    # Left-foot brake and throttle inside the nose box.
    for side in (-1,1):
        p=(.787,side*.065,.256)
        m.roundbox('Graphite',p,(.032,.07,.148),.009)
        for row in (-.04,-.02,0,.02,.04):m.box('Titanium',add(p,(-.019,0,row)),(.006,.059,.007))
    m.export(k)
    helm.export(k)
    k.motors[kind]=dict(size=[5.365,1.9,1.078],seat=(-.076,0,.197),accelerator=(.765,.065,.256),helm=c,rim=.133,tilt=0,wheels=wheels,hinge=O,style='formula')
