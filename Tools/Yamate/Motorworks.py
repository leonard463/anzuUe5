from Fabricate import *
from Coachwork import End, grid, line, steps

# X is the forward direction. Length, width, roof, wheelbase, axle offset, tyre radius,
# belt knots, greenhouse knots, window dividers, model plate.
templates={
 'Hybrid':(4.60,1.78,1.43,2.75,.006,.341,
   (.912,.932,.99,.982,.936,.891,.865,.781,.68),
   [(-.94,.01,.89),(-.72,.34,.85),(-.49,.72,.80),(-.25,.96,.79),(-.06,1,.797),(.1,.94,.815),(.26,.76,.841),(.44,.43,.885),(.669,0,.92)],
   (-.58,-.096,.391),'5263'),
 'Grand':(4.995,1.85,1.935,3.,-.055,.355,
   (1.037,1.105,1.10,1.061,1.03,1.029,1.087,1.061,.989),
   [(-.952,.025,.933),(-.94,.49,.905),(-.905,.892,.868),(-.82,.977,.873),(-.52,.996,.885),(-.05,1,.894),(.25,.983,.89),(.36,.932,.883),(.52,.633,.887),(.7,0,.962)],
   (-.56,-.098,.416),'1685'),
 'Touring':(4.755,1.82,1.435,2.865,.086,.333,
   (.822,.922,.924,.907,.899,.874,.833,.797,.727),
   [(-.79,0,.881),(-.557,.588,.801),(-.37,.896,.789),(-.258,.972,.806),(-.103,1.,.812),(.09,.972,.83),(.196,.866,.855),(.299,.605,.883),(.515,0,.936)],
   (-.56,-.065,.274),'9180'),
 'Kei':(3.395,1.475,1.79,2.52,.016,.283,
   (.932,.968,.996,1.004,.998,.981,.992,.98,.913),
   [(-.955,.01,.956),(-.952,.48,.944),(-.941,.895,.902),(-.84,.986,.866),(-.52,.998,.876),(-.1,1,.88),(.29,.98,.87),(.42,.924,.885),(.522,.693,.91),(.688,0,.959)],
   (-.615,-.09,.472),'3756')
}
finishes={'Pearl':(.73,.725,.657),'Cloud':(.36,.402,.426),'Quartz':(.152,.172,.206),'Carbon':(.018,.024,.034),'Aegean':(.028,.081,.118),'Port':(.224,.026,.028),'Pewter':(.29,.254,.197),'Cypress':(.064,.127,.106)}
def sample(keys,u):
    for j in range(1,len(keys)):
        if u>keys[j][0] and j<len(keys)-1:continue
        a,b=keys[j-1:j+1]
        p=keys[max(0,j-2)]
        q=keys[min(len(keys)-1,j+1)]
        t=sat((u-a[0])/(b[0]-a[0]))
        values=[]
        for i in range(1,len(b)):
            da=(b[i]-p[i])/(b[0]-p[0])*(b[0]-a[0])
            db=(q[i]-a[i])/(q[0]-a[0])*(b[0]-a[0])
            values.append(lin(a[i],b[i],t*t*(3-2*t))+t*(1-t)*((1-t)*da-t*db))
        return values

def radial(m,mat,c,rad,side,profile,n=36):
    rings=[]
    for y,r in profile:
        rings.append([(c[0]+rad*r*cos(i*tau/n),c[1]+side*y*rad,c[2]+rad*r*sin(i*tau/n)) for i in range(n)])
    for (y0,r0),(y1,r1),a,b in zip(profile,profile[1:],rings,rings[1:]):
        norm=[unit(((y1-y0)*cos(i*tau/n),side*(r0-r1),(y1-y0)*sin(i*tau/n)))for i in range(n)]
        m.stitch(mat,a,b,norm,True,True)

