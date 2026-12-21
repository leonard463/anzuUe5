from Fabricate import *
import numpy as np
import shapely as sh
from shapely import LineString as Line, Polygon, Point, box as rect
from shapely.ops import unary_union
from functools import lru_cache

# Authored in metres in engine space. Shared frontiers are snapped before triangulation.
coast=[(-469,-37),(-429,-36),(-369,-39),(-334,-28),(-299,-24),(-237,-27),(-188,-17),(-146,1.8),
       (-119,4.7),(-91,6.4),(-70,7.3),(-55,6.8),(-42,5.5),(-26,3.1),(-14,1.86),(-11,1.12)]
coast+=[(i,round(sqrt(35.22**2-i*i)-33.08,3)) for i in range(-10,22)]
coast+=[(24,-4.08),(29,-2.65),(37,-1.45),(47,.68),(55,1.69),(64,1.43),(77,-1.12),(91,-7.32),(108,-18)]
outline=coast+[(114,-54),(126,-99),(102,-152),(106,-205),(89,-253),(78,-323),(67,-377),(37,-414),(-62,-418),(-117,-407),(-162,-378),(-162,-312),(-180,-220),(-204,-184),(-258,-173),(-315,-189),(-376,-196),(-445,-171),(-479,-140),(-487,-81)]
site=Polygon(outline)
church_plate=[(-50,.677),(-48.38,.677),(-47.48,.672),(-46.58,.661),(-45.68,.641),(-44.78,.612),(-43.88,.572),(-42.98,.521),(-42.08,.456),(-41.18,.378),(-40.28,.284),(-39.38,.173),(-38.48,.048),(-37.58,-.088),(-36.68,-.229),(-35.78,-.368),(-34.88,-.5),(-33.98,-.619),(-33.08,-.72),(-32.18,-.796),(-31.28,-.842),(-30.5,-.853)]
def chapel(x):
    if x<=-48.38:return .677
    if x>=-30.5:return -.853
    for (a,z),(b,q) in zip(church_plate,church_plate[1:]):
        if x<=b:return lin(z,q,(x-a)/(b-a))
    return -.853

def garden_grade(x,y):
    p=chapel(x)
    p=lin(p,-.866,ease(-17.,-8.,x))
    # Level the ornamental pool and the belvedere landings.
    p+=ease(24,38,x)*(-.18*ease(-41,-28,y)+.095*ease(-28,-9,y))
    p+=ease(57,80,x)*(.81*ease(-30.,-9.,y)-.93*ease(-25.,-47.,y))
    return lin(-.718,p,ease(-55.4,-43.,y))

def post_surface(x,y):
    # Coin parking is an independent crossfall, not the continuation of the hill.
    # 1.4% longitudinal fall and 0.65% drainage across the stall.
    return -7.912+.014*(y+284.28)+.0065*(x+25.37)
def bluff_ramp(y):
    # Integrate the road gradient at the toe of the slope. Match both value
    # and derivative to the unmodified bus stop and the Motomachi crossing.
    def arc(at,span):
        d=max(0.,y-at)
        return d-span*.5 if d>=span else d*d/(2.*span)
    main=7.12/55.
    rise=(main*39.-.033*11.5)/26.
    return -7.92+.033*arc(-285.,3.)+(rise-.033)*arc(-276.,8.)+(main-rise)*arc(-249.,6.)

def apron_height(x,y):
    return .082*ease(-20.337,-22.512,x)*ease(-285.,-284.19,y)*ease(-273.02,-275.66,y)

