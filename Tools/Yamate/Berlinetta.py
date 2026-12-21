from Fabricate import *
import Livery
from Coachwork import line,grid,steps

def fascia(end,number,reg):
    m=end.m
    gr=end.kind=='Supra'
    if end.e<0:
        if gr:
            center=.691
            end.surround(.0,center,.058,.034,2.,material='Graphite',rim='Alloy',thick=.005,front=.021)
            for w,h,v in [(.017,.033,0),(.042,.011,.012)]:
                line(m,'Alloy',lambda u:end.point(w*cos(tau*u),center+v+h*sin(tau*u),.03),.0026,24,6,True)
            Livery.print_on(m,'Vinyl',Livery.word('SUPRA',.211,.037,.95,15.),lambda u,v:end.point(u,.613+v,.023),(-1,0,0))
        else:
            Livery.print_on(m,'Alloy',Livery.word('FERRARI',.197,.028,1.,4.),lambda u,v:end.point(u,.666+v,.04),(-1,0,0))
        end.surround(0,.279,.779,.114,3.1,.074,material='Graphite',rim='Vinyl',thick=.013)
        if not gr:
            end.surround(0,.648,.801,.091,4.3,material='Intake',rim='Seal',thick=.005)
            end.surround(0,.516,.129,.071,2.54,material='Intake',rim='Alloy',thick=.014,front=.035,depth=.055)
            end.rule('Alloy',-.134,.134,.731,.731,.006,.03)
            for j in [-1,1]:
                end.surround(j*.061,.516,.051,.044,2.435,material='Intake',rim='Titanium',thick=.0055,front=.055,depth=.058)
                for i in range(9):
                    u=.196+i*.023
                    end.rule('Titanium',j*u,j*u,.593,.697,.0019,.026,3)
                line(m,'Graphite',lambda t:end.point(j*(.217+.559*t),.385-.055*t,.03),.021,24)
                line(m,'Corsa',lambda t:end.point(j*(.283+.515*t),.362-.074*t,.041),.004,19)
        for side in (-1,1):
            if gr:
                end.lamp(side,[(.217,.704,.704),(.364,.632,.728),(.621,.615,.73),(.712,.649,.745),(.823,.747,.747)],.024)
                end.surround(side*.64,.249,.079,.065,2.,material='Intake',rim='Alloy',thick=.009,front=.033,depth=.054)
                end.surround(side*.748,.459,.026,.113,2.45,.064,-.041*side)
                line(m,'LEDRear',lambda t:end.point(side*(.365+.344*t),.682+.028*sin(t*pi),.039),.008,21)
                line(m,'Ruby',lambda t:end.point(side*(.247+.535*t),.701-.075*sin(t*pi)+.025*t,.026),.013,33)
                end.rule('RedLens',side*.702,side*.751,.328,.468,.008,.032,8)
            else:
                end.surround(side*.582,.65,.161,.047,3.42,material='Ruby',rim='LEDRear',thick=.011,front=.036,depth=.044)
                end.rule('Lens',side*.491,side*.674,.647,.647,.009,.046)
                end.rule('Ruby',side*.721,side*.818,.445,.464,.008)
            for p in (.197,.368,.507):
                c=end.point(p*side,.239,.01)
                m.beam('Graphite',move(c,X,-.065),move(c,X,.427),.023,.157)
        number(m,end.point(0,.475,.046)[0],.475 if gr else .351,-1,reg,False)
        return
    if gr:
        end.surround(0,.302,.326,.112,3.6,-.17,material='Intake',rim='Graphite',thick=.013)
        for side in [-1,1]:
            end.surround(.575*side,.312,.166,.121,3.1,-.117,.021*side,material='Intake',rim='Vinyl',thick=.014)
            end.lamp(side,[(.285,.489,.489),(.457,.443,.524),(.574,.47,.557),(.685,.498,.598),(.763,.558,.602),(.795,.625,.625)],.023)
            end.rule('Daylight',.363*side,.477*side,.471,.48,.008,.037)
        end.surround(0,.53,.058,.033,2.,material='Graphite',rim='Alloy',thick=.004)
        for w,h,v in [(.017,.033,0),(.043,.012,.011)]:
            line(m,'Alloy',lambda u:end.point(w*cos(tau*u),.53+v+h*sin(tau*u),.028),.0029,24,6,True)
        for k in range(5):end.rule('Graphite',-.27,.27,.226+k*.039,.226+k*.039,.006,.027,21)
        for s in [-1,1]:
            line(m,end.body,lambda u:end.point(s*(.141+.286*u),.501-.29*u**1.427,.034),.026,18)
            end.rule('Vinyl',.698*s,.731*s,.306,.355,.01,.035,6)
    else:
        end.surround(0,.264,.787,.112,3.75,-.093,material='Intake',rim='Vinyl',thick=.008)
        for side in [-1,1]:
            end.lamp(side,[(.418,.492,.492),(.594,.414,.493),(.735,.415,.549),(.805,.468,.582),(.864,.624,.624)],.024)
            end.rule('Graphite',.431*side,.642*side,.178,.361,.025,.043)
            end.rule('Daylight',.557*side,.727*side,.493,.524,.009,.04)
        end.surround(0,.485,.021,.028,3.,material='Modena',rim='Seal',thick=.003)
        for q in range(6):end.rule('Graphite',-.649,.649,.198+q*.025,.198+q*.025,.003,.019,22)
        for side in (-1,1):
            line(m,'Graphite',lambda u:end.point(side*(.413+.321*u),.271+.054*sin(u*pi),.043),.013,23)
    line(m,'Graphite',lambda q:end.point(1.63*(q-.5),.173,.029),.023,42)
    number(m,end.point(0,.325,.058)[0],.325,1,reg,False)