def wheel(m,p,s,r,kind):
    y=(0,s,0)
    radial(m,'Tire',p,r,s,[(-.62,.66),(-.6,.88),(-.57,.97),(-.48,.999),(-.41,1),(-.395,.99),(-.385,1),(-.145,1),(-.13,.988),(-.12,1),(-.064,1),(.001,.965),(.031,.88),(.038,.785),(.016,.773),(.021,.702),(-.012,.66)])
    radial(m,'Alloy',p,r,s,[(-.014,.672),(.016,.691),(.036,.695),(.042,.654),(.012,.63),(-.16,.62)])
    m.tube('Disk',move(p,y,-.142*r),move(p,y,-.104*r),.538*r,30)
    m.tube('Vinyl',move(p,y,-.098*r),move(p,y,-.08*r),.326*r,22)
    m.roundbox(99,add(p,(r*.394,-.083*r*s,.027)),(.054,.037,.141),.009,steps=2)
    spokes={'Hybrid':5,'Grand':10,'Touring':5,'Kei':6}[kind]
    for j in range(spokes):
        t=j*tau/spokes+.16
        for d in (-1,1) if kind!='Grand' else [0]:
            a=(cos(t),0,sin(t))
            b=(cos(t+.072+d*.17),0,sin(t+.072+d*.17))
            start=move(move(p,y,.027*r),a,.126*r)
            end=move(move(p,y,.004*r),b,.669*r)
            m.beam('Alloy' if d!=-1 or kind=='Touring' else 99,start,end,r*(.098 if kind=='Touring' else .124),.023,up=y)
    m.tube('Alloy',p,move(p,y,r*.09),r*.208,20)
    m.tube(70,move(p,y,r*.09),move(p,y,r*.10),r*.102,16)
    for j in range(5):
        a=add(move(p,y,r*.085),(.148*r*cos(j*tau/5),0,.148*r*sin(j*tau/5)))
        m.tube(118,a,move(a,y,.0046),.009,6)

def number(m,x,z,sgn,digits,yellow):
    m.roundbox('Vinyl',(x,0,z),(.028,.366,.198),.012,steps=2)
    m.roundbox('YellowPlate' if yellow else 73,(x+.016*sgn,0,z),(.012,.33,.165),.006,steps=2)
    for j,d in enumerate(digits):
        cy=(j-1.5)*.061+(-.018 if j<2 else .018)
        for seg in ['012456','25','02346','02356','1235','01356','013456','025','0123456','012356'][int(d)]:
            o=int(seg)
            dy,dz=[(0,.033),(-.019,.017),(.019,.017),(0,0),(-.019,-.017),(.019,-.017),(0,-.033)][o]
            m.box('Ink',(x+.023*sgn,-(cy+dy)*sgn,z+dz-.016),(.004,.039 if dy==0 else .007,.006 if dy==0 else .033))
    m.box('Ink',(x+.023*sgn,0,z-.015),(.004,.029,.006))
    for j in (-1,1):
        a=(x+.023*sgn,j*.109,z+.056)
        m.tube(95,a,move(a,X,sgn*.005),.008,8)
    for j in range(5):
        m.box('Ink',(x+.023*sgn,(j-2)*.025,z+.05),(.004,.015,.012 if j<2 else .008))

