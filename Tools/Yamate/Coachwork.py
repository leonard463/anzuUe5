from Fabricate import *

def grid(m,material,fx,us,vs,hint):
    # A bivariate panel with normals from its own tangents preserves the crease at the panel below.
    rows=[[fx(u,v) for v in vs] for u in us]
    ns=[]
    for i,row in enumerate(rows):
        line=[]
        for j,p in enumerate(row):
            du=sub(rows[min(i+1,len(us)-1)][j],rows[max(i-1,0)][j])
            dv=sub(row[min(j+1,len(vs)-1)],row[max(j-1,0)])
            n=unit(cross(du,dv))
            aim=hint(us[i],vs[j]) if callable(hint) else hint
            if dot(n,aim)<0:n=mul(n,-1.)
            if dot(n,n)<.1:n=unit(aim)
            line.append(n)
        ns.append(line)
    for i in range(len(us)-1):
        for j in range(len(vs)-1):
            a=[(i,j),(i+1,j),(i+1,j+1),(i,j+1)]
            pts=[rows[x][y] for x,y in a]
            normal=[ns[x][y]for x,y in a]
            m.face(material,pts,add(normal[0],normal[2]),normals=normal)

def steps(n,a=0.,b=1.):
    return [lin(a,b,j/n)for j in range(n+1)]

def line(m,mat,fn,r,n=22,sides=6,loop=False):
    pts=[fn(t)for t in steps(n)]
    rays=[]
    for j,p in enumerate(pts):
        d=unit(sub(pts[j+1 if j<n else 1 if loop else j],pts[j-1 if j>0 else n-1 if loop else 0]))
        if not rays:a,b=around(d)
        else:
            prev=rays[-1][0]
            a=unit(move(prev,d,-dot(d,prev)))
            b=cross(d,a)
        rays.append([add(mul(a,cos(u)),mul(b,sin(u))) for u in steps(sides,0,tau)[:-1]])
    if loop:rays[-1]=rays[0]
    rings=[[move(p,v,r) for v in ring]for p,ring in zip(pts,rays)]
    for i in range(n):
        for j in range(sides):
            a=(j+1)%sides
            m.face(mat,[rings[i][j],rings[i][a],rings[i+1][a],rings[i+1][j]],rays[i][j],
                   normals=[rays[i][j],rays[i][a],rays[i+1][a],rays[i+1][j]])

def signed_power(t,n):
    return copysign(abs(t)**n,t)