def detail(m,kind,l,w,A,a,top,window,fender,body,deck):
    if kind in ('Grand','Kei'):
        def spoiler(q,t):
            x,y,z=top(a+.019,q*.986)
            return x-.173*t,y*(1-.034*t),z+.021+.026*sin(t*pi)-.018*t
        grid(m,body,spoiler,steps(36,-1,1),steps(6),Z)
        grid(m,'Graphite',lambda q,t:move(spoiler(q,t),Z,-.035),steps(36,-1,1),steps(6),mul(Z,-1))
        for s in (-1,1):
            grid(m,body,lambda v,t:move(spoiler(s,t),Z,-.035*v),[0,1],steps(6),(0,s,0))
        grid(m,body,lambda q,t:move(spoiler(q,1),Z,-.035*t),steps(36,-1,1),[0,1],(-1,0,0))
        line(m,'LEDRear',lambda t:move(spoiler(.55*t-.275,1),Z,-.022),.012,18)
        line(m,'Vinyl',lambda t:move(top(A+.004+t*.018,t*.752-.251),X,-.029),.013,16)
        for s in (-1,1):
            for u in ((-.731,-.171,.202) if kind=='Grand' else ()):
                m.roundbox('Seal',move(top(u,.793*s),Z,.01),(.118,.061,.047),.021)
    elif kind=='GTB':
        for s in (-1,1):
            def sail(u,t):
                p=top(lin(-.166,A,u),s*lin(.634-.075*u,.99,t))
                cap=lin(top(-.166,s*.679)[2],top(A,s*.621)[2],u)
                crown=max(.0,cap-p[2]+.031*sin(pi*u))
                return move(p,Z,crown*(1.-t*.91)*ease(.01,.32,u)*(1.-ease(.863,1.,u))+.005)
            grid(m,body,sail,steps(32),steps(10),Z)
            grid(m,body,lambda u,t:blend(sail(u,0),top(lin(-.166,A,u),s*.596),t),steps(32),[0,1],(0,-s,0))
            def scoop(u,t):
                x=lin(-1.305,-.483,u)
                return move(fender(x,s,.807+(.29*t-.144)*sin(pi*u)),Y,s*.009)
            grid(m,'Intake',scoop,steps(26),steps(7),(0,s,0))
            line(m,body,lambda u:scoop(u,1),.013,25)
            for j in range(9):
                u=.083+j*.073
                line(m,'Graphite',lambda t:move(deck(u+t*.044,s*(.392+.207*t)),Z,.005),.014,10)
                line(m,'Seal',lambda t:move(deck(u-.016+t*.044,s*(.39+.211*t)),Z,.011),.0067,8)
            line(m,'Seal',lambda u:move(deck(u*.879,s*(.62-.115*u)),Z,.004),.003,28)
            def fairing(u,t):
                at=deck(.008+u*.88,s*(.732-.113*u+.164*t))
                return move(at,Z,.002+(.027+.024*sin(pi*u))*sin(pi*t)**1.33*(1-ease(.64,1,u)))
            grid(m,body,fairing,steps(28),steps(10),Z)
        def motor(t,q):
            return move(deck(.01+t*.752,q*(.379-.072*t)),Z,.009+.008*(1.-q*q))
        grid(m,'Intake',motor,steps(24),steps(22,-1,1),Z)
        for s in [-1,1]:
            line(m,'Seal',lambda u:motor(u,s),.012,30)
            line(m,'Graphite',lambda u:motor(.37+.45*u,.146*s),.023,16,10)
            grid(m,'Ruby',lambda u,v:move(motor(.09+u*.776,s*(.294+v*.472)),Z,.011),steps(18),steps(6),Z)
            for i in range(6):
                u=.186+i*.112
                line(m,'Titanium',lambda t:move(motor(u,s*(.322+.397*t)),Z,.013),.005,8,6)
            line(m,'Seal',lambda u:motor(.87+.081*(1.-u*u),s*u),.009,18)
        line(m,'Titanium',lambda u:move(motor(.379+.41*u,0),Z,.021),.018,15,10)
        line(m,'LEDRear',lambda t:move(deck(.903,.656*t-.328),Z,.006),.006,28)
    else:
        if kind=='Supra':
            def duck(t,q):
                base=deck(.133+t*.815,q*.962)
                aft=ease(.04,.939,t)
                rise=.11*aft*(1.-abs(q)**3.16)**1.54
                return move(base,Z,.002+rise)
            grid(m,body,duck,steps(22),steps(42,-1,1),Z)
            grid(m,body,lambda q,t:blend(duck(1,q),deck(.994,q*.962),t),steps(42,-1,1),steps(3),(-1,0,0))
            line(m,'LEDRear',lambda u:move(duck(.984,.426*(u-.5)),Z,-.024),.006,21)
            for s in (-1,1):
                line(m,'Intake',lambda t:move(fender(lin(-.831,-.738,t),s,.32+.458*t),Y,s*.012),.017,24)
        else:
            line(m,'LEDRear',lambda t:move(top(A+.046,(t-.5)*.497),Z,.008),.009,19)
        for s in (-1,1):
            line(m,'Seal',lambda t:move(top(lin(a+.037,.086 if kind!='Supra' else -.056,t),s*.939),Z,.006),.004,28)
    if kind!='GTB':
        m.roundbox(body,move(top(a+.06,0),Z,.013),(.126,.061,.049),.021)
        m.beam(body,move(top(a+.052,0),Z,.017),move(top(a+.067,0),Z,.077),.018,.045)

