from Fabricate import *
from Coachwork import line
from shapely import Polygon,Point,LineString,union_all,constrained_delaunay_triangles,get_parts,make_valid
from shapely.affinity import scale,translate,skew
from functools import lru_cache

letters={
 'A':'003960:1454','B':'00094968544404:044463615000','C':'6859190801105061',
 'D':'00094968615000','E':'69090060:0464','F':'000969:0464','G':'68591908011050616444',
 'H':'0009:6960:0464','I':'3930','J':'6961501002','K':'0900:6903:2560','L':'090060',
 'M':'0009346960','N':'00096069','O':'195968615010010819','P':'00095968655404',
 'Q':'195968625010010819:3360','R':'00095968655404:3460','S':'685919080614546361501001',
 'T':'0969:3930','U':'090110506169','V':'093069','W':'0910345069','X':'0960:0069',
 'Y':'093569:3530','Z':'09690060','+':'1454:3237','-':'0454','1':'163930',
 '2':'0719596865040060','3':'096934546361501001','6':'685919080110506163541403',
 '0':'195968615010010819',' ':''
}

@lru_cache(None)
def glyph(c,weight):
    lines=[]
    for run in letters[c].split(':'):
        pts=[(int(a),int(b)) for a,b in zip(run[::2],run[1::2])]
        if pts:lines.append(LineString(pts).buffer(weight,quad_segs=2,cap_style='square',join_style='bevel'))
    return union_all(lines)

def word(text,w,h,weight=.8,slant=0):
    items=[]
    cursor=0
    for c in text:
        x=glyph(c,weight)
        if c!=' ':
            items.append(translate(x,cursor-x.bounds[0]))
            cursor+=x.bounds[2]-x.bounds[0]+1.62
        else:cursor+=4.4
    shape=union_all(items)
    if slant:shape=skew(shape,xs=slant)
    a,b,c,d=shape.bounds
    shape=translate(shape,-.5*(a+c),-.5*(b+d))
    return scale(shape,w/(c-a),h/(d-b),origin=(0,0))

def print_on(m,paint,ink,project,n,step=.036):
    def draw(a,b,c):
        ab,bc,ca=dist(a,b),dist(b,c),dist(c,a)
        if max(ab,bc,ca)>step:
            if bc>ab and bc>=ca:a,b,c=b,c,a
            elif ca>ab and ca>bc:a,b,c=c,a,b
            p=((a[0]+b[0])*.5,(a[1]+b[1])*.5)
            draw(a,p,c)
            draw(p,b,c)
        else:
            m.face(paint,[project(*q)for q in [a,b,c]],n)
    if not ink.is_valid:ink=make_valid(ink)
    for triangle in get_parts(constrained_delaunay_triangles(ink)):
        draw(*list(triangle.exterior.coords)[:3])

def oval(x,y,a,b,n=12):
    return scale(Point(x,y).buffer(1,quad_segs=n),a,b)

def tyre(m,p,s,r,depth):
    normal=(0,s,0)
    for phase,title,w in [(0,'PIRELLI',.311),(pi,'P ZERO',.319),(.5*pi,'26',.066),(1.5*pi,'26',.066)]:
        def surface(u,v):
            a=phase+u/(r*.832)
            return add(p,(s*(r*.833+v)*sin(a),s*(depth+.0012),(r*.833+v)*cos(a)))
        print_on(m,'Ivory',word(title,w,.042 if w>.1 else .023,1.04,7.),surface,normal,.015)

def shell_badge(m,place,n,size):
    def draw(color,shape,z):
        print_on(m,color,scale(shape,size,size,origin=(0,0)),lambda x,y:move(place(x,y),n,z),n)
    fan=oval(0.,.03,.485,.481).union(Polygon([(-.47,-.09),(-.32,-.428),(-.077,-.428),(0.,-.47),(.077,-.428),(.32,-.428),(.47,-.09)]))
    draw('Ivory',fan.buffer(.029,quad_segs=3),.0009)
    draw('Rosso',fan,.002)
    field=fan.buffer(-.061)
    for i in range(-3,4):
        a=i*.328
        field=field.difference(Polygon([(0,-.366),(.949*sin(a-.033),-.366+.949*cos(a-.033)),(.949*sin(a+.033),-.366+.949*cos(a+.033))]))
    draw('Modena',field,.0035)

