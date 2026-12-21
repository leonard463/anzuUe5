from Fabricate import *
from random import Random

# Size data describe external masonry including the eaves separately from plot offsets.
# d, w, storeys, first facade, second facade, frame, tiles, roof type, entrance side,
# balcony treatment, split setback on street floor
homes={
    'Shiro':(7.28,8.34,2,79,'Whitewash','Sumi','Charcoal','hip',1,'timber',.6),
    'Minato':(7.93,7.06,2,'Ochre','Ochre','Aluminium','SlateGray','gable',-1,'grille',0),
    'Hinoki':(8.48,7.78,2,'CypressWall','Kaolin','Sumi','SlateGray','mono',1,'slats',.74),
    'Kasumi':(7.13,9.31,2,86,'Whitewash',71,'OldTile','hip',-1,'solid',.91),
    'Kiri':(8.39,6.94,3,'Whitewash',79,'Aluminium','ZincRoof','parapet',1,'solid',.32),
    'Nagi':(7.96,8.73,2,65,'Kaolin',70,'SeaTile','gable',1,'timber',.65),
    'Aoba':(7.81,8.07,2,79,'Whitewash','Sumi','Charcoal','parapet',-1,'slats',1.04),
    'Yuzu':(6.98,6.51,2,'Ochre',65,'BronzeFrame','Charcoal','mono',1,'grille',0),
    'Camellia':(9.21,12.62,2,'Whitewash','Whitewash',63,'OldTile','hip',0,'colonial',1.3),
    'Bluff':(9.44,13.84,2,'Kaolin','PaleBoard',64,'OldTile','gable',0,'porch',1.47),
    'College':(10.8,27.5,3,86,'Kaolin',71,'Charcoal','parapet',0,'faculty',0),
    'Consulate':(11.36,16.61,2,86,'Ochre',71,'ZincRoof','hip',0,'porch',1.295)
}
def fixtures(k):
    for name,m,tint,r,metal in [
        ('Sumi',99,(.039,.038,.036),.376,.49),('BronzeFrame',99,(.173,.118,.064),.402,.58),
        ('Aluminium',95,(.41,.437,.435),.341,.649),('CypressWall',69,(.648,.392,.192),.741,0),
        ('Kaolin',65,(1.195,1.126,1.019),.765,0),('Whitewash',65,(1.681,1.657,1.535),.785,0),
        ('PaleBoard',65,(1.212,1.433,1.287),.68,0),('Ochre',65,(1.79,1.319,.795),.773,0),
        ('Charcoal',82,(.05,.057,.06),.46,.28),('SlateGray',82,(.105,.15,.183),.414,.27),
        ('OldTile',82,(.364,.106,.054),.471,.16),('SeaTile',82,(.039,.157,.139),.325,.24),
        ('ZincRoof',82,(.128,.177,.186),.411,.59),('Hidden',99,(.022,.019,.016),.677,.1)]:
        k.palette(name,m,tint,r,metal)

