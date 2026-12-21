from Fabricate import *
from Coachwork import End, grid, line, steps

# X is the forward direction. Length, width, roof, wheelbase, axle offset, tyre radius,
# belt knots, greenhouse knots, window dividers, model plate.
templates={
 'Supra':(4.38,1.865,1.295,2.47,.036,.337,
   (.775,.845,.899,.858,.806,.791,.766,.669,.548),
   [(-.829,0,.938),(-.746,.24,.81),(-.607,.568,.731),(-.467,.834,.704),(-.365,.949,.691),(-.228,.99,.714),(-.089,.983,.729),(-.023,.946,.749),(.081,.71,.786),(.228,.168,.876),(.282,0,.913)],
   (-.505,-.337,.227),'3090'),
 'GTB':(4.565,1.958,1.187,2.60,-.035,.344,
   (.722,.776,.844,.812,.748,.727,.742,.613,.508),
   [(-.508,0,.835),(-.42,.183,.801),(-.32,.41,.758),(-.222,.76,.716),(-.138,.96,.691),(-.039,1,.704),(.067,.991,.717),(.157,.927,.733),(.272,.654,.775),(.401,.185,.841),(.476,0,.89)],
   (-.332,-.213,.346),'0296'),
 'Hybrid':(4.60,1.78,1.43,2.75,.038,.341,
   (.884,.939,.974,.964,.905,.878,.843,.748,.621),
   [(-.941,.01,.89),(-.733,.307,.812),(-.519,.697,.759),(-.274,.94,.762),(-.103,1,.774),(.097,.933,.785),(.26,.737,.82),(.44,.421,.873),(.665,0,.92)],
   (-.591,-.096,.391),'5263'),
 'Grand':(4.995,1.85,1.935,3.,-.009,.355,
   (1.002,1.079,1.104,1.078,1.029,1.014,1.061,1.003,.931),
   [(-.952,.025,.933),(-.931,.49,.909),(-.886,.866,.865),(-.81,.965,.857),(-.52,.99,.864),(-.05,1,.866),(.194,.979,.857),(.345,.926,.843),(.478,.689,.852),(.625,.211,.909),(.696,0,.954)],
   (-.572,-.098,.416),'1685'),
 'Touring':(4.755,1.82,1.435,2.865,.075,.336,
   (.808,.899,.93,.908,.894,.865,.836,.761,.682),
   [(-.801,0,.881),(-.641,.363,.796),(-.486,.736,.766),(-.329,.932,.769),(-.185,.994,.78),(-.087,1,.786),(.085,.95,.804),(.196,.804,.834),(.306,.541,.86),(.497,0,.931)],
   (-.577,-.072,.29),'9180'),
 'Kei':(3.395,1.475,1.545,2.52,-.011,.282,
   (.853,.888,.932,.929,.922,.896,.89,.867,.81),
   [(-.952,.015,.956),(-.898,.428,.89),(-.828,.847,.846),(-.759,.961,.837),(-.52,.994,.844),(-.18,1,.843),(.162,.98,.836),(.287,.927,.842),(.404,.679,.865),(.559,.095,.933),(.581,0,.949)],
   (-.591,-.076,.411),'3756')
}
tracks={'Supra':(1.590,1.595),'GTB':(1.632,1.665),'Grand':(1.60,1.60),
        'Touring':(1.59,1.58),'Kei':(1.305,1.305),'Hybrid':(1.56,1.56)}