def shell(kind):
    length,width,h,wb,ofs,r,knots,cabin,div,reg=templates[kind]
    l,w=length*.5,width*.5
    tall=kind in ['Kei','Grand']
    exec_car=kind=='Touring'
    keys=[(u,v) for u,v in zip((-1,-.94,-.78,-.51,-.08,.25,.56,.86,1),knots)]
    m=Mesh('Auto_'+kind)
    glass=Mesh('Glass_'+kind)
    body='Pearl'
    def belt(x):return sample(keys,x/l)[0]
    axles=[ofs+wb*.5*i for i in (-1,1)]
    R=r+.036
    def wide(x):
        d=min(abs(x-a) for a in axles)
        return w*(.971+.029*exp(-1.85*d*d)+.007*sin((x+1.2)*1.553))
    def section(t):
        return .939+.058*sin(t*pi*.907)**.63+.011*exp(-((t-.756)/.052)**2)-.021*t**7
    rear,nose=[End(m,kind,s,length,a,R,wide,belt,body,section) for s,a in zip((-1,1),axles)]
    def lip(x):
        d=min(abs(x-c) for c in axles)
        if d<R+.000001:return r+sqrt(max(0.,R*R-d*d))
        if x>axles[1]:return nose.skirt
        if x<axles[0]:return rear.skirt
        return .158
    def fender(x,s,t):
        j=lip(x)
        z=lin(j,belt(x),t)
        bulge=exp(-((z-belt(x)+.108)/.042)**2)*.007
        f=sat((nose.join-x)*7)*sat((x-rear.join)*7)
        return x,s*(wide(x)*section(t)+bulge*f),z
    ends=[rear.join,nose.join]
    limits=steps(67,*ends)
    for c in axles:
        limits.extend(c+cos(pi*i/36)*R for i in range(37))
        limits.extend((c-R-.006,c+R+.006))
    xx=sorted({round(x,8) for x in limits})
    for s in (-1,1):
        out=(0,s,0)
        grid(m,body,lambda x,t:fender(x,s,t),xx,nose.heights,out)
        for x,b in zip(xx,xx[1:]):
            a0,a1=fender(x,s,0),fender(b,s,0)
            m.face('Vinyl',[a0,a1,move(a1,out,-.29),move(a0,out,-.29)],(0,0,-1))
        for c in axles:
            p=(c,s*(wide(c)-.058),r)
            wheel(m,p,s,r,kind)
            def rim(t,extra,dep):
                x=c+(R+extra)*cos(t)
                z=r+(R+extra)*sin(t)
                return x,s*(wide(x)*(.949+.018*sin(t))+dep),z
            for i in range(36):
                a,b=pi*i/36,pi*(i+1)/36
                m.face('Seal',[rim(a,0,-.016),rim(b,0,-.016),rim(b,.019,.016),rim(a,.019,.016)],out)
                m.face(body if kind!='Hybrid' else 'Graphite',[rim(a,.019,.016),rim(b,.019,.016),rim(b,.041,.012),rim(a,.041,.012)],out)
            m.tube('Intake',move(p,out,-.242),move(p,out,-.208),r+.032,32)
        m.roundbox('Vinyl',(ofs,s*(w-.092),.168),(wb-2*R-.012,.098,.091),.025,steps=3)
        m.beam('Alloy' if tall or exec_car else body,(axles[0]+R+.013,s*(w-.033),.191),(axles[1]-R-.013,s*(w-.033),.191),.018,.029)
    m.roundbox('Intake',(0,0,.208),(length-.5,width-.46,.134),.067,steps=2)
    def edge(u):
        sh,ww=sample(cabin,u)
        b=belt(u*l)
        return b+(h-.053-b)*sat(sh),w*ww
    def top(u,q):
        z,v=edge(u)
        return u*l,q*v,z+.053*(1-q*q)
    def window(u,t,s):
        z,v=edge(u)
        return u*l,s*(lin(wide(u*l)*section(1),v,t)+.015*sin(pi*t)),lin(belt(u*l),z,t)
    A=max(cabin[0][0],rear.join/l+.022)
    B=cabin[-1][0]
    cut=next(i for i,q in enumerate(cabin) if q[0]>-.558)
    x_base=cabin[cut][0]
    scale=(x_base-A)/(x_base-cabin[0][0])
    cabin=[(x_base+(u-x_base)*scale,z,x) if u<x_base else (u,z,x) for u,z,x in cabin]
    cabin[0]=(A,0,wide(A*l)*section(1)/w)
    cabin[-1]=(B,0,wide(B*l)*section(1)/w)
    for end,edge_u in [(nose,B),(rear,A)]:
        end.fascia(number,reg)
        def bonnet(t,q):
            base=top(edge_u,q)
            final=end.cap(q,1.)
            x,y,z=blend(base,final,t)
            center=lin(base[2],final[2],t**(1.58 if end.e>0 else 1.16))
            dz=.026*exp(-((abs(q)-(.69-.1*t))/.058)**2)-.019*exp(-((abs(q)-.54)/.116)**2)
            lift=(dz if end.e==1 else .014)*sin(t*pi)
            outer=abs(q)**8
            z=lin(center,belt(x),outer)+lift
            z+=outer*t*(final[2]-belt(final[0]))+outer*(1-t)*(base[2]-belt(base[0]))
            width=wide(x)*section(1)
            off=lin(base[1]-wide(base[0])*section(1)*q,0,t)
            return x,width*q+(final[1]-wide(final[0])*section(1)*q)*t+off,z
        grid(m,body,bonnet,steps(25),end.q,Z)
        if end.e>0 or exec_car:
            for s in (-1,1):
                line(m,'Seal',lambda t:move(bonnet(t,s*lin(.815,.694,t)),Z,.002),.0027,26,5)
            line(m,'Seal',lambda t:move(bonnet(.942-.029*sin(t*pi),lin(-.691,.691,t)),Z,.002),.0027,24,5)
    # Paint wraps into the window gaskets. The glass has its own non-Nanite draw pass.
    marks=[A,(-.882 if tall else (-.342 if exec_car else -.374)),.334 if tall else .134,B]
    for i,(a,b) in enumerate(zip(marks,marks[1:])):
        mat=['PrivacyGlass',body,'LightGlass'][i]
        wind=i!=1
        grid(glass if wind else m,mat,top,steps(24,a,b),steps(18,-1,1),Z)
        if not wind:
            # Continuous headlining, side returns and overhead console through the glass.
            grid(m,'Upholstery',lambda u,q:move(top(u,q),Z,-.028),steps(14,a,b),steps(10,-1,1),(0,0,-1))
            for seat in [-1,1]:
                line(m,'Vinyl',lambda t:move(top(lin(a,b,t),seat*.98),Z,-.022),.019,14,6)
                sunvisor=move(top(b-.041,seat*.49),Z,-.064)
                m.roundbox('Upholstery',sunvisor,(.134,.359,.023),.009,steps=2)
            m.roundbox('Vinyl',move(top(b-.054,0.),Z,-.063),(.106,.179,.048),.013)
            m.roundbox('Lens',move(top(b-.054,0.),Z,-.091),(.083,.094,.012),.004)
        if wind:
            for u in (a,b):
                line(m,'Seal',lambda t:top(u,2*t-1),.016,24)
        for s in (-1,1):
            def roof_edge(t):return top(lin(a,b,t),s)
            radius=.035 if i==2 else .028
            line(m,body if i!=0 or not tall else 'Graphite',roof_edge,radius,22,10)
            line(m,'Seal',lambda t:top(lin(a,b,t),s*.948),.008,22)
    for s in (-1,1):
        stripe=[A,*div,B]
        for k,(a,b) in enumerate(zip(stripe,stripe[1:])):
            mat=body if k==0 and not tall else ('PrivacyGlass' if k<=1 else 'LightGlass')
            grid(m if mat==body else glass,mat,lambda u,t:window(u,t,s),steps(16,a,b),steps(6),(0,s,0))
            line(m,'Alloy' if exec_car or tall else 'Vinyl',lambda u:window(lin(a,b,u),0,s),.012,19)
            if k>0 or tall:
                line(m,'Seal',lambda u:window(lin(a,b,u),1,s),.016,19)
            if not k and tall:
                u=A+.038
                m.beam('Ruby',window(u,.01,s),window(u,.81,s),.086,.065)
        for u in div:
            m.beam('Seal' if u!=div[0] or tall else body,window(u,0,s),window(u,.994,s),.091,.055,up=(0,s,0))
        for u,k in zip([div[0]+.018,div[1],div[-1]],range(3)):
            def door(t):
                x=l*(u+(.061 if k==0 else -.012)*(1-t))
                return move(fender(x,s,t),(0,s,0),.002)
            line(m,'Seal',door,.0032,28,5)
            if k<2:
                x=l*(u+.136) if not tall or k else l*div[1]-.188
                f=move(fender(x,s,.825),(0,s,0),.006)
                m.roundbox('Alloy' if tall else body,f,(.177,.044,.033),.016)
                m.beam('Seal',add(f,(-.054,0,-.016)),add(f,(.062,0,-.016)),.01)
        p=window(div[-1]-.037,.124,s)
        q=add(p,(.023,s*.173,.072))
        m.beam('Vinyl',p,q,.063,.053)
        m.roundbox('Seal',q,(.151,.212,.111),.053,steps=4)
        m.roundbox(body,add(q,(.006,0,.024)),(.147,.21,.081),.048,steps=4)
        m.roundbox('Wind',add(q,(-.066,.008*s,0)),(.026,.17,.076),.013)
        m.box('Lens',add(q,(.051,.066*s,-.017)),(.027,.047,.013))
        if tall:
            line(m,'Alloy',lambda t:move(top(-.83+t*1.121,s*.793),Z,.024),.013,34)
            line(m,'Seal',lambda t:move(fender(lin(axles[0]-.02,div[1]*l,t),s,.786),axis(s*90),.004),.008,30)
        else:
            line(m,body,lambda t:move(fender(lin(-.551,.549,t)*l,s,.783),axis(s*90),.005),.006,31)
    for q in (-.771,.013):
        line(m,'Seal',lambda t:move(top(B-.027-t*.039,q+.657*t),Z,.017),.012,15)
    m.roundbox(body,move(top(-.282,0),Z,.012),(.127,.066,.054),.024)
    interior(m,kind,h,l,w,A,B,belt)
    return m,glass