class Facade:
    def __init__(self,m,o,a):
        self.m=m
        self.yaw=a
        self.x=axis(a)
        self.y=cross(Z,self.x)
        self.o=o
    def pt(self,x,y,z):
        return move(move(move(self.o,self.x,x),self.y,y),Z,z)
    def box(self,mat,x,y,z,d,w,h):
        self.m.box(mat,self.pt(x,y,z),(d,w,h),self.yaw)
    def tube(self,mat,a,b,r,n=8):
        self.m.tube(mat,self.pt(*a),self.pt(*b),r,n)
    def beam(self,mat,a,b,w,h=None):
        self.m.beam(mat,self.pt(*a),self.pt(*b),w,h)
    def glass(self,y,z,w,h,j):
        a=32+2*(j%71)
        self.m.face(68,[self.pt(-.117,y+w*du,z+h*dv)for du,dv in ((-.5,-.5),(.5,-.5),(.5,.5),(-.5,.5))],
                    self.x,[(a,0),(a+1,0),(a+1,1),(a,1)])
    def opening(self,y,z,w,h,frame,j,style='plain'):
        colonial=style in ('porch','colonial','faculty')
        s=.068 if colonial else .048
        self.glass(y,z,w,h,j)
        for sign in (-1,1):
            self.box(frame,-.052,y+sign*(w/2-s/2),z,.143,s,h)
            self.box(frame,-.043,y,z+sign*(h/2-s/2),.142,w,s)
            self.box(66,-.102,y+sign*(w/2-s-.009),z,.024,.014,h-s*2)
            if colonial:
                self.box(71,.026,y+sign*(w/2+.051),z,.066,.105,h+.13)
                self.box(71,.031,y,z+sign*(h/2+.049),.097,w+.334,.098)
                self.box(77,.054,y,z+h/2+.128,.155,w+.457,.059)
        self.box(77 if colonial else 95,.027,y,z-h/2-.035,.22,w+.205,.056)
        if w>.86:
            self.box(frame,-.068,y-.015,z,.074,.042,h)
            self.box(frame,-.031,y+.016,z,.073,.032,h)
        if colonial:
            for sign in (-1,1):
                self.box(frame,-.092,y+sign*w*.263,z,.042,.028,h)
            for dz in (-.26,0,.26):
                self.box(frame,-.084,y,z+dz*h,.043,w,.031)
            if style!='faculty' and j%3!=0:
                for sign in [-1,1]:
                    off=y+sign*(w*.5+.313)
                    self.box(frame,.049,off,z,.079,.365,h+.129)
                    for i in range(13):
                        self.box(66,.091,off,z+h*(i/14-.43),.018,.283,.026)
        elif j%4!=1:
            self.box(frame,-.067,y,z+h*.258,.056,w,.032)
        if (j%3==1 or style=='timber') and not colonial:
            self.box(frame,.139,y,z+h/2+.094,.341,w+.326,.041)
            for d in (-1,1):self.beam(frame,(.012,y+.43*w*d,z+h/2-.175),(.24,y+.43*w*d,z+h/2+.07),.023)
        if h<1 or (j%5==0 and not colonial):
            self.box(frame,.051,y,z-h/2+.12,.07,w+.101,.034)
            self.box(frame,.051,y,z+h*.08,.07,w+.101,.034)
            n=max(3,ceil(w/.14))
            for i in range(n):
                self.box(frame,.055,y+w*((i+.5)/n-.5),z-h*.203,.019,.019,h*.58-.1)
    def door(self,y,z,w,h,j,frame,colonial):
        self.box(69,-.096,y,z,.063,w,h)
        for s in (-1,1):
            self.box(frame,-.023,y+s*(w*.5-.044),z,.199,.088,h)
        self.box(frame,.013,y,z+h*.5-.054,.184,w,.108)
        for i in range(1,10):
            self.box(147,-.059,y+(i/10-.5)*w,z,.014,.012,h-.125)
        if colonial:
            for i in range(3):
                self.box(84,-.038,y+(i-1)*.252,z+.49,.037,.216,.794)
            for i in range(2):
                self.box(69,-.035,y+(i*2-1)*.221,z-.481,.042,.388,.617)
        else:self.box(84,-.042,y-.27,z+.148,.021,.217,1.56)
        self.tube(118,(.012,y+.31,z-.317),(.012,y+.31,z+.179),.016)
        for a in (-.317,.179):self.tube(95,(-.073,y+.31,z+a),(.016,y+.31,z+a),.013)
        self.box(77,.202,y,z-h*.5-.043,.667,w+.373,.102)
        self.box(frame,.341,y,z+h*.5+.166,.787,w+.719,.081)
        self.box(81,.272,y,z+h*.5+.11,.213,.063,.026)
        self.box(99,.038,y-.764,z+.167,.082,.138,.235)
        self.box('Hidden',.082,y-.764,z+.231,.013,.119,.084)
    def room(self,w,height,wall,style,frame,entry,balcony,idx,side,plain):
        pad=.18
        if entry:
            ww,hh=1.16,2.309
            a=.196
        elif balcony:
            ww,hh=min(w-.419,2.14),2.097
            a=.184
        elif side and idx%3==1:
            ww,hh=min(.876,w-.474),.813
            a=1.348
        else:
            ww=min(w-.64,1.448 if style in ['porch','colonial'] else 1.799)
            hh=1.589 if style in ['porch','colonial','faculty'] else 1.352
            a=.83
        self.box(wall,-.097,0,a/2,.194,w,a)
        self.box(wall,-.097,0,(a+hh+height)*.5,.194,w,height-a-hh)
        for s in (-1,1):
            self.box(wall,-.097,s*(w+ww)/4,a+hh/2,.194,(w-ww)/2,hh)
        if entry:self.door(0,a+hh/2,ww,hh,idx,frame,style in ['colonial','porch','faculty'])
        else:self.opening(0,a+hh/2,ww,hh,frame,idx,style)
        if plain:
            for j in range(1,round(height/.174)):
                z=j*.174
                if a<z<a+hh:
                    for s in (-1,1):
                        self.box(wall,.001,s*(w+ww)/4,z,.019,(w-ww)/2,.022)
                else:self.box(wall,.001,0,z,.019,w,.022)
        elif wall=='CypressWall':
            for j in range(13):
                y=w*((j+.5)/13-.5)
                if abs(y)<ww/2:continue
                self.box(69,.012,y,height*.5,.044,.035,height)
    def balcony(self,offset,length,projection,finish,style,frame):
        self.box(79,projection*.5,offset,.001,projection+.18,length+.16,.162)
        self.box(77,projection*.5,offset,.096,projection+.157,length+.186,.029)
        self.box(frame,projection+.069,offset,1.177,.067,length+.174,.059)
        if style in ('slats','solid'):
            self.box(finish,projection,offset,.57,.177,length+.157,.927)
            self.box(77,projection,offset,1.048,.218,length+.214,.046)
            if style=='slats':
                for j in range(ceil(length/.111)):
                    self.box(69,projection+.106,offset-length*.5+.111*j,.076,.047,.054,1.27)
        else:
            bars=ceil(length/.116)
            self.box(frame,projection+.064,offset,.193,.058,length,.05)
            for j in range(bars+1):
                self.box(frame,projection+.064,offset+(j/bars-.5)*length,.665,.026,.022,1.)
            if style=='timber':
                self.box(69,projection+.086,offset,.911,.07,length+.128,.078)
        for s in [-1,1]:
            y=offset+s*length*.5
            self.box(frame,projection+.049,y,.626,.066,.066,1.127)
            self.box(frame,projection*.5,y,1.177,projection+.127,.062,.051)
            for i in range(1,9):self.box(frame,projection*i/9,y,.642,.027,.024,1.005)
            if style=='colonial':
                self.box(71,projection-.014,y,-1.541,.216,.216,3.038)
                self.box(77,projection-.014,y,-.275,.293,.293,.38)
            else:
                self.beam(frame,(.034,y,-.412),(projection*.67,y,-.058),.061)
        if style=='timber':
            for s in [-1,1]:self.beam(frame,(.06,offset+s*length*.41,1.713),(.561,offset+s*length*.41,1.808),.045)
            self.tube(95,(.56,offset-length*.474,1.823),(.56,offset+length*.474,1.823),.016)
    def equipment(self,w,style,frame,seed):
        for i in (-1,1):
            y=i*(w/2-.192)
            self.tube(frame,(.084,y,-.251),(.084,y,-.776),.042)
            self.tube(frame,(.081,y,-.25),(.362,y,-.051),.042)
        a=.25
        self.box(73,a,0,-2.378,.361,.844,.589)
        self.box(79,a,0,-2.711,.31,.717,.092)
        self.tube(70,(a+.166,-.109,-2.38),(a+.186,-.109,-2.38),.221,20)
        for j in range(14):
            self.box(95,a+.194,-.109,-2.571+j*.029,.014,.413,.009)
        for s in [-1,1]:self.box(118,a+.203,-.109+s*.105,-2.38,.018,.013,.392)
        self.tube(71,(a,.4,-2.312),(.072,.61,-2.25),.029)
        self.tube(71,(.072,.61,-2.25),(.072,.61,-1.23),.029)