def hp(m,place,n,r):
    print_on(m,'Daylight',oval(0,0,r*1.05,r*1.05),place,n)
    print_on(m,'GPBlue',oval(0,0,r,r),lambda x,y:move(place(x,y),n,.0012),n)
    letters=union_all([LineString(pts).buffer(.102,cap_style='flat') for pts in [
        [(-.394,.856),(-.779,-.334)],[(-.557,.27),(-.262,.27),(-.191,.216),(-.382,-.34)],
        [(-.152,-.921),(.237,.282),(.566,.282),(.637,.193),(.459,-.324),(.056,-.324)]]])
    print_on(m,'Daylight',scale(letters,r,r,origin=(0,0)),lambda x,y:move(place(x,y),n,.0028),n)

def pods(m,s,sf,surface):
    n=(0,s,0)
    def f(u,v):
        a=asin(copysign(min(.999,abs(v/.192)**(1.39 if sf else 1.705)),v))
        return move(surface(-.394+s*u,a if s>0 else pi-a),n,.0036)
    if sf:
        shell_badge(m,lambda x,y:f(s*.504+x,y-.005),n,.229)
        print_on(m,'Daylight',word('UNICREDIT',.681,.089,.87,-1),lambda x,y:f(x-s*.022,y+.024),n)
        print_on(m,'Daylight',word('IBM',.143,.05,.94),lambda x,y:f(x-s*.542,y+.025),n)
        for a in [0,1]:
            print_on(m,'Ivory',word(('HP','DXC')[a],.074+.023*a,.037),lambda x,y:f(x-s*(.086-.19*a),y-.092),n)
    else:
        print_on(m,'Daylight',word('ORACLE',1.101,.147,.772),lambda x,y:f(x+s*.015,y+.008),n)
        print_on(m,'Daylight',word('RED BULL',.372,.045,.983),lambda x,y:f(x+s*.064,y-.121),n)
    for j in range(2):
        x0,x1=-.99,.211
        a=.143+.012*j
        band=Polygon([(x0,0),(x1,.071),(x1,.075),(x0,.003)])
        def pin(x,v):return f(s*x,v-a)
        print_on(m,'Ivory' if sf else ('Corsa' if j else 'Modena'),band,pin,n)

def cowling(m,s,sf,cover):
    n=(0,s,0)
    def place(x,v):
        a=asin(copysign(min(.996,abs(v/.224)**(1.19 if sf else 1.115)),v))
        return move(cover(x,a if s>0 else pi-a),n,.004)
    if sf:
        hp(m,lambda u,v:place(-.762+s*u,v+.024),n,.145)
        print_on(m,'Intake',word('FERRARI',.186,.032,.86,8),lambda x,y:place(-.495+s*x,y-.057),n)
    else:
        print_on(m,'Modena',oval(-.797,.032,.162,.16),place,n)
        bull=Polygon([
            (-1.418,.046),(-1.338,.035),(-1.265,.088),(-1.186,.106),(-1.093,.066),
            (-1.021,.057),(-.872,.086),(-.795,.128),(-.723,.119),(-.679,.095),
            (-.652,.051),(-.59,.05),(-.566,.037),(-.496,.067),(-.516,.031),(-.565,.008),
            (-.51,-.053),(-.518,-.086),(-.548,-.094),(-.592,-.064),(-.633,-.069),
            (-.647,-.117),(-.601,-.137),(-.6,-.151),(-.687,-.15),(-.704,-.113),
            (-.725,-.075),(-.76,-.072),(-.8,-.133),(-.865,-.139),(-.847,-.11),
            (-.822,-.106),(-.794,-.037),(-.918,-.012),(-1.046,-.026),(-1.148,-.013),
            (-1.241,-.045),(-1.306,-.038),(-1.384,-.099),(-1.445,-.095),(-1.402,-.056),
            (-1.322,-.016),(-1.276,.006),(-1.239,.039),(-1.305,.002),(-1.392,.008)])
        print_on(m,'Ivory',bull.buffer(.006,quad_segs=2),lambda x,y:move(place(x,y),n,.0021),n,.022)
        print_on(m,'Corsa',bull,lambda x,y:move(place(x,y),n,.0041),n,.023)
        print_on(m,'Modena',oval(-.592,-.006,.011,.006,5),lambda x,y:move(place(x,y),n,.0062),n)
        print_on(m,'Daylight',word('FORD',.119,.028,.81,11.),lambda x,y:place(-.446+s*x,y+.029),n)