def interior(m,kind,h,l,w,a,b,belt):
    tall=kind in ('Kei','Grand')
    x0=min(b*l-.068,.866 if not tall else .984)
    dash=belt(b*l)
    m.roundbox('Vinyl',(x0-.113,0,dash-.087),(.467,w*1.726,.16),.071,steps=3)
    m.roundbox('Titanium',(x0-.26,0,dash-.068),(.122,.386,.141),.014,steps=2)
    m.roundbox('Vinyl',(x0-.279,0,dash+.034),(.052,.234,.161),.019,steps=3)
    m.roundbox('Vinyl',(-.047,0,.566),(.967,.226,.212),.052,steps=2)
    m.box('Seal',(0.,0,.296),(l*1.366,w*1.768,.049))
    rows=[-.638,.222] if kind=='Kei' else ([-1.591,-.737,.241] if kind=='Grand' else [-.935,.069])
    for side in (-1,1):
        y=side*.496*w
        m.roundbox('Vinyl',(-.097,side*w*.86,.588),(l*1.252,.089,.482),.034,steps=2)
        for x in rows:
            top=1.196 if tall else 1.017
            base=.536 if tall else .41
            m.roundbox('Upholstery',(x+.158,y,base),(.5,.468,.126),.054,steps=2)
            m.roundbox('Upholstery',(x-.06,y,(base+top)*.5),(.177,.47,top-base+.028),.086,steps=3)
            for s in (-1,1):
                m.roundbox('Vinyl',(x-.028,y+s*.207,(base+top)*.5),(.18,.078,top-base-.026),.034,steps=2)
                m.tube('Alloy',(x-.078,y+s*.071,top),(x-.078,y+s*.071,top+.086),.007,6)
            m.roundbox('Upholstery',(x-.092,y,top+.129),(.147,.263,.19),.062,steps=3)
    # Japanese right-hand drive, rear-view mirror and sensor pod.
    c=(x0-.361,w*.492,dash-.035)
    normal=unit((1,0,-.42))
    u=(0,1,0)
    v=cross(normal,u)
    def steering(t):
        return move(move(c,u,.166*cos(t*tau)),v,.166*sin(t*tau))
    line(m,'Vinyl',steering,.015,29,8,True)
    m.tube('Vinyl',move(c,normal,-.023),move(c,normal,.036),.079,16)
    for theta in [0.,.5,.75]:m.beam('Titanium',c,steering(theta),.031,.019)
    m.roundbox('Vinyl',(.467 if not tall else .962,0,h-.179),(.059,.233,.073),.026,steps=2)
    x=(a*l-.197+rows[0])*.5
    m.roundbox('Vinyl',(x,0,belt(a*l)-.093),(abs(a*l-rows[0])+.178,w*1.615,.123),.064,steps=2)