def roof(m,d,w,h,kind,mat,plaster,trim):
    dx=d/2+.569
    dy=w/2+.522
    if kind=='parapet':
        m.box(79,(0,0,h), (d+.15,w+.15,.17))
        for s in (-1,1):
            for layer,z,thick,dep in [(plaster,.244,.391,.172),(mat,.473,.072,.223)]:
                m.box(layer,(s*(d*.5-.069),0,h+z),(dep,w,thick))
                m.box(layer,(0,s*(w*.5-.069),h+z),(d,dep,thick))
        for j in range(3):
            m.roundbox(95,(-d*.23+j*1.239,-w*.22,h+.321),(.95,.93,.524),.039,steps=2)
            m.tube(70,(-d*.23+j*1.239,-w*.22,h+.582),(-d*.23+j*1.239,-w*.22,h+.626),.38,24)
        return
    hip=kind=='hip'
    dz=1.851 if hip else (2.136 if kind=='gable' else 1.433)
    cut=min(dy-.31,dx*.76) if hip else 0.
    m.box(trim,(0,0,h-.042),(2*dx,2*dy,.117))
    m.box(mat,(0,0,h+.044),(2*dx+.024,2*dy+.025,.084))
    # Courses, hips, ridge rolls and gutter edges have their own silhouettes.
    h+=.092
    for s in [-1,1]:
        if kind=='mono' and s<0:continue
        lo1,lo2=(s*dx,-dy,h),(s*dx,dy,h)
        rx=-dx if kind=='mono' else 0.
        hi1,hi2=(rx,-dy+cut,h+dz),(rx,dy-cut,h+dz)
        m.face(mat,[lo1,lo2,hi2,hi1],Z)
        m.tube(99,lo1,lo2,.058,10)
        if kind=='mono':
            m.box(plaster,(-d*.5+.07,0,h+dz*.47),(.14,w,dz*.96))
        for i in range(1,15):
            a=i/15
            m.beam(mat,blend(lo1,hi1,a),blend(lo2,hi2,a),.054,.028)
        count=ceil(dy*2/(.187 if mat in ('OldTile','SeaTile') else .382))
        for i in range(count+1):
            a=i/count
            p=blend(lo1,lo2,a)
            q=blend(hi1,hi2,a)
            if mat in ('OldTile','SeaTile'):
                m.tube(mat,p,q,.047,7,.035)
                m.tube(mat,p,move(p,X,.028*s),.054,8)
            else:m.beam(mat,p,q,.022,.028)
        for a,b in ((lo1,hi1),(lo2,hi2)):
            m.beam(trim,move(a,Z,-.077),move(b,Z,-.077),.088,.155)
            m.tube(mat,a,b,.064,9)
    m.tube(mat,hi1,hi2,.117,12)
    for s in [-1,1]:
        peak=(rx,(dy-cut)*s,h+dz)
        if hip:
            a,b=(-dx,s*dy,h),(dx,s*dy,h)
            m.face(mat,[a,b,peak],Z)
            for j in range(1,14):
                m.beam(mat,blend(a,peak,j/14),blend(b,peak,j/14),.055,.033)
            for i in range(35):m.beam(mat,blend(a,b,(i+1)/36),peak,.028,.031)
            m.tube(99,a,b,.058)
        else:
            y=w*.5*s
            m.face(plaster,[(-dx,y,h-.085),(dx,y,h-.085),(rx,y,h+dz)],(0,s,0))
            for j in range(7):m.box(trim,(rx*.24,y+s*.022,h+.426+.062*j),(.749,.085,.042))
    for s in (-1,1):
        for t in (-1,1):
            a=(s*(d*.5+.081),t*(w*.5-.108),h-.456)
            b=(s*dx,t*(w*.5-.108),h-.064)
            m.tube(99,a,b,.042,10)
            m.tube(99,a,at(a,-.15),.042,10)
            for z in (.452,2.87,5.256):
                m.box(95,(a[0],a[1],z),(.152,.137,.044))