def cockpit(m,steer,kind,h,l,w,a,b,belt,start,stop):
    tall=kind in ('Kei','Grand')
    sport=kind in ('GTB','Supra')
    gtb=kind=='GTB'
    x,z={'Kei':(.187,.542),'Grand':(.258,.649),'Touring':(.076,.495),'Hybrid':(.036,.50),'Supra':(-.218,.367),'GTB':(.041,.303)}[kind]
    y=.502*w if not sport else .458*w
    c=(x+.357,y,z+(.309 if kind=='Kei' else .291 if tall else .324))
    dash=c[2]+.036
    mx=c[0]+.307
    m.roundbox('Vinyl',(mx,0,dash-.121),(.424,w*1.691,.198),.073,steps=4)
    m.roundbox('Graphite',(mx-.18,0,dash-.085),(.082,w*1.568,.116),.037)
    m.roundbox('Titanium',(mx-.226,0,dash-.139),(.018,w*1.559,.009),.004)
    m.roundbox('Seal',(mx-.125,y,dash+.008),(.217,.42,.107),.05)
    m.roundbox('Wind',(mx-.235,y,dash-.009),(.013,.347,.106),.006)
    for j in range(2 if not gtb else 1):
        cy=y+(j-.5)*.156 if not gtb else y
        for i in range(20):
            u=pi*(i/14.-.16)
            p=(mx-.246,cy+.044*cos(u),dash-.013+.044*sin(u))
            m.box('LEDIce' if i<15 else 'LEDRear',p,(.006,.004,.004))
    for sy in [-.72,-.245,.245,.72]:
        m.roundbox('Intake',(mx-.229,w*sy,dash-.061),(.028,.114,.067),.012)
        for j in range(4):m.box('Titanium',(mx-.244,w*sy,dash-.081+.012*j),(.004,.105,.004))
    m.roundbox('Vinyl',(mx-.184,0,dash-.004),(.103,.269,.167),.022)
    m.roundbox('Wind',(mx-.237,0,dash-.004),(.008,.243,.138),.003)
    for i in range(6):m.box('LEDIce',(mx-.242,-.086+.034*i,dash-.051),(.003,.012,.004))
    m.roundbox('Vinyl',(x+.21,0,z-.041),(.995,.235,.212),.042)
    m.roundbox('Titanium',(x+.315,0,z+.075),(.318,.197,.021),.009)
    m.roundbox('Graphite',(x+.342,0,z+.109),(.096,.061,.097),.027)
    # Keep the shoe, knee and steering rim clear. Export the pad contact
    # point in chassis coordinates for both driving and the entry pose.
    floor_z=z-.303 if tall else max(.115,z-.291)
    pad_x=x+(.833 if gtb else .801 if sport else .775)
    pad_z=floor_z+.157
    m.box('Seal',(0,0,floor_z),(l*1.366,w*1.763,.043))
    m.box('Vinyl',(pad_x+.114,0,(dash+floor_z)*.5-.092),(.112,w*1.695,dash-floor_z-.172))
    for s in (-1,1):
        m.box('Vinyl',(x+.22,w*.815*s,floor_z+.095),(.842,.078,.203))
    for offset in (-.095,.095):
        p=(pad_x+.021,y+offset,pad_z)
        m.beam('Graphite',add(p,(.012,0,.037)),add(p,(.058,0,.144)),.015,.019)
        m.roundbox('Vinyl',p,(.031,.067 if offset>0 else .088,.136),.009)
        for row in (-.042,-.021,0,.021,.042):m.box('Titanium',add(p,(-.018,0,row)),(.006,.055,.006))
    if sport:
        back=x-.31
        m.roundbox('Vinyl',(back,0.,z+.07),(.124,w*1.638,.547),.049)
        m.roundbox('Upholstery',(back-.346,0.,z+.34),(.791,w*1.615,.086),.034)
        for s in (-1,1):
            m.beam('Graphite',(back,s*.332,z+.401),(back-.609,s*.41,z+.438),.083,.044)
    rows=[(x,z)] if sport else [(-.674 if kind=='Kei' else -.906,z),(x,z)]
    if kind=='Grand':rows.append((-1.642,z))
    for side in [-1,1]:
        m.roundbox('Vinyl',((start-l*.641)*.5,side*w*.86,z+.094),(start+l*.641,.083,.406),.033)
        if side<0:m.roundbox('Vinyl',((start+stop)*.5,-w*.86,z+.094),(stop-start,.091,.408),.032)
        for sx,sz in rows:
            tint='Graphite' if sport else 'Upholstery'
            m.roundbox(tint,(sx+.098,side*y,sz-.116),(.466,.461,.119),.048,steps=3)
            m.beam(tint,(sx-.102,side*y,sz-.117),(sx-.194,side*y,sz+.431),.433,.134)
            for d in [-1,1]:
                m.beam('Vinyl',(sx-.039,side*y+d*.201,sz-.099),(sx-.138,side*y+d*.201,sz+.37),.074,.155)
                m.tube('Alloy',(sx-.188,side*y+d*.069,sz+.382),(sx-.191,side*y+d*.069,sz+.505),.007,8)
                if sport:m.beam('Corsa',(sx+.01,side*y+d*.168,sz-.066),(sx-.064,side*y+d*.168,sz+.316),.009,.009)
            m.roundbox(tint,(sx-.194,side*y,sz+.523),(.137,.251,.188),.061,steps=4)
    rim=.154 if sport else (.165 if kind=='Kei' else .177)
    tilt=.323 if sport else .465 if tall else .397
    normal=unit((1,0,-tilt))
    v=cross(normal,Y)
    def ring(u):
        t=u*tau
        return move(move(c,Y,rim*cos(t)),v,rim*max(-.812 if sport else -.978,sin(t)))
    line(steer,'Vinyl',ring,.019 if sport else .016,64,12,True)
    m.tube('Vinyl',move(c,normal,.031),move(c,normal,.266),.043,20)
    steer.tube('Graphite',move(c,normal,-.031),move(c,normal,.036),.067,32)
    steer.tube('Modena' if gtb else 'Alloy',move(c,normal,-.032),move(c,normal,-.036),.024,21)
    Livery.badge(steer,kind,move(c,normal,-.0371),mul(normal,-1),v)
    angles={'Kei':[.024,.476],'Grand':[.032,.468,.64,.86],'Touring':[0,.5,.711,.789],'Hybrid':[.538,.962,.75],'Supra':[.026,.474,.75],'GTB':[0,.5,.68,.82]}
    for u in angles[kind]:
        steer.beam('Titanium',c,ring(u),.036,.027)
    for s in [-1,1]:
        p=move(move(c,Y,s*.092),normal,-.019)
        steer.roundbox('Seal',p,(.038,.051,.05),.011)
        for i in range(3):steer.box('LEDIce',add(p,(-.02,.009*s,(i-1)*.011)),(.003,.012,.003))
        if sport:steer.beam('Alloy',add(p,(.066,.032*s,-.04)),add(p,(.105,.032*s,.082)),.026,.009)
    if sport:
        steer.tube('Corsa' if not gtb else 'Modena',move(ring(.25),Y,-.011),move(ring(.25),Y,.011),.020,16)
        steer.tube('Corsa',add(c,(-.036,-.075,-.042)),add(c,(-.047,-.075,-.042)),.014,20)
    mirror=(b*l*.658,0,h-.161)
    m.roundbox('Vinyl',mirror,(.057,.237,.074),.024)
    m.roundbox('Wind',add(mirror,(-.029,0,0)),(.007,.219,.059),.003)
    m.tube('Seal',mirror,move(mirror,Z,.092),.012,8)
    return (x,y,z),c,rim,tilt,(pad_x,y+.095,pad_z)