def manufacture(kit):
    for k,v in finishes.items():kit.palette(k,73,v,.193 if k!='Pearl' else .223,.39 if k!='Pearl' else .25)
    for k,col,rough,metal in [
        ('Wind',(.029,.051,.065),.067,.37),('Smoke',(.012,.022,.032),.093,.33),
        ('Vinyl',(.008,.011,.014),.34,.08),('Tire',(.018,.017,.016),.81,0),('Alloy',(.507,.541,.563),.217,.87),
        ('Disk',(.137,.143,.143),.437,.69),('Ruby',(.53,.009,.006),.142,.24),('Lens',(.61,.72,.77),.09,.42),
        ('YellowPlate',(.89,.534,.046),.32,.12),('Ink',(.018,.045,.035),.57,.07)]:
        kit.palette(k,73,col,rough,metal)
    for k,col,rough,metal in [
        ('Titanium',(.176,.187,.201),.201,.794),('RedLens',(.863,.022,.016),.158,.268),
        ('Seal',(.011,.012,.013),.451,.031),('Intake',(.004,.004,.006),.553,.058),
        ('Graphite',(.023,.024,.028),.212,.537),('Daylight',(.791,.877,.912),.153,.268),
        ('LightGlass',(.021,.035,.047),.062,.34),('PrivacyGlass',(.008,.017,.025),.079,.42),
        ('Upholstery',(.043,.036,.032),.729,.038),('Amber',(.715,.168,.027),.164,.256)]:
        kit.palette(k,73,col,rough,metal)
    for kind in templates:
        model,glass=shell(kind)
        assert next(iter(model.faces))=='Pearl'
        model.export(kit)
        glass.export(kit)

def park(kit,kind,color,p,yaw,pitch=0,roll=0):
    kit.put('Auto_'+kind,p,yaw,range_m=280,slot=color,pitch=pitch,roll=roll)
    kit.put('Glass_'+kind,p,yaw,range_m=280,shadow=False,pitch=pitch,roll=roll)
    l,w,h,*_=templates[kind]
    kit.block(move(p,Z,h*.391),(l-.074,w-.06,h*.78),yaw)
