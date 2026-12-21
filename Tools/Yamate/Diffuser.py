from Coachwork import grid,steps,line,signed_power
from Fabricate import *

def kit(m,sf,base):
    graphite,sealed,alloy='Graphite','Seal','Titanium'
    def floor(x,y):
        flare=ease(-1.53,-2.529,x)
        ramp=(max(0.,min(1.,(-x-1.635)/.918)))**1.73
        breadth=lin(.601,.455,flare)
        return (x,breadth*y,.042+.137*ramp+.042*ramp*(1.-y*y)+.021*y**8)
    for sign in [-1,1]:
        grid(m,graphite,lambda x,y:move(floor(x,y),Z,sign*.007),steps(20,-2.565,-1.423),steps(28,-1,1),(0,0,sign))
    for j in [-1,-.732,-.441,-.209,.209,.441,.732,1.]:
        def blade(t,v):
            p=floor(lin(-1.678,-2.526,t),j*(.91+.09*t))
            return move(p,Z,-(.024+.13*t*t)*(1.-v))
        for s in [-1,1]:
            grid(m,graphite,lambda t,v:move(blade(t,v),Y,s*.005),steps(17),[0,1],(0,s,0))
        line(m,alloy,lambda t:blade(1,t),.004,4)
    line(m,graphite,lambda t:floor(-2.561,t*2-1),.012,35)
    # Tapered sidepod cooling lips, turning vanes and cut-outs in the floor edges.
    for s in [-1,1]:
        n=(0,s,0)
        def flange(t,v):
            f=lin(-1.547,.828,t)
            y=.651+.177*ease(.51,1.,t)+.045*v+.028*sin(6.11*t)
            z=.08+.067*(1.-t)**6+.016*sin(pi*v)+.029*(1-t)*v
            return f,s*y,z
        grid(m,graphite,flange,steps(46),steps(5),Z)
        line(m,sealed,lambda t:flange(t,1),.009,42)
        for i in range(3):
            x=.453+i*.078
            def vane(t,a):
                return x-.178*t+.082*a,s*(.674+.129*t),.074+a*(.247-.043*i)-.061*t*a
            grid(m,graphite,vane,steps(11),steps(5),n)
            line(m,graphite,lambda t:vane(t,1.),.012,17)
            line(m,base,lambda t:move(vane(.1,t),n,.006),.003,8)
        for j in range(4):
            x=-1.351+j*.28
            q=(x,.654*s,.101)
            m.beam(alloy,q,(x+.089,.523*s,.228),.013,.008)
        # Front brake duct follows the hub beneath both suspension wishbones.
        for front in [True,False]:
            xx=1.48 if front else -1.92
            yy=(.631 if front else .528)*s
            q=(xx,yy,.35)
            for j in [1,-1]:
                p=move(q,Z,j*.157)
                m.roundbox(graphite,p,(.182,.054,.067),.016)
            m.tube(graphite,move(q,n,-.044),move(q,n,.021),.182,32)
            for j in [-1,1]:
                m.tube(sealed,move(q,n,-.068),add(q,(j*.165,-s*.081,.043)),.031,12)
            m.roundbox(sealed,add(q,(.137,-.065*s,.045)),(.078,.086,.157),.017)
            m.roundbox('Intake',add(q,(.18,-.065*s,.046)),(.011,.066,.129),.005)
        def cap(u,t):
            x=2.541-.632*u
            y=s*(.708+.025*u-.016*sin(pi*t))
            z=.088+(.1+.148*u)*t+.03*sin(pi*u)
            return x,y,z
        line(m,base,lambda t:cap(t,1),.014,22)
        for j in range(2):
            line(m,graphite,lambda t:add(cap(t,.374+.28*j),(0,s*(.081-.056*t),-.032*t)),.011,18)
        # Outer winglet returns link the front planes to their curved end plates.
        def flare(t,u):
            a=cap(t,.061+.323*u)
            return add(a,(-.044*u,s*(.162*u+.016*sin(pi*u)),.05*u**2+.046*sin(pi*t)*u))
        grid(m,graphite,flare,steps(21),steps(6),Z)
        line(m,alloy,lambda t:flare(t,1),.005,19)
        for i in range(2):
            x=-2.217-.141*i
            a=(x,s*.404,.716+i*.051)
            b=(x-.012,s*.481,.896+i*.051)
            m.tube(alloy,a,b,.011,9)
            m.tube(sealed,a,blend(a,b,.56),.021,9)
            m.tube(graphite,add(b,(0,-.045*s,0)),add(b,(0,.053*s,0)),.024,8)
        for j in range(7):
            p=(-2.211-.306*j/6,s*.56,.966)
            m.tube('Titanium',p,move(p,n,.006),.006,8)
        for i in range(3):
            m.tube(alloy,(-2.41,.107*s,.344+i*.041),(-2.28,s*.144,.352+i*.046),.012,10)
        for t in range(4):
            z=.249+t*.018
            m.box('LEDRear',(-2.682,s*.014,z),(.005,.023,.012))
    m.beam(graphite,(-2.17,0,.644),(-2.186,0,.916),.046,.039)
    m.roundbox(graphite,(-2.278,0,.943),(.256,.066,.051),.016)
    m.tube('Titanium',(-2.421,0,.948),(-2.511,0,.982),.012,10)
    m.tube('Seal',(-2.465,0,.492),(-2.47,0,.492),.052,32)
    m.tube('Intake',(-2.47,0,.492),(-2.478,0,.492),.044,32)
    # Engine cover inlet: central roll hoop, two filter ducts and the pitot.
    for s in [-1,1]:
        m.beam('Titanium',(-.289,0,.969),(-.287,.081*s,.821),.012,.009)
        m.beam(graphite,(-.313,.064*s,.966),(-.293,.114*s,.893),.016,.019)
        m.roundbox(base,(-.459,.128*s,1.061),(.07,.034,.031),.013)
        m.box('Intake',(-.421,.112*s,1.059),(.006,.038,.022))
    m.tube('Titanium',(-.287,0,.959),(-.287,0,.814),.006,9)
    m.tube('Titanium',(.814,0,.552),(.802,0,.691),.004,7)
    m.tube('Graphite',(.797,0,.688),(.878,0,.688),.0065,9)
    # Exposed service hatch around the forward suspension rockers.
    for side in (-1,1):
        line(m,'Graphite',lambda u:(.711+.44*u,side*(.094+.041*sin(pi*u)),.548-.013*u),.0021,24,5)
        for j in range(4):
            x=.671+j*.054
            m.tube(alloy,(x,side*.152,.3),(x,side*.159,.388),.006,7)