def upper(m,sf,spine):
    def mount(x,y):
        alpha=acos(copysign(min(.993,abs(y)**1.62),y))
        return move(spine(x,alpha),Z,.003)
    def f(x,y):
        return mount(x,y/max(.093,spine(x,0)[1]))
    if sf:
        hp(m,lambda u,v:f(1.092-v,-u),Z,.107)
        shell_badge(m,lambda u,v:f(1.797-v,-u),Z,.164)
        print_on(m,'Ivory',word('FERRARI',.168,.033,.896),lambda u,v:f(2.028-v,-u),Z)
        for s in (-1,1):
            line(m,'Ivory',lambda t:mount(.68+1.595*t,s*(.858+.064*sin(pi*t))),.0035,38)
    else:
        print_on(m,'Daylight',word('ORACLE',.236,.039,.98),lambda u,v:f(.89-v,-u),Z)
        print_on(m,'Daylight',word('FORD',.167,.047,.8,12.),lambda u,v:f(1.119-v,-u),Z)
        for s in (-1,1):
            line(m,'Corsa',lambda t:mount(.611+1.158*t,s*(.924-.172*sin(pi*t))),.0041,41)
    print_on(m,'Daylight',word('16' if sf else '3',.181 if sf else .104,.228,1.13,10.),
             lambda u,v:f(1.411-v,-u),Z,.023)

def rear(m,sf,skin):
    # Top flap follows the wing's camber and sweep.
    def surface(x,z):
        return move(skin(-x/.553,.49+z/.171,1),Z,.0026)
    title='FERRARI' if sf else 'RED BULL'
    print_on(m,'Ivory',word(title,.795,.108,1.06,4.),surface,Z,.03)
    for s in (-1,1):
        n=(0,s,0)
        def end(u,v):return (-2.287+s*u+.022*v,s*.568,.884+v)
        if sf:hp(m,end,n,.095)
        else:print_on(m,'Ivory',word('ORACLE',.368,.049,.77),end,n)


def front(m,sf,skin):
    for s in (-1,1):
        def plane(x,y):
            return move(skin((s*.418-x)/.716,.497+y/.194,1),Z,.0036)
        if sf:
            hp(m,plane,Z,.076)
            for delta in [-.176,.176]:
                print_on(m,'Daylight',word('HP',.105,.043,.91,9.),lambda x,y:plane(x+delta,y),Z)
        else:
            print_on(m,'Daylight',word('ORACLE',.412,.082,.959),plane,Z)
        out=(0,s,0)
        def edge(x,z):
            u=(2.467-x)/.515
            return (x,s*(.7+.016*u),z)
        print_on(m,'Ivory',word('HP' if sf else 'FORD',.181,.055,1.,8.),
                 lambda x,y:edge(2.071+s*x,.296+y),out)

def badge(m,kind,c,normal,vertical):
    name={'Supra':'GR','GTB':'GTB','Kei':'K','Hybrid':'H','Touring':'T','Grand':'G'}[kind]
    def f(x,y):
        return add(move(c,Y,x),mul(vertical,y))
    if kind=='GTB':
        print_on(m,'Seal',word('GTB',.036,.011,.936,9),f,normal)
    elif kind=='Supra':
        print_on(m,'Seal',Polygon([(-.022,-.012),(.022,-.012),(.022,.012),(-.022,.012)]),f,normal)
        print_on(m,'Corsa',Polygon([(.002,-.012),(.022,-.012),(.022,.012),(-.004,.012)]),lambda x,y:move(f(x,y),normal,.00041),normal)
        print_on(m,'Ivory',word('GR',.035,.014,.967,9),lambda x,y:move(f(x,y),normal,.00072),normal)
    else:
        print_on(m,'Seal',word(name,.018,.025,1.07,9),f,normal)