tyres={'Supra':(.275,.255),'GTB':(.305,.245),'Grand':(.225,.225),
       'Touring':(.245,.225),'Kei':(.155,.155),'Hybrid':(.195,.195)}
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
    spokes={'Hybrid':5,'Grand':10,'Touring':5,'Kei':6,'Supra':5,'GTB':5}[kind]
    for j in range(spokes):
        t=j*tau/spokes+.16
        for d in (-1,1) if kind!='Grand' else [0]:
            a=(cos(t),0,sin(t))
            b=(cos(t+.072+d*.17),0,sin(t+.072+d*.17))
            start=move(move(p,y,.027*r),a,.126*r)
            end=move(move(p,y,.004*r),b,.669*r)
            m.beam('Alloy' if d!=-1 or kind=='Touring' else 99,start,end,r*(.098 if kind=='Touring' else .124),.023,up=y)
    m.tube('Alloy',p,move(p,y,r*.09),r*.208,20)
    m.tube('Modena' if kind=='GTB' else 'Graphite',move(p,y,r*.09),move(p,y,r*.102),r*.103,20)
    if kind in ('GTB','Supra'):
        m.roundbox('Corsa',add(p,(r*.433,-.081*r*s,.016)),(.055,.025,.148),.01)
        for i in range(29):
            a=i*tau/29
            for v in (.386,.453):
                c=add(p,(v*r*cos(a+v),-.101*r*s,v*r*sin(a+v)))
                m.tube('Graphite',c,move(c,y,.0018),.005,6)

    for j in range(5):
        a=add(move(p,y,r*.09),(.148*r*cos(j*tau/5),0,.148*r*sin(j*tau/5)))
        m.tube('Titanium',a,move(a,y,.0046),.009,6)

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