def field(x,y):
    if y<=-285:
        return -7.92+.78*ease(25,66,x)*sin(.041*y)+ease(-105,-153,x)*1.85
    if y< -230:
        t=sat((-230-y)/55.)
        main=-.8-7.12*t
        rear=lin(-.8,-7.92,sat((-230-y)/45.19))
        merge=ease(-20.1,-26,x)*ease(-258,-275,y)
        h=lin(main,rear,merge)
        h+=(.78*sin(.041*y)*ease(25,66,x)+1.85*ease(-105,-153,x))*ease(-230,-285,y)
        if -32.5<x< -2.8 and y< -242.99:
            hill=bluff_ramp(y)
            side=ease(-266.,-272.,y)
            street=ease(lin(-25.6,-32.5,side),lin(-20.5,-30.01,side),x)*ease(-2.8,-7.8,x)*ease(-243.,-257.,y)
            h=lin(h,hill,street)
            # The mouth shares the exact road cross section right through the drain.
            # The driveway gains its height over 2.175 m instead of a kerb step.
            if x< -20.337:
                bay=ease(-285.,-284.19,y)*ease(-270.12,-275.66,y)*ease(-32.5,-30.01,x)*ease(-20.337,-22.512,x)
                h=lin(h,post_surface(x,y)-.082,bay)
            if x> -15.34:
                landing=ease(-15.34,-13.18,x)*ease(-2.8,-5.2,x)*ease(-269.1,-276.3,y)
                h=lin(h,-7.92+.006*max(0.,y+284.8),landing)
        return h
    # The school ridge and the western residential terraces rise independently.
    west=ease(-55,-153,x)
    ridge=west*(1.12*sin((x+145)*.033)+.72*sin((x+65)*.053)+1.8)
    ridge+=west*(1.13*sin((y+110)*.046)-.036*(y+103))
    east=ease(22,88,x)
    h=(ridge+east*(1.94*sin(.051*y)+.45*cos(.113*x)-.75))*ease(-231,-186,y)
    h+=.96*sin(.041*(y+61))*ease(-64,-94,y)*ease(-230,-196,y)*(1-west)*(1-east)
    h-=1.75*ease(-113,-157,x)*ease(-126,-177,y)*ease(-230,-195,y)
    return -.8+h*ease(-450,-376,x)*ease(-400,-376,x) if x< -376 else -.8+h

def grade(x,y):
    if x<-159 or y<=-60:
        return field(x,y)
    s=ease(-60,-44,y)*ease(-159,-104,x)
    return lin(field(x,y),garden_grade(x,y)-.082,s)
def level(x,y):
    if -23.<x< -20.3 and -284.34<=y<=-275.45:
        return grade(x,y)+apron_height(x,y)
    return grade(x,y)+.082

def smooth(points,res=6):
    pts=[tuple(p) for p in points]
    v=[pts[0]]
    for i in range(1,len(pts)-1):
        a,b,c=pts[i-1:i+2]
        enter=tuple(lin(x,y,.68) for x,y in zip(a,b))
        leave=tuple(lin(x,y,.32) for x,y in zip(b,c))
        for j in range(res+1):
            t=j/res
            v.append(tuple((1-t)**2*x+2*t*(1-t)*y+t*t*z for x,y,z in zip(enter,b,leave)))
    v.append(pts[-1])
    return Line(v)
def parts(g):
    if g.geom_type=='Polygon':
        if not g.is_empty and g.area>.000005:yield g
    elif hasattr(g,'geoms'):
        for item in g.geoms:yield from parts(item)
def paths(g):
    if g.geom_type in ('LineString','LinearRing'):
        if g.length>.002:yield g
    elif hasattr(g,'geoms'):
        for item in g.geoms:yield from paths(item)

def joined(values):
    return sh.union_all(list(values),grid_size=.001)
def clean(g):
    return sh.set_precision(sh.make_valid(g),.001)
def widened(g,r):
    return clean(g.buffer(r,quad_segs=5))
def parcel(p,a,d,w):
    n=axis(a)
    t=cross(Z,n)
    return Polygon([move(move(p,n,s*d*.5),t,k*w*.5)[:2] for s,k in [(-1,-1),(1,-1),(1,1),(-1,1)]])
def locate(line,u):
    xy=line.interpolate(min(line.length,max(0.,u)))
    a=line.interpolate(max(u-.12,0))
    b=line.interpolate(min(u+.12,line.length))
    d=unit((b.x-a.x,b.y-a.y,0.))
    return (xy.x,xy.y,0.),d,cross(Z,d)
def sections(line,step=1.9):
    pts=list(sh.segmentize(line,step).coords)
    for a,b in zip(pts,pts[1:]):
        if dist(a,b)>.001:yield a,b
def slope(point,fwd,height=level):
    t=cross(Z,fwd)
    def rise(n):return height(*move(point,n,.5)[:2])-height(*move(point,n,-.5)[:2])
    return degrees(atan(rise(fwd))),-degrees(atan(rise(t)))

