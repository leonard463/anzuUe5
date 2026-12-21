from Coachwork import *

def shell(m,leaf,glass,pane,kind,l,w,A,B,top,window,div,body):
    sport=kind in ('Supra','GTB')
    tall=kind in ('Kei','Grand')
    grand=kind=='Grand'
    chrome=kind in ('Grand','Touring')
    rear,header={'Grand':(-.837,.3),'Kei':(-.782,.274),'Hybrid':(-.356,.096),'Touring':(-.339,.112),'GTB':(-.154,.124),'Supra':(-.387,-.032)}[kind]
    assert A<rear<header<B
    # Parametric windscreen panes meet painted A pillars, frit, gutters and
    # roof at the same samples. The backlight narrows into the boot shoulders.
    def roofpoint(x,t):
        return top(lin(rear,header,x),t)
    grid(m,body,roofpoint,steps(24),steps(40,-1,1),Z)
    grid(m,'Upholstery',lambda u,q:move(roofpoint(u,q),Z,-.037),steps(13),steps(20,-1,1),(0,0,-1))
    for s in (-1,1):
        line(m,'Vinyl',lambda t:move(roofpoint(t,s*.967),Z,-.031),.022,20,8)
        if grand:
            line(m,'Titanium',lambda t:move(roofpoint(t,s*.81),Z,.021),.014,38)
        for j in (0,1) if tall else (0,):
            line(m,body,lambda t:move(roofpoint(t,s*(.858-.161*j)),Z,.001),.008 if tall else .005,32)
        shade=move(top(header-.059,s*.48),Z,-.062)
        m.roundbox('Upholstery',shade,(.138,.337,.02),.01,steps=2)
        m.roundbox('Graphite',move(top(header-.038,s*.37),Z,-.05),(.038,.027,.026),.011)
    m.roundbox('Vinyl',move(top(header-.058,0.),Z,-.066),(.132,.191,.051),.016)
    m.roundbox('Lens',move(top(header-.058,0.),Z,-.092),(.083,.094,.012),.004)
    for front in [0,1]:
        a,b=(header,B) if front else (rear,A)
        long=b-a
        def width(t):
            if front:
                return lin(.905,.944,t)-.052*abs(2*t-1)**10+.009*sin(pi*t)
            widths={'Supra':(.728,.63),'GTB':(.639,.632),'Touring':(.806,.736),'Hybrid':(.839,.818),'Grand':(.929,.888),'Kei':(.861,.839)}
            return lin(*widths[kind],t)-.053*abs(2*t-1)**9
        def point(t,q):
            phase=q*q
            offset=(.139 if front else .093)*(1.-phase)*sin(pi*t)/(max(1.,abs(long)*7.))
            return top(lin(a,b,t+offset),q)
        inset=.063 if tall else .067 if front else .097
        def field(t,q):
            r=lin(inset,1.-inset*.77,t)
            return point(r,q*width(r))
        H=(1 if front else -1,0,.95)
        grid(glass,'LightGlass' if front else 'PrivacyGlass',field,steps(27),steps(34,-1,1),H)
        for s in (-1,1):
            clr=body if front or not tall else 'Graphite'
            def frame(t,v):
                r=lin(inset,1.-inset*.77,t)
                p=point(r,s*lin(width(r),1.,v))
                return move(p,Z,.012*sin(pi*v))
            grid(m,clr,frame,steps(27),steps(7),H)
            # Narrow the frit towards the base of the A-pillar.
            grid(m,'Seal',lambda t,v:move(field(t,s*(1.-.033*v)),Z,.002),steps(27),[0,1],H)
            line(m,'Seal',lambda t:field(t,s),.011,32,7)
            line(m,'Vinyl',lambda t:add(field(t,.997*s),(-.015 if front else .013,-.008*s,-.013)),.021,33,7)
        for s in [0,1]:
            r=(1.-inset*.77) if s else inset
            grid(m,body if not s or not tall or front else 'Graphite',
                lambda t,q:point(lin(s,r,t),q),steps(5),steps(44,-1,1),H)
            line(m,'Seal',lambda t:field(s,2*t-1),.012,32)
            grid(m,'Vinyl',lambda t,q:move(field(lin(s,1-s,.029*t),q),Z,.002),[0,1],steps(34,-1,1),H)
        if not front:
            for row in range(1,11):
                line(m,'Titanium',lambda q:move(field(.054+row*.081,(q-.5)*1.95),Z,-.003),.00084,16,4)
        if front:
            for side in (-1,1):
                def blade(t):
                    return move(field(.925+.027*t,.861*side-.843*side*t),Z,.014)
                root=move(field(.968,side*.376),Z,.024)
                m.tube('Seal',move(root,Z,-.037),move(root,Z,.008),.017,12)
                line(m,'Vinyl',blade,.008,24)
                line(m,'Graphite',lambda t:move(blend(root,blade(.544),t),Z,.019*sin(t*pi)),.007,16)
    # Each side opening includes its own quarter-light and a shaped lower return
    # along the sill. In particular the sliding-door van does not use a coupe C pillar.
    for s in [-1,1]:
        out=(0,s,0)
        across=[A,*div,B]
        for i,(left,right) in enumerate(zip(across,across[1:])):
            door=i==2 and s>0
            solid=leaf if door else m
            wind=pane if door else glass
            fixed=i==0 and not tall or i==3 and sport
            frame='Graphite' if tall and (i<2 or grand) else body
            if fixed:
                grid(m,body,lambda u,v:window(u,v,s),steps(24,left,right),steps(12),out)
                if i==0:
                    def seam(t):
                        return window(lin(left,right,t),.021+.052*(1.-t),s)
                    line(m,'Seal',seam,.005,18)
                continue
            backlight=i<=1
            def outline(t):
                # Distance from jambs is measured in cabin coordinates.
                rnd=abs(2*t-1)**8
                if i==0:
                    low=.253-.068*t+.069*rnd
                    high=.961-.049*rnd
                elif i==1 and not tall:
                    low=(.093 if sport else .043)+(.329 if sport else .194)*t+.067*rnd
                    high=(.927 if kind=='GTB' else .951)-.05*rnd-.012*t
                elif i==3:
                    low=.079+.043*t+.072*rnd
                    high=(.66 if grand else .596 if tall else .69)-.158*t-.05*rnd
                else:
                    low=.036+.015*t+.033*rnd
                    high=.947-.039*rnd
                return low,high
            def uv(t,v):
                return window(lin(left,right,lin(*outline(t),v)),t,s)
            low=.04 if tall else .067 if not sport else .078
            high=.916 if backlight and not tall else .931
            if i==3:high=.73
            def pane_at(t,v):return uv(lin(low,high,t),v)
            grid(wind,'PrivacyGlass' if backlight else 'LightGlass',pane_at,steps(18),steps(20),out)
            for a in [0,1]:
                b=high if a else low
                grid(solid,frame if a or i in (0,3) else 'Seal',
                    lambda t,v:window(lin(left,right,v),lin(a,b,t),s),steps(4),steps(24),out)
                grid(solid,frame if (i==3 and a or i<=1 and not a) else 'Graphite',
                    lambda t,v:window(lin(left,right,lin(a,outline(t)[a],v)),t,s),
                    steps(18,low,high),steps(6),out)
                line(solid,'Seal',lambda t:pane_at(t,a),.011,16)
                line(solid,'Titanium' if chrome and not a else 'Seal',lambda v:pane_at(a,v),.009,18)
                if i in (1,2):
                    line(solid,'Vinyl',lambda v:move(pane_at(a,v),out,-.023),.018,16)
            line(solid,'Alloy' if chrome else 'Graphite',lambda u:window(lin(left,right,u),0,s),.012,22)
            if not door:
                line(solid,'Vinyl',lambda u:move(window(lin(left,right,u),0,s),out,-.037),.033,23,8)
        for i,v in enumerate(div):
            if sport and i==0:continue
            line(m,'Seal',lambda t:move(window(v,t,s),out,-.025),.029,22,8)
        line(m,body if not grand else 'Graphite',lambda t:top(lin(A,B,t),s),.031 if tall else .027,64,9)
        line(m,body,lambda t:top(lin(A,B,t),s*.972),.019,64,8)
        line(m,'Seal',lambda t:add(top(lin(A,B,t),s),(.0,-.014*s,-.011)),.022,56)
        if kind=='GTB':
            line(m,body,lambda t:window(lin(-.319,-.169,t),t,s),.027,26,9)
        if grand:
            def sta(t,v):
                a=lin(-.624,-.509,t)+.032*v
                return move(window(a,t,s),out,.007)
            grid(m,'Titanium',sta,steps(21),steps(4),out)
            line(m,'Alloy',lambda t:sta(t,1),.008,19)
    return rear,header