def dwelling(k,key):
    d,w,floors,wall,upper,frame,tiles,style,entry,balcony,step=homes[key]
    m=Mesh('House_'+key)
    h=3.165 if floors==2 else 3.016
    if key=='College':h=3.658
    rng=Random(751+sum(map(ord,key)))
    colonial=balcony in ('colonial','faculty','porch')
    m.box(79,(0,0,-.69),(d+.118,w+.117,1.608))
    for storey in range(floors):
        z=storey*h
        indent=step if storey==0 else 0
        fabric=wall if storey==0 else upper
        m.box(77 if colonial else 99,(-indent*.5,0,z+.076),(d-indent+.105,w+.092,.141))
        m.box(79,(-indent*.5,0,z+h-.094),(d-indent+.216,w+.216,.202))
        for a in (0,180,90,-90):
            facing=a==0
            back=a==180
            side=abs(a)==90
            span=w if not side else d-indent
            face=d/2-indent if facing else w/2 if side else d/2
            center=move((-indent*.5 if side else 0.,0.,z),axis(a),face)
            count=max(2,round(span/(3.13 if colonial else 2.843)))
            if facing and entry==0 and not count%2:count+=1
            div=span/count
            front=Facade(m,center,a)
            door=0 if entry<0 else count-1 if entry>0 else count//2
            for j in range(count):
                subframe=Facade(m,front.pt(0,(j+.5-count/2)*div,0),a)
                outer=storey>0 and facing and j!=door and balcony!='faculty' and (not colonial or balcony=='colonial')
                subframe.room(div,h,fabric,balcony,frame,(storey==0 and facing and j==door),outer,rng.randrange(40),side or back,key in ('Bluff','Nagi'))
            if facing and storey>0 and balcony not in ('porch','faculty'):
                span_balcony=(count-1)*div-.15 if not colonial else w-.21
                front.balcony(-entry*div*.5,span_balcony,.842 if colonial else .73,fabric,balcony,frame)
            if colonial:
                front.box(71,.081,0,h-.134,.209,span+.238,.203)
                front.box(77,.133,0,h-.287,.162,span+.263,.071)
                for i in (-1,1):
                    front.box(71,.068,i*(span*.5-.092),h/2,.147,.244,h)
            if (a==-90 or back) and storey==1:front.equipment(span,balcony,frame,storey)
    if step>.04:
        for i in (-1,1):
            p=(d/2-.112,i*(w*.5-.129),h/2)
            m.box(71 if colonial else wall,p,(.276,.297,h))
            m.box(77,at(p,.214),(.357,.379,.464))
    if balcony=='porch':
        for j in range(5):
            y=(j-2)*(w-.32)/4
            x=d/2-.142
            m.tube(71,(x,y,.12),(x,y,h-.13),.142,14,.113)
            for z in (.27,h-.286):
                m.box(77,(x,y,z),(.366,.368,.319))
        m.box(77,(d*.5-.451,0,.112),(2.112,w+.157,.244))
        m.box(77,(d*.5+.818,0,.034),(.551,w+.242,.098))
    roof(m,d,w,h*floors,style,tiles,upper,71 if colonial else frame)
    if key in ('Consulate','Kasumi','Camellia','Bluff'):
        at_chim=(-d*.216,-w*.286,h*floors+1.44)
        m.box(86,at_chim,(.816,.916,3.29))
        m.box(77,move(at_chim,Z,1.63),(.973,1.072,.15))
        for s in (-1,1):
            a=move(move(at_chim,Z,1.68),Y,.193*s)
            m.tube(99,a,move(a,Z,.331),.125,12)
    elif key!='College':
        ant=(-d*.21,w*.29,h*floors+(1.47 if style!='parapet' else .099))
        m.tube(99,move(ant,Z,-1.48),move(ant,Z,2.46),.023)
        m.tube(95,add(ant,(-.722,0,2.25)),add(ant,(.72,0,2.25)),.018)
        for i in range(9):
            p=add(ant,(.162*i-.61,0,2.251))
            m.tube(95,move(p,Y,-.242+i*.01),move(p,Y,.242-i*.01),.008,6)
    m.export(k)