def volume_wall(mesh,a,b,ha,hb,base_a,base_b,depth,m,cap=161,lip=.046):
    n=unit((b[1]-a[1],a[0]-b[0],0.))
    for side in [-1,1]:
        points=[move(at(p,h),n,side*depth/2) for p,h in [(a,base_a),(b,base_b),(b,hb),(a,ha)]]
        mesh.face(m,points,mul(n,side))
    for p,h,bottom,sign in [(a,ha,base_a,-1),(b,hb,base_b,1)]:
        mesh.face(m,[move(at(p,z),n,d*depth*.5)for d,z in ((1,h),(-1,h),(-1,bottom),(1,bottom))],mul(cross(Z,n),sign))
    if cap:mesh.beam(cap,at(a,ha),at(b,hb),depth+lip,.088)
    else:mesh.face(m,[move(at(p,z),n,s*depth*.5)for p,z,s in ((a,ha,1),(b,hb,1),(b,hb,-1),(a,ha,-1))],Z)

class Routes:
    def __init__(self,k):
        self.kit=k
        self.roads={}
        self.walks=[]
        self.trails=[]
        self.plazas=[]
        self.lots=[]
        self.beds=[]
        self.stone=[]
        self.earth=[]
        self.reserved=[]
        self.drive=[]
        self.machine=[]
        self.land=[]
        self.furniture=[]
        self.posts=[]
        self.patches=[]
        self.draw_roads()
    def road(self,key,pts,w,sidewalk=0,main=False):
        line=smooth(pts)
        self.roads[key]=(line,w/2,sidewalk,main)
        self.kit.roads.append([key,w,[[round(x,3),round(y,3)] for x,y in line.coords]])
    def draw_roads(self):
        # The bends around the school follow the contours. Every side street rejoins another.
        self.road('Bluff',[(-17.8625,-59.4),(-17.86,-78),(-20,-92),(-27,-109),(-29,-128),(-24,-146),(-8,-167),(-6,-184),(-15,-204),(-17.8625,-216),(-17.8625,-231),(-17.8625,-290)],4.46,2.04)
        self.road('HonDori',[(-448,-105),(-429,-90),(-404,-90),(-379,-76),(-353,-66),(-330,-66),(-296,-76),(-270,-100),(-243,-105),(-213,-95),(-193,-78),(-173,-74),(-136,-87),(-116,-88),(-93,-78),(-68,-63),(-42,-59.4),(-17.86,-59.4),(21,-59.4),(41,-61),(63,-66),(81,-79),(87,-99),(82,-124),(67,-139),(46,-144)],6.42,1.82,True)
        self.road('Motomachi',[(-128,-335),(-124,-314),(-111,-299),(-96,-290),(-75,-290),(-46,-290),(-17.86,-290),(13,-290),(32,-287),(46,-278),(54,-258),(41,-229),(44,-205),(57,-179),(57,-159),(46,-144), (29,-127),(23,-104),(6,-91),(-20,-91)],6.9,1.56,True)
        self.road('Omaru',[(-128,-335),(-112,-363),(-92,-381),(-66,-386),(-47,-368),(-46,-345),(-46,-313),(-46,-290)],4.66,.92)
        self.road('Minami',[(-46,-355),(-20,-374),(-1,-374),(19,-359),(21,-335),(13,-316),(-12,-311),(-17.86,-304),(-17.86,-290)],4.56,.37)
        self.road('Kaido',[(21,-334),(46,-314),(47,-279)],4.13,.23)
        self.road('Saka',[(-112,-300),(-105,-277),(-94,-252),(-105,-225),(-108,-201),(-100,-181),(-105,-147),(-125,-121),(-130,-104),(-122,-87)],4.74,.72)
        self.road('Garden',[(-98,-258),(-75,-255),(-65,-236),(-67,-205),(-55,-183),(-27,-172),(-7,-172)],4.2,.26)
        self.road('Hillside',[(-68,-290),(-65,-279),(-44,-269),(-42,-245),(-48,-224),(-42,-205),(-16,-201)],4.05,.24)
        self.road('Elm',[(-57,-62),(-65,-87),(-61,-110),(-50,-128),(-57,-147),(-82,-150),(-104,-145)],4.35,.45)
        self.road('Museums',[(-137,-87),(-149,-62),(-137,-44),(-123,-40),(-104,-48),(-92,-78)],4.07,.42)
        self.road('Mizuguchi',[(-50,-128),(-29,-128),(-7,-126),(17,-132),(30,-127)],4.15,.23)
        self.road('Azuma',[(54,-65),(49,-86),(53,-109),(46,-144)],4.25,.37)
        self.road('Hiyori',[(-8,-169),(19,-171),(29,-188),(25,-209),(28,-235),(41,-246),(49,-246)],4.08,.22)
        self.road('Seinan',[(-127,-115),(-155,-128),(-183,-125),(-213,-113),(-232,-102)],4.2,.46)
        self.road('Academy',[(-233,-102),(-244,-132),(-267,-145),(-295,-135),(-311,-108),(-305,-72)],4.54,.52)
        self.road('Tennis',[(-308,-117),(-342,-122),(-375,-137),(-403,-142),(-429,-127),(-448,-105)],4.31,.8)
        self.road('Cypress',[(-364,-132),(-352,-107),(-355,-66)],4.2,.47)
        # Pull street endpoints onto the closest crossing centreline before offsetting.
        for key,(ln,r,sw,major) in list(self.roads.items()):
            c=list(ln.coords)
            for j in (0,-1):
                p=Point(c[j])
                other=min((l for k,(l,*_) in self.roads.items() if k!=key),key=p.distance)
                gap=p.distance(other)
                if gap>7:raise ValueError((key,c[j],gap))
                if gap>.025:c[j]=other.interpolate(other.project(p)).coords[0]
            self.roads[key]=(Line(c),r,sw,major)
        self.kit.roads=[[key,r*2,[[round(x,3),round(y,3)] for x,y in ln.coords]]for key,(ln,r,_,_) in self.roads.items()]
        self.asphalt=joined(widened(l,r)for l,r,_,_ in self.roads.values())
        self.asphalt=widened(widened(self.asphalt,1.4),-1.4)
        self.gutter=widened(self.asphalt,.245)
        self.kerb=widened(self.asphalt,.425)
        self.verge=joined([self.kerb]+[widened(l,r+.28+s)for l,r,s,_ in self.roads.values()])
        self.verge=widened(widened(self.verge,1.68),-1.68)
        assert self.asphalt.geom_type=='Polygon' and site.contains(self.verge)
        self.reserve(self.verge)
    def reserve(self,*g):
        self.reserved.extend(g)
    def path(self,points,width,rounding=True):
        l=smooth(points,5) if rounding else Line(points)
        self.walks.append(widened(l,width/2))
        self.trails.append([[round(x,2),round(y,2)]for x,y in l.coords])
        return l
    def bed(self,region):
        self.beds.append(region)
    def plaza(self,g):
        self.plazas.append(g)
    def lamp(self,x,y,high=False):
        z=level(x,y)
        self.posts.append((x,y,z,high))
        self.furniture.append(Point(x,y).buffer(.49))
        self.kit.put('AvenueLantern' if high else 85,(x,y,z),range_m=227 if high else 180)
        self.kit.block((x,y,z+1.12),(.264,.264,2.276))
    def seat(self,x,y,yaw):
        h=level(x,y)
        f=axis(yaw)
        self.kit.put('SlatBench',(x,y,h),yaw,range_m=145,pitch=slope((x,y,0),f)[0],roll=slope((x,y,0),f)[1])
        self.kit.seats.append([x,y,round(h+.448,4),yaw])
        self.kit.block((x,y,h+.235),(.519,1.937,.463),yaw)
        self.kit.block(move((x,y,h+.602),f,-.254),(.115,1.94,.528),yaw)
        self.furniture.append(parcel((x,y,h),yaw,1.01,2.2))
    def vending(self,x,y,yaw,z=None):
        p=(x,y,level(x,y) if z is None else z)
        self.kit.put(83,p,yaw,range_m=192)
        self.kit.block(move(p,Z,.91),(.813,1.016,1.811),yaw)
        self.machine.append((p,yaw))
        self.furniture.append(parcel(move(p,axis(yaw),.59),yaw,2.56,1.75))
    def plant(self,index,p,scale=1,yaw=0,limit=65):
        self.kit.put('SM_Atelier_%04d'%index,p,yaw,scale,limit)
    def tree(self,x,y,s,angle=0,cherry=False,far=False):
        p=(x,y,level(x,y)-.074*s)
        if cherry:
            self.kit.put(242+4*(int(abs(7*x+y))%6),p,angle,s,210)
        else:
            lod=2 if far else 1 if s<.36 else 0
            for i in (137,141,145):
                self.kit.put(i+lod,p,angle,(s,s,s*(1+.092*sin(x))),285 if not far else 310,slot=167 if i==141 else None)
        if s>.28 and not far:self.kit.block((x,y,p[2]+1.2),(.452*s,.452*s,2.8),angle)
    def shrub(self,p,s=1,yaw=0,range_m=102,lit=True):
        self.kit.put(266+(int(abs(p[0]*4+p[1]))%6)*4+(1 if range_m<100 else 0),p,yaw,s,range_m,lit,slot=178)
