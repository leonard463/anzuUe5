from Coachwork import *
import Livery

def tail(end,number,reg):
    m=end.m
    name=end.kind
    kei=name=='Kei'
    saloon=name=='Touring'
    van=name=='Grand'
    hybrid=name=='Hybrid'
    axis=(-1,0,0)
    def typeface(text,z,w,h,d=.033):
        Livery.print_on(m,'Alloy',Livery.word(text,w,h,.705),lambda x,y:end.point(x,z+y,d),axis)
    def course(y,z,r,color='Alloy',d=.027):
        line(m,color,lambda t:end.point(y*(t*2.-1),z+.014*t*(1.-t),d),r,36)
    def emblem(z,d=.028):
        a=end.point(0,z,d)
        if saloon:
            line(m,'Alloy',lambda t:add(a,(0,.048*cos(tau*t),.048*sin(tau*t))),.004,32,7,True)
            for j in range(3):
                b=move(a,(0,sin(tau*j/3),cos(tau*j/3)),.049)
                m.beam('Alloy',a,b,.009,.009)
        elif kei:
            end.surround(0,z,.046,.036,3.,material='Graphite',rim='Alloy',thick=.004,front=d,depth=d+.004)
            for s in [-1,1]:end.rule('Alloy',s*.02,s*.026,z-.025,z+.026,.005,d+.007,4)
            end.rule('Alloy',-.021,.021,z,z,.005,d+.009,4)
        else:
            for w,h,q in [(.056,.033,0.),(.014,.032,0.),(.044,.011,.014)]:
                line(m,'Alloy',lambda a:end.point(w*cos(tau*a),z+q+h*sin(tau*a),d),.0039,26,7,True)
    if kei:
        for s in (-1,1):
            y=.554*s
            end.surround(y,.689,.095,.171,4.48,-.081,-.014*s,material='Graphite',rim='Seal',thick=.006)
            end.surround(y,.689,.081,.152,4.37,-.081,-.014*s,material='Ruby',rim='RedLens',thick=.009,front=.024,depth=.029)
            end.surround(y,.671,.058,.072,4.029,material='Graphite',rim='Ruby',thick=.005,front=.031,depth=.037)
            for z in (.644,.671,.697):end.rule('Lens',y-.045,y+.045,z,z,.007,.039,6)
            end.rule('LEDRear',y-.046,y+.046,.776,.776,.009,.036,7)
        emblem(.747)
        course(.324,.647,.014,'Titanium')
        Livery.print_on(m,'Alloy',Livery.word('N-ONE',.143,.026,.851),lambda x,y:end.point(.309+x,y+.493,.021),axis)
        z=.499
    elif van:
        end.surround(0,.865,.837,.137,5.12,.076,material='Smoke',rim='Seal',thick=.008)
        for s in (-1,1):
            end.lamp(s,[(.225,.887,.887),(.344,.851,.947),(.531,.833,.967),(.678,.781,.961),(.812,.742,.924),(.842,.869,.869)],.031)
            for j in range(5):
                y=.442+.078*j
                z=.865-.023*j
                line(m,'RedLens',lambda t:end.point(s*(y+.052*t),z+.101*t,.032),.018,7)
                line(m,'LEDRear',lambda t:end.point(s*(y+.05*t),z+.101*t+.017,.046),.0062,7)
            end.rule('Lens',.382*s,.721*s,.827,.739,.008,.033,18)
            end.surround(.713*s,.49,.047,.162,3.96,.183,-.023*s,material='Graphite',rim='Alloy',thick=.008)
        course(.627,.724,.014)
        typeface('A L P H A R D',.781,.423,.035,.045)
        emblem(.914,.046)
        z=.55
    elif hybrid:
        end.surround(0,.83,.816,.075,5.5,material='Smoke',rim='Seal',thick=.009,depth=.013)
        course(.772,.851,.019,'Ruby',.023)
        course(.772,.854,.006,'LEDRear',.039)
        for s in [-1,1]:
            end.rule('Lens',.39*s,.784*s,.792,.801,.012,.023)
            end.rule('RedLens',.582*s,.806*s,.855,.872,.014,.032)
            end.rule('Ruby',.791*s,.742*s,.845,.72,.018,.026)
            end.rule('Graphite',.734*s,.626*s,.67,.378,.014,.003)
        end.surround(0,.346,.697,.132,4.711,material='Graphite',rim='Vinyl',thick=.01)
        typeface('P R I U S',.614,.431,.043)
        emblem(.737,.042)
        z=.381
    else:
        for s in (-1,1):
            end.lamp(s,[(.208,.742,.742),(.324,.686,.781),(.504,.659,.811),(.681,.658,.834),(.777,.697,.861),(.819,.846,.846)],.03)
            end.rule('LEDRear',.335*s,.705*s,.75,.788,.008,.034)
            end.rule('Lens',.435*s,.733*s,.711,.748,.012,.033)
            end.surround(s*.561,.243,.119,.045,3.816,-.148,.021*s,material='Intake',rim='Alloy',thick=.008)
            end.rule('Graphite',s*.533,s*.531,.197,.279,.004,.029)
        course(.482,.666,.009)
        emblem(.792,.03)
        Livery.print_on(m,'Alloy',Livery.word('C 200',.143,.029,.811),lambda x,y:end.point(.37+x,y+.858,.023),axis)
        z=.493
    for s in (-1,1):
        y=.405 if kei else .543 if van else .452
        line(m,'Seal',lambda t:end.point(s*(y+(.004 if kei else .131)*t*t),lin(z-.146,end.hc-.044,t),.004),.0032,31)
        end.rule('Seal',0,s*y,z-.167,z-.146,.0034,.004,21)
        end.surround(s*(.509 if kei else .632),.29 if not saloon else .374,.082,.017,3.3,
                     material='RedLens',rim='Ruby',thick=.003,front=.024,depth=.023)
        for r in [.289,.44,.597]:
            a=end.point(r*s,.325,.021)
            m.tube('Titanium',move(a,X,.004),a,.013,10)
    if not hybrid:
        course(.554 if kei else .757,.202,.025,'Graphite',.014)
    end.surround(0,z,.222,.105,4.528,-.073,material='Seal',rim=end.body,thick=.006,front=.024,depth=.028)
    number(m,end.point(0,z,.051)[0],z,-1,reg,kei)
    for s in [-1,1]:
        p=end.point(.148*s,z+.111,.03)
        m.roundbox('Seal',p,(.049,.057,.021),.008)
        m.box('Lens',move(p,Z,-.012),(.036,.052,.004))