def garage(k):
    m=Mesh('Garage')
    # Roof terrace above a single recessed parking bay, separate pedestrian stair and screen.
    for y in [-1.648,1.648]:
        m.box(79,(0,y,1.05),(5.85,.208,2.782))
        m.beam(77,(-2.91,y,2.496),(2.91,y,2.496),.247,.078)
        m.beam(159,(-2.91,y,3.47),(2.91,y,3.47),.047,.049)
        for i in range(29):
            m.box(159,(-2.79+i*.197,y,2.957),(.028,.028,1.035))
    m.box(79,(-2.803,0,1.037),(.219,3.235,2.78))
    m.box(79,(0,0,2.344),(5.888,3.564,.212))
    m.box(81,(1.23,0,2.221),(.583,.102,.033))
    m.box(163,(0,0,-.22),(5.769,3.258,.542))
    for y in [-1.384,1.384]:
        for z in [2.108,2.174,2.231]:
            m.box(95,(2.717,y,z),(.285,.132,.03))
    for i in range(17):
        x=2.846-((i+.5)*.31)
        z=(i+1)*2.442/17
        m.box(79,(x,2.281,z/2-.231),(.312,1.108,z+.462))
        m.box(163,(x,2.281,z),(.319,1.116,.032))
        if not i%4:m.tube(95,(x,2.761,z),(x,2.761,z+.861),.023)
    m.tube(95,(2.747,2.761,.97),(-2.246,2.761,3.277),.037,10)
    m.box(79,(-2.582,2.281,1.071),(.684,1.11,2.74))
    m.box(77,(2.878,0,2.512),(.151,3.409,.121))
    m.box(159,(2.872,0,3.47),(.057,3.409,.048))
    for i in range(26):m.box(159,(2.872,-1.574+i*.126,2.957),(.023,.023,1.035))
    m.collision=True
    m.export(k)

def houses(k):
    fixtures(k)
    for key in homes:dwelling(k,key)
    garage(k)