def shell(kind,kit):
    length,width,h,wb,ofs,r,knots,cabin,div,reg=templates[kind]
    l,w=length*.5,width*.5
    tall=kind in ['Kei','Grand']
    exec_car=kind=='Touring'
    keys=[(u,v) for u,v in zip((-1,-.94,-.78,-.51,-.08,.25,.56,.86,1),knots)]
    m=Mesh('Auto_'+kind)
    glass=Mesh('Glass_'+kind)
    leaf=Mesh('Door_'+kind)
    pane=Mesh('Glass_Door_'+kind)
    steer=Mesh('Helm_'+kind)
    wheels=[]
    sport=kind in ('Supra','GTB')
    body='Pearl'
    def belt(x):return sample(keys,x/l)[0]
    axles=[ofs+wb*.5*i for i in (-1,1)]
    R=r+(.028 if sport else .031 if kind=="Kei" else .038)
    def wide(x):
        d=min(abs(x-a) for a in axles)
        bow=.112 if kind=='GTB' else .097 if sport else .027 if tall else .046
        shoulder=1.-bow+bow*exp(-(3.44 if sport else 2.2)*d*d)
        taper=(.027 if tall else .045 if sport else .038)*ease(.69,.99,abs(x)/l)
        return w*(shoulder-taper)
    def section(t):
        side=.921 if sport else .954 if tall else .935
        beltline=.041 if sport else .022 if tall else .033
        return side+(1.-side)*max(0.,sin(t*pi*.793))**.74+.009*exp(-((t-.756)/.044)**2)-beltline*t**10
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
        profile=sat((z-.157)/(belt(x)-.157))
        body_t=lin(t,profile,f)
        roll=exp(-((profile-.386)/.239)**2)*(1.-exp(-1.96*min((x-c)**2 for c in axles)))
        intake=(.062 if kind=='GTB' else .038 if kind=='Supra' else .018 if not tall else .009)*roll
        return x,s*(wide(x)*section(body_t)+(bulge-intake)*f),z
    ends=[rear.join,nose.join]
    limits=steps(67,*ends)
    for c in axles:
        limits.extend(c+cos(pi*i/36)*R for i in range(37))
        limits.extend((c-R-.006,c+R+.006))
    start,stop=div[1]*l,div[2]*l
    assert axles[0]+R<start<stop<axles[1]-R
    left,right=axles[0]+R+.041,axles[1]-R-.041
    if not sport:
        for panel in (m,leaf):
            panel.faces[body]
            panel.faces['SideFilm']
        limits.extend([left,right])
    xx=sorted({round(x,8) for x in limits}|{start,stop})
    for s in (-1,1):
        out=(0,s,0)
        for low,high in [(xx[0],start),(start,stop),(stop,xx[-1])]:
            target=leaf if s>0 and low==start else m
            cuts=[low,high] if sport else sorted(set([low,high]+[x for x in [round(left,8),round(right,8)] if low<x<high]))
            for lo,hi in zip(cuts,cuts[1:]):
                xs=[x for x in xx if lo<=x<=hi]
                panel=not sport and left<.5*(lo+hi)<right
                if not panel:
                    if sport:
                        grid(target,body,lambda x,t:fender(x,s,t),xs,nose.heights,out)
                    else:
                        point=right if lo>ofs else left
                        end=nose.join if lo>ofs else rear.join
                        z1=min(.222+(right-left)/3.,min(belt(q) for q in steps(48,left,right))-.009)
                        def stripe(x,t):
                            progress=sat((x-point)/(end-point))
                            upper=lin(z1,belt(x)-.014,ease(0.,.43,progress))
                            bottom=lin(.222,belt(x)-.028,ease(.022,1.,progress))
                            z=max(lip(x)+.009,lin(bottom,upper,t))
                            return fender(x,s,sat((z-lip(x))/(belt(x)-lip(x))))
                        def projected(x,t):
                            z=stripe(x,t)[2]
                            edge=.5+.5*copysign(1,(point-ofs)*s)
                            return lin(edge,1.-edge,.079*sat((x-point)/(end-point))),sat((z-.222)/(z1-.222))
                        for aa,bb in zip(xs,xs[1:]):
                            def border(x,q):
                                start_z=lip(x)
                                return sat((stripe(x,q)[2]-start_z)/(belt(x)-start_z))
                            grid(target,body,lambda x,t:fender(x,s,t*border(x,0)),[aa,bb],steps(10),out)
                            grid(target,'SideFilm',lambda x,t:fender(x,s,lin(border(x,0),border(x,1),t)),[aa,bb],steps(12),out,projected)
                            grid(target,body,lambda x,t:fender(x,s,lin(border(x,1),1.,t)),[aa,bb],steps(4),out)
                    continue
                z0=.222
                z1=min(z0+(right-left)/3.,min(belt(q) for q in steps(48,left,right))-.009)
                def surf(x,v):
                    z=lin(z0,z1,v)
                    return fender(x,s,(z-.158)/(belt(x)-.158))
                def film(x,v):return (.5+s*(x-ofs)/(right-left),v)
                grid(target,body,lambda x,v:fender(x,s,v*(z0-.158)/(belt(x)-.158)),xs,[0,.5,1],out)
                grid(target,'SideFilm',surf,xs,steps(24),out,film)
                grid(target,body,lambda x,v:fender(x,s,lin((z1-.158)/(belt(x)-.158),1.,v)),xs,steps(7),out)
        if s>0:
            for x,d in [(start,1),(stop,-1)]:
                grid(leaf,body,lambda t,q:move(fender(x,s,t),Y,-q*.104),nose.heights,[0,1],(-d,0,0))
            grid(leaf,'Vinyl',lambda x,t:move(fender(x,s,t),Y,-.084),steps(18,start,stop),nose.heights,(0,-1,0))
            grid(leaf,'Seal',lambda x,q:move(fender(x,s,1),Y,-.092*q),steps(18,start,stop),[0,1],Z)
            leaf.roundbox('Vinyl',((start+stop)*.5,w*.84,belt(0)-.231),(stop-start-.05,.11,.321),.034)
            leaf.roundbox('Upholstery',((start+stop)*.5,w*.756,belt(0)-.212),(.47,.112,.06),.022)
            leaf.roundbox('Alloy',(stop-.19,w*.768,belt(0)-.127),(.129,.038,.032),.012)
        for x,b in zip(xx,xx[1:]):
            a0,a1=fender(x,s,0),fender(b,s,0)
            m.face('Vinyl',[a0,a1,move(a1,out,-.29),move(a0,out,-.29)],(0,0,-1))
        for c in axles:
            axle=int(c>0)
            track=tracks[kind][axle]*.5
            tread=tyres[kind][axle]
            p=(c,s*(track+.439*tread),r)
            roll=Mesh('Roll%d_'%len(wheels)+kind)
            wheel(roll,p,s,r,kind)
            import numpy as np
            rimpts=np.frombuffer(roll.vertices,'<f4').reshape(-1,9)
            rimpts[:,0]=s*track+(rimpts[:,0]-p[1]+s*.291*r)*(tread/(.659*r))
            roll.export(kit)
            wheels.append((c,s*track,r))
            def rim(t,extra,dep):
                x=c+(R+extra)*cos(t)
                z=r+(R+extra)*sin(t)
                u=sat((z-.158)/(belt(x)-.158))
                return x,s*(wide(x)*section(u)+dep*.46),z
            for i in range(36):
                a,b=pi*i/36,pi*(i+1)/36
                m.face('Seal',[rim(a,0,-.016),rim(b,0,-.016),rim(b,.019,.016),rim(a,.019,.016)],out)
                m.face(body if kind!='Hybrid' else 'Graphite',[rim(a,.019,.016),rim(b,.019,.016),rim(b,.041,.012),rim(a,.041,.012)],out)
            for i in range(34):
                a,b=pi*i/34,pi*(i+1)/34
                m.face('Intake',[rim(a,0,-.019),rim(b,0,-.019),rim(b,0,-.72),rim(a,0,-.72)],(0,s,-.479))
            m.tube('Intake',move(p,out,-tread-.041),move(p,out,-tread-.016),r+.004,36)
        m.roundbox('Vinyl',(ofs,s*(w-.092),.168),(wb-2*R-.012,.098,.091),.025,steps=3)
        m.beam('Alloy' if tall or exec_car else body,(axles[0]+R+.013,s*(w-.033),.191),(axles[1]-R-.013,s*(w-.033),.191),.018,.029)
    m.roundbox('Intake',(0,0,.208),(length-.5,width-.46,.134),.067,steps=2)
    def edge(u):
        sh,ww=sample(cabin,u)
        b=belt(u*l)
        return b+(h-.053-b)*sat(sh),w*ww
    def top(u,q):
        z,v=edge(u)
        crown=.053*(1.-q*q)-(.01 if tall else .014)*(abs(q)**6-q*q)
        if kind=='GTB':crown-=.023*exp(-((u-.415)/.157)**2)*sin(pi*q)**2
        if kind=='Grand':crown-=.019*exp(-((u+.923)/.069)**2)*sin(pi*q)**2
        if kind=='Supra':
            crown+=.032*(exp(-((abs(q)-.53)/.24)**2)-.374)*ease(-.639,-.392,u)*(1-ease(-.111,.146,u))
        return u*l,q*v,z+crown
    def window(u,t,s):
        z,v=edge(u)
        bulge=(.017 if tall else .031 if sport else .025)*sin(pi*t)
        return u*l,s*(lin(wide(u*l)*section(1),v,t)+bulge),lin(belt(u*l),z,t)
    A=max(cabin[0][0],rear.join/l+.022)
    B=cabin[-1][0]
    cut=next(i for i,q in enumerate(cabin) if i and q[0]>-.558)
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
            if end.e>0 and sport:
                haunch=exp(-((abs(q)-(.762+.033*t))/.143)**2)
                dz+=.063*haunch-.019*(1.-q**2)
            lift=(dz if end.e==1 else (.027 if sport else .012))*sin(t*pi)
            outer=abs(q)**8
            z=lin(center,belt(x),outer)+lift
            z+=outer*t*(final[2]-belt(final[0]))+outer*(1-t)*(base[2]-belt(base[0]))
            width=wide(x)*section(1)
            off=lin(base[1]-wide(base[0])*section(1)*q,0,t)
            return x,width*q+(final[1]-wide(final[0])*section(1)*q)*t+off,z
        if end.e>0 and not sport:
            def wrapping(u,v):
                return bonnet(u,v*(.849-.125*u))
            grid(m,'SideFilm',wrapping,steps(25),steps(40,-1,1),Z,lambda u,v:(.5-v*.5,1.-u))
            for side in (-1,1):
                grid(m,body,lambda t,v:bonnet(t,side*lin(.849-.125*t,1.,v)),steps(25),steps(13),Z)
        else:
            grid(m,body,bonnet,steps(25),end.q,Z)
        if end.e>0 or exec_car:
            for s in (-1,1):
                line(m,'Seal',lambda t:move(bonnet(t,s*lin(.815,.694,t)),Z,.002),.0027,26,5)
            line(m,'Seal',lambda t:move(bonnet(.942-.029*sin(t*pi),lin(-.691,.691,t)),Z,.002),.0027,24,5)
    from Greenhouse import shell as greenhouse
    rear_end,front_end=greenhouse(m,leaf,glass,pane,kind,l,w,A,B,top,window,div,body)
    for s in (-1,1):
        mounted=leaf if s>0 else m
        for u,k in zip([div[0]+.018,div[1],div[-1]],range(3)):
            if sport and k==0:continue
            def door(t):
                x=l*(u+(.061 if k==0 else 0)*(1-t))
                return move(fender(x,s,t),(0,s,0),.002)
            line(m,'Seal',door,.0032,28,5)
            if k<2:
                x=l*(u+.136) if not tall or k else l*div[1]-.188
                f=move(fender(x,s,.825),(0,s,0),.006)
                if k==1 and s>0:latch=move(f,Y,.022)
                knob=mounted if k==1 else m
                knob.roundbox('Alloy' if tall else body,f,(.177,.044,.033),.016)
                knob.beam('Seal',add(f,(-.054,0,-.016)),add(f,(.062,0,-.016)),.01)
        p=window(div[-1]-.037,.124,s)
        q=add(p,(.023,s*(.101 if tall else .147 if sport else .118),.069))
        mounted.beam('Vinyl',p,q,.063,.053)
        mounted.roundbox('Seal',q,(.151,.207,.113),.055,steps=4)
        mounted.roundbox(body,add(q,(.006,0,.024)),(.147,.21,.081),.048,steps=4)
        mounted.roundbox('Wind',add(q,(-.072,.008*s,0)),(.014,.174,.072),.006,yaw=s*6)
        mounted.box('Lens',add(q,(.051,.066*s,-.017)),(.027,.047,.013))
        if tall:
            line(m,'Seal',lambda t:move(fender(lin(axles[0]-.02,div[1]*l,t),s,.786),axis(s*90),.004),.008,30)
        else:
            for j,(a,b) in enumerate(zip([-.551,div[1],div[2]],[div[1],div[2],.549])):
                line(mounted if j==1 else m,body,lambda t:move(fender(lin(a,b,t)*l,s,.783),axis(s*90),.005),.006,16)
    from Berlinetta import detail, cockpit
    detail(m,kind,l,w,A,rear_end,top,window,fender,body,bonnet)
    seat,helm,rim,tilt,accelerator=cockpit(m,steer,kind,h,l,w,A,B,belt,start,stop)
    def cowl(t,q):
        origin=(helm[0]+.185,w*q*.902,helm[2]+.011-.016*q*q)
        return move(blend(origin,move(top(B,q),Z,-.008),t),Z,.013*sin(pi*t))
    grid(m,'Vinyl',cowl,steps(11),steps(32,-1,1),Z)
    grid(m,'Graphite',lambda q,t:move(cowl(0,q),Z,-.328*t),steps(30,-1,1),[0,1],(-1,0,0))
    for side in [-1,1]:
        grid(m,'Vinyl',lambda t,v:move(cowl(t,side),Z,-.34*v),steps(12),[0,1],(0,-side,0))
        for i in range(4):
            line(m,'Seal',lambda u:move(cowl(.63+i*.04,side*(.143+.532*u)),Z,.001),.003,14,5)
    import numpy as np
    pts=np.frombuffer(m.vertices,'<f4').reshape(-1,9)
    mask=np.abs(pts[:,2])>l-.282
    for sign in [-1,1]:
        i=mask & (pts[:,2]*sign>0)
        depth=max(pts[i,2]*sign)-l+.282
        pts[i,2]=sign*(l-.282+(pts[i,2]*sign-l+.282)*(.282/depth))
    for part in [m,glass,leaf,pane,steer]:part.export(kit)
    if not sport:assert list(m.faces)[1]==list(leaf.faces)[1]=='SideFilm'
    assert next(iter(leaf.faces))=='Pearl' and next(iter(m.faces))=='Pearl'
    kit.motors[kind]=dict(size=[length,width,h],seat=seat,accelerator=accelerator,latch=latch,pull=((start+stop)*.5,w*.72,belt(0)-.184),helm=helm,rim=rim,tilt=tilt,wheels=wheels,hinge=fender(stop,1,.69),style='sports' if sport else 'family')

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
        ('SideFilm',(.68,.69,.69),.217,.16),('Upholstery',(.043,.036,.032),.729,.038),('Amber',(.715,.168,.027),.164,.256)]:
        kit.palette(k,73,col,rough,metal)
    from Transport import build
    build(kit)
    for kind in templates:shell(kind,kit)

def park(kit,kind,color,p,yaw,pitch=0,roll=0):
    kit.traffic.append(dict(kind=kind,paint=color,pose=[round(float(x),5) for x in (*p,yaw,pitch,roll)]))