class End:
    def __init__(self,mesh,kind,sign,length,axle,radius,wide,belt,body,section):
        self.m=mesh
        self.e=sign
        self.axis=(sign,0,0)
        self.kind=kind
        self.body=body
        # The nose, bumper lip and tail are full sections with a tangent return at each wing.
        self.nose=length*.5
        self.depth=min(self.nose-sign*axle-radius-.017,
              {'Hybrid':.491,'Touring':.446,'Grand':.454,'Kei':.117}[kind] if sign>0 else .43)
        self.join=sign*(self.nose-self.depth)
        self.w=wide(self.join)
        self.height=belt(self.join)
        self.hc={'Hybrid':.691,'Touring':.743,'Grand':1.018,'Kei':.953}[kind] if sign>0 else {
                  'Hybrid':.947,'Touring':.918,'Grand':1.038,'Kei':.93}[kind]
        self.power=({'Hybrid':2.02,'Touring':2.24,'Grand':2.61,'Kei':1.78}[kind] if sign>0 else 2.92)
        self.section=section
        self.floor=.157 if sign>0 else .186
        self.skirt=.174 if sign>0 else .184
        self.heights=[0.,.041,.088,.147,.224,.32,.40,.49,.58,.67,.746,.813,.867,.909,.951,.977,1.]
        self.q=[sin(a) for a in steps(56,-pi*.5,pi*.5)]
    def bend(self,q):
        return max(0.,1.-abs(q)**self.power)**(1/self.power)
    def crest(self,q):
        return lin(self.height,self.hc,self.bend(q)**1.83)+.019*sin(pi*q)**2
    def cap(self,q,t):
        b=self.bend(q)
        top=self.crest(q)
        z=lin(lin(self.skirt,self.floor,b),top,t)
        d=[.0,.01,.017,.022] if self.kind=='Kei' else [.02,.031,.05,.07]
        retreat=d[2]*(1-t)**7+d[2]*t**6
        retreat+=d[0]*exp(-((t-.31)/.142)**2)-.008*exp(-((t-.545)/.21)**2)
        if self.e<0:retreat+=d[0]*exp(-((t-.8)/.273)**2)
        return (self.join+self.e*b*(self.depth-retreat),self.w*q*self.section(t),z)
    def point(self,y,z,gap=.0):
        t=sat((z-self.floor)/(self.hc-self.floor))
        for _ in range(4):
            q=max(-.997,min(.997,y/(self.w*self.section(t))))
            lo=lin(self.skirt,self.floor,self.bend(q))
            t=sat((z-lo)/(self.crest(q)-lo))
        p=self.cap(q,t)
        return (p[0]+gap*self.e,y,z)
    def surface(self):
        grid(self.m,self.body,self.cap,self.q,self.heights,lambda q,t:(self.e,q,.21*t))
        grid(self.m,'Vinyl',lambda q,v:blend(self.cap(q,0),(self.join,q*self.w*.792,self.floor+.042),v),
             self.q,steps(2),(0,0,-1))
        line(self.m,'Vinyl',lambda u:move(self.cap(lin(-.987,.987,u),.021),self.axis,.006),.018,36)
        if self.kind!='Kei':
            line(self.m,'Alloy' if self.kind in ('Grand','Touring') else 'Vinyl',
                 lambda u:move(self.cap(lin(-.944,.944,u),.056),self.axis,.004),.005,38)
    def outline(self,mat,fn,r=.007,offset=.024,n=36):
        line(self.m,mat,lambda u:self.point(*fn(u),offset),r,n,6,True)
    def patch(self,fn,material='Intake',rim='Seal',thick=.008,front=.014,depth=.024,n=40):
        # Sweep rings around the local center so grids follow the bumper down to the lower return.
        xy=[fn(i/n) for i in range(n)]
        cy=sum(a for a,b in xy)/n
        cz=sum(b for a,b in xy)/n
        prev=None
        for t,d in [(.035,front),(.16,front),(.33,front),(.51,front),(.68,front),(.82,front),(.94,front),(.975,depth),(1.,depth),(.998,-.002)]:
            pts=[self.point(lin(cy,y,t),lin(cz,z,t),d)for y,z in xy]
            if prev:self.m.stitch(rim if t>=.975 else material,prev,pts,self.axis,True)
            else:self.m.face(material,pts,self.axis)
            prev=pts
        if thick:self.outline(rim,fn,thick,depth,n)
    def surround(self,y,z,w,h,order=3.7,taper=0,skew=0,**opts):
        def f(u):
            c,s=signed_power(cos(tau*u),2./order),signed_power(sin(tau*u),2./order)
            return y+w*c*(1.+taper*s)+s*skew,z+h*s
        self.patch(f,**opts)
        return f
    def rule(self,material,y0,y1,z0,z1,r,offset=.024,n=16):
        line(self.m,material,lambda u:self.point(lin(y0,y1,u),lin(z0,z1,u),offset),r,n)
    def lamp(self,s,keys,diameter):
        # Sample the lower and upper edges of one swept headlamp independently.
        def ramp(t):
            i=min(len(keys)-2,int(t*(len(keys)-1)))
            d=t*(len(keys)-1)-i
            return [lin(a,b,d)for a,b in zip(keys[i],keys[i+1])]
        def edge(u,v):
            y,lo,hi=ramp(u)
            return s*y,lin(lo,hi,v)
        self.patch(lambda a:edge(2*a if a<.5 else 2-2*a,0 if a<.5 else 1),
                   'Graphite' if self.e>0 else 'Ruby','Seal',.0044,.012,.019,56)
        if self.e>0:
            n={'Hybrid':2,'Touring':2,'Grand':3,'Kei':1}[self.kind]
            for j in range(n):
                u=.509+(j-(n-1)*.5)*.162
                y,z=edge(u,.486)
                radius=min(diameter,.39*(ramp(u)[2]-ramp(u)[1]))
                self.projector(y,z,radius,s)
            if self.kind=='Hybrid':
                line(self.m,'Daylight',lambda a:self.point(*edge(.25+a*.654,.864),.036),.007,21)
                line(self.m,'Daylight',lambda a:self.point(*edge(.904-.14*a,.864-.672*a),.036),.007,7)
                line(self.m,'Daylight',lambda a:self.point(*edge(.764-.639*a,.192),.034),.0041,15)
            else:
                line(self.m,'Daylight',lambda a:self.point(*edge(.13+a*.781,.825),.034),.008,25)
                line(self.m,'Daylight',lambda a:self.point(*edge(.13-a*.062,.825-a*.497),.034),.007,6)
                if self.kind=='Grand':line(self.m,'Alloy',lambda a:self.point(*edge(.19+a*.65,.122),.031),.008,18)
            line(self.m,'Amber',lambda a:self.point(*edge(.804+.079*a,.35),.027),.0057,7)
        else:
            for j in (.21,.77):
                line(self.m,'RedLens',lambda a:self.point(*edge(.062+.874*a,j),.025),.0098,18)
            line(self.m,'Lens',lambda a:self.point(*edge(.61+.27*a,.445),.028),.008,8)
    def projector(self,y,z,r,s):
        p=self.point(y,z,.018)
        normal=unit(sub(self.point(y+.003,z),self.point(y-.003,z)))
        n=unit(cross(normal,Z))
        if self.e<0:n=mul(n,-1)
        for m,a,b,r0,r1 in [('Alloy',-.009,.008,1.,.941),('Seal',.008,.011,.88,.86),('Lens',.011,.015,.787,.682),
                             ('Wind',.015,.022,.621,.457),('Daylight',.022,.024,.23,.18)]:
            self.m.tube(m,move(p,n,a),move(p,n,b),r*r0,20,r2=r*r1)
    def pattern(self,cy,cz,w,h,spacing=.039):
        for j in range(-int(h/spacing),int(h/spacing)+1):
            z=cz+j*spacing
            half=w*(1.-(abs(z-cz)/h)**3)**(1./3.)
            for i in range(-int(half/spacing),int(half/spacing)+1):
                y=cy+(i+.5*(j%2))*spacing
                if abs(y)>half:continue
                p=self.point(y,z,.022)
                s=spacing*.236
                self.m.face('Alloy',[(p[0],y,z-s),(p[0]+.003,y+s,z),(p[0],y,z+s),(p[0]+.003,y-s,z)],self.axis)


    def fascia(self,number,reg):
        m=self.m
        kei=self.kind=='Kei'
        self.surface()
        if self.e<0:
            high=self.kind in ('Grand','Kei')
            if high:
                for s in (-1,1):
                    self.surround(.593*s if kei else .734*s,.678 if kei else .781,.063 if kei else .081,.196,3.1,
                                  material='Ruby',rim='RedLens',front=.013,depth=.02)
                    for j in range(4):
                        y=.587 if kei else .721
                        z=.566+.052*j+(0 if kei else .096)
                        self.rule('Lens' if j==2 else 'RedLens',s*(y-.037),s*(y+.046),z,z+.006,.016,.025,5)
            for s in (-1,1):
                top=.791 if kei else .843 if high else .78
                start=.222 if high else .277
                end=(.669 if kei else .839 if high else .793)
                self.lamp(s,[(start,top,top),(.343,top-.071,top+.023),(.515,top-.076,top+.037),
                             (end-.118,top-.072,top+.044),(end-.053,top-.059,top+.032),(end,top+.026,top+.026)],.029)
                self.surround(s*(.522 if kei else .594),.281,.082,.017,3.3,material='RedLens',rim='Ruby',thick=.003)
                if self.kind=='Touring':
                    self.surround(s*.535,.239,.102,.041,3.5,material='Intake',rim='Alloy',thick=.008)
            if self.kind=='Hybrid' or high:
                self.rule('Ruby',-.615,.615,top+.011,top+.011,.018,.021,24)
            self.rule('Alloy',-.438,.438,.654,.654,.011,.014)
            z=.519 if high else .432
            self.surround(0,z,.239,.106,4.22,material='Seal',rim=self.body,thick=.009,front=.007,depth=.014)
            number(m,self.point(0,z,.036)[0],z,-1,reg,kei)
            return
        if self.kind=='Hybrid':
            self.surround(0,.294,.609,.088,3.69,-.124,material='Intake',rim='Graphite',thick=.011)
            for j in range(4):
                z=.246+j*.036
                self.rule('Seal',-.536,.536,z,z,.006,.021,17)
            self.surround(0,.568,.446,.035,4.4,material='Intake',rim='Seal',thick=.0042)
            for s in [-1,1]:
                self.lamp(s,[(.285,.548,.548),(.398,.544,.599),(.51,.537,.628),(.621,.559,.66),(.727,.607,.718),
                             (.77,.669,.735),(.792,.737,.737)],.026)
                self.surround(.717*s,.278,.044,.083,2.84,-.33,-.028*s,material='Intake',rim='Seal',thick=.006)
                self.rule('Lens',.69*s,.738*s,.288,.291,.008,.028,6)
                self.rule('Graphite',s*.501,s*.732,.208,.226,.022,.017,12)
            zplate=.426
            badge=.637
        elif self.kind=='Touring':
            self.surround(0,.567,.447,.137,3.417,-.092,material='Intake',rim='Alloy',thick=.009,n=76)
            self.pattern(0,.567,.414,.112,.033)
            self.rule('Alloy',-.435,.435,.57,.57,.014,.034,23)
            self.surround(0,.239,.495,.059,3.28,-.061,material='Intake',rim='Graphite',thick=.007)
            self.rule('Seal',-.425,.425,.239,.239,.009)
            for s in [-1,1]:
                self.lamp(s,[(.433,.658,.658),(.486,.584,.697),(.571,.569,.724),(.679,.58,.754),
                             (.735,.61,.762),(.793,.685,.76),(.817,.739,.739)],.041)
                self.surround(.622*s,.336,.144,.083,3.06,-.044,-.031*s,material='Intake',rim='Seal',thick=.009)
                for i in range(3):self.rule('Graphite',.522*s,.729*s,.294+.037*i,.307+.037*i,.008,.026,12)
                line(m,self.body,lambda t:self.point(s*lin(.352,.753,t),.319-.093*sin(pi*.66*t),.037),.018,21)
            zplate=.36
            badge=.575
            c=self.point(0,badge,.039)
            m.tube('Alloy',c,move(c,X,.011),.109,40)
            m.tube('Graphite',move(c,X,.011),move(c,X,.013),.098,40)
            for j in range(3):
                d=tau*j/3
                a=(0,sin(d),cos(d))
                b=(0,.013*cos(d),-.013*sin(d))
                for s in [-1,1]:
                    m.face('Alloy',[move(add(c,mul(b,s)),X,.015),move(move(c,a,.099),X,.017),move(c,X,.027)],X)
        elif self.kind=='Grand':
            self.surround(0,.601,.575,.358,4.64,.141,material='Intake',rim='Graphite',thick=.013,n=84)
            # Each polished block intersects the next course off-center, tapering into the valance.
            for j in range(7):
                z=.339+j*.09
                half=.436+.081*j/6
                n=5+j%2
                for s in (-1,1):
                    for a in range(n):
                        y0=half*a/n+.003
                        y1=half*(a+1)/n-.004
                        def cell(u,v):
                            y=lin(y0,y1,u)+v*.009
                            return self.point(s*y,z+(v-.5)*.072+.035*(y/.611)**2,.022+.008*sin(pi*v))
                        grid(m,'Titanium' if j!=0 else 'Graphite',cell,steps(3),steps(3),X)
                        line(m,'Alloy',lambda u:cell(u,.979),.004,3)
                if j in (1,3,5):self.rule('Alloy',-.241,.241,z-.037,z-.037,.0048,.028,9)
            for s in [-1,1]:
                self.lamp(s,[(.495,.86,.86),(.555,.819,.935),(.638,.818,.938),(.732,.831,.945),(.816,.886,.95),(.844,.948,.948)],.029)
                self.surround(.711*s,.462,.038,.137,2.51,-.14,.048*s,material='Intake',rim='Graphite',thick=.009)
                self.rule('Alloy',.68*s,.781*s,.313,.602,.012,.036,12)
                self.rule('Lens',.661*s,.721*s,.371,.496,.011,.035,8)
            zplate=.425
            badge=.821
        else:
            self.surround(0,.309,.535,.106,4.81,material='Seal',rim='Graphite',thick=.014)
            self.rule('Intake',-.494,.493,.309,.309,.051,.019)
            self.surround(0,.556,.336,.032,4.44,material='Intake',rim='Seal',thick=.006)
            self.surround(0,.755,.336,.088,3.61,material='Graphite',rim='Alloy',thick=.007)
            self.pattern(0,.757,.316,.075,.022)
            for s in [-1,1]:
                y=.482*s
                self.surround(y,.763,.141,.108,4.23,material='Graphite',rim='Seal',thick=.007)
                self.projector(y,.758,.087,s)
                line(m,'Daylight',lambda t:self.point(y+.085*cos(t*tau),.758+.084*sin(t*tau),.027),.008,32,6,True)
                self.rule('Alloy',s*.36,s*.602,.845,.854,.007,.028,12)
            zplate=.328
            badge=.76
        if self.kind!='Touring':
            y,z=0.,badge
            def oval(u,w=.057,h=.035):
                return y+w*cos(tau*u),z+h*sin(tau*u)
            self.patch(oval,'Graphite','Alloy',.004,.03,.036,26)
            if not kei:
                self.outline('Alloy',lambda a:oval(a,.015,.032),.0031,.04,18)
                self.outline('Alloy',lambda a:(.041*cos(a*tau),z+.013+.012*sin(a*tau)),.0027,.04,22)
            else:
                for s in [-1,1]:self.rule('Alloy',s*.024,s*.028,z-.027,z+.029,.005,.045,4)
                self.rule('Alloy',-.029,.029,z,z,.005,.045,4)
        number(m,self.point(0,zplate,.049)[0],zplate,1,reg,kei)
