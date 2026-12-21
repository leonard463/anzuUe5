from Grade import *
from random import Random

def seat_model(k):
    m=Mesh('SlatBench')
    for j in range(6):
        m.roundbox(146,(.209-.083*j,0,.426),(.074,1.966,.044),.009,steps=2)
    for j in range(5):
        z=.533+j*.086
        m.roundbox(146,(-.236-j*.019,0,z),(.039,1.964,.078),.008,steps=2)
    for side in (-1,1):
        y=.748*side
        for j in range(6):
            a=(.209-.083*j,y,.448)
            m.tube(99,a,move(a,Z,.0025),.007,8)
        for j in range(5):
            p=(-.217-j*.019,y,.533+.086*j)
            m.tube(99,p,move(p,X,.002),.007,8)
        m.roundbox(159,(.003,y,.361),(.529,.06,.078),.009)
        m.beam(159,(-.189,y,.268),(-.368,y,.906),.066,.045)
        for sign in (-1,1):
            m.beam(159,(sign*.19,y,.018),(sign*.133,y,.364),.067,.054)
            m.roundbox(159,(sign*.19,y,.016),(.141,.119,.045),.009)
            for i in (-1,1):
                a=(sign*.19+i*.043,y,.036)
                m.tube(118,a,move(a,Z,.008),.012,6)
        m.beam(159,(-.185,y,.151),(.164,y,.151),.045,.036)
        grip=[(-.275,y,.606),(-.22,y,.659),(.06,y,.659),(.135,y,.628),(.157,y,.573),(.157,y,.449)]
        m.wire(159,grip,.024,10)
        m.roundbox(146,(-.046,y,.687),(.231,.074,.027),.012,steps=2)
    m.beam(159,(0,-.756,.178),(0,.756,.178),.039,.045)
    m.roundbox(67,(-.2,0,.705),(.009,.21,.056),.004)
    m.export(k)

def pergola(t,center,yaw,length=12,width=3.1):
    k=t.kit
    m=Mesh('RoseRib')
    r=width*.5
    def arch(x,a):
        return (x,r*cos(a),1.914+r*.664*sin(a))
    for x in (-.164,.164):
        for s in (-1,1):
            m.tube(159,(x,r*s,-.19),(x,r*s,1.916),.034,10)
            m.roundbox(77,(x,r*s,.068),(.174,.169,.19),.013,steps=2)
        m.wire(159,[arch(x,tau*j/48) for j in range(25)],.029,9)
    for j in range(13):
        a=pi*j/12
        m.beam(159,arch(-.164,a),arch(.164,a),.023)
    for i in range(1,8):
        for s in (-1,1):
            m.beam(159,(-.168,s*r,i*.234),(.168,s*r,i*.234),.026)
    if m.name not in k.keys:m.export(k)
    u=axis(yaw)
    v=cross(Z,u)
    beams=Mesh('RoseSpars%d'%(int(center[0])+500))
    n=max(2,round(length/2.34))
    prev=None
    for i in range(n+1):
        a=move(center,u,length*(i/n-.5))
        p=at(a,level(*a[:2]))
        k.put('RoseRib',p,yaw,range_m=172)
        if prev:
            for j in (2,4,6,8,10):
                ang=pi*j/12
                d=add(mul(v,r*cos(ang)),mul(Z,1.931+r*.664*sin(ang)))
                beams.tube(159,add(prev,d),add(p,d),.022,8)
            for s in (-1,1):
                for j in range(4):
                    a=move(blend(p,prev,.15+.23*j),v,s*(r-.312-.192*sin(j+1)))
                    b=move(a,Z,2.526-.128*cos(j*2.8))
                    t.plant(2507+(j+i)%2,b,(.8,.868,.72),yaw+j*36)
        for s in (-1,1):
            root=move(p,v,s*r)
            k.block(move(root,Z,.99),(.346,.122,2.11),yaw)
            t.plant(2506,root,(1,.86,.658),yaw+90*s)
            for j in range(4):
                p2=move(move(root,u,.153*sin(i*2+j*4)),Z,j*.584+.014)
                t.plant(2503+(i+j)%2,p2,(.656,.77,.86),56*j+int(i))
        prev=p
    k.put(beams,range_m=173)
def railing(m,line,height=.98,space=1.84,formal=True):
    n=ceil(line.length/space)
    def node(d):
        p=line.interpolate(d)
        return p.x,p.y,level(p.x,p.y)
    a=node(0.)
    for i in range(n):
        b=node((i+1)*line.length/n)
        if i==0 or i==n-1:
            p=a if i==0 else b
            m.box(77,move(p,Z,height*.53),(.265,.265,height*1.18))
            m.box(161,move(p,Z,height*1.119),(.304,.304,.085))
        m.beam(163,move(a,Z,.055),move(b,Z,.055),.227,.16)
        m.tube(159,a,move(a,Z,height+.044),.036,8)
        m.tube(159,move(a,Z,height+.039),move(a,Z,height+.07),.05,8)
        for h in (.173,height-.09,height):
            m.beam(159,move(a,Z,h),move(b,Z,h),.034 if h!=height else .057)
        if formal:
            for j in range(1,14):
                p=blend(a,b,j/14)
                m.beam(159,move(p,Z,.167),move(p,Z,height-.076),.017)
        else:
            for j in (1,-1):
                m.beam(159,move(a,Z,.486+j*.301),move(b,Z,.486-j*.301),.022)
        a=b

def rose_beds(t):
    rng=Random(4153)
    m=Mesh('GardenKerbs',True)
    for i,g in enumerate(t.beds):
        for b in parts(g):
            if b.area<.65:continue
            if i<29:
                for a,c in sections(b.exterior,1.4):
                    m.beam(86,(*a,level(*a)+.027),(*c,level(*c)+.027),.12,.128)
            x0,y0,x1,y1=b.bounds
            for y in np.arange(y0+.27,y1,.648):
                for x in np.arange(x0+.295,x1,.66):
                    x,y=x+rng.uniform(-.116,.116),y+rng.uniform(-.116,.116)
                    q=Point(x,y)
                    if not b.contains(q):continue
                    d=b.boundary.distance(q)
                    z=level(x,y)
                    if d<.156:
                        t.plant(2512,(x,y,z-.02),(.58,.56,.721),rng.random()*360,46)
                    elif d<.5:
                        t.plant([2505,2508,2507][(i+int(x*.49))%3],(x,y,z-.028),rng.uniform(.535,.923),rng.uniform(0,360),69)
                    elif rng.random()<.14:
                        t.shrub((x,y,z-.045),rng.uniform(.55,.997),rng.uniform(0,360),125)
                    else:
                        n=(int(y*.573-x*.511)+i)%5
                        t.plant([2504,2503,2504,2507,2505][n],(x,y,z-.027),rng.uniform(.75,1.28),rng.uniform(0,360),87)
    if m.faces:t.kit.put(m,range_m=0)

def park_grounds(t):
    k=t.kit
    rng=Random(975315)
    seat_model(k)
    t.reserve(rect(-95,-53.78,80,9))
    t.reserve(rect(-115,-39,-85,10))
    # Exactly one lawn falls from the church to the existing fountain, with a fork
    # to the book tree. A separate walk joins both church sides behind its apse.
    t.plaza(Point(4.4,-16.8).buffer(12.56,quad_segs=36))
    t.stone.append(Point(4.4,-16.8).buffer(13.118,quad_segs=40))
    t.path([(-53,-16.8),(-48.1,-16.8),(-41,-14.51),(-35.38,-12.78),(-28.94,-13.68),(-20.8,-16.81),(-12.3,-16.52),(-5.77,-16.54)],2.96)
    t.plaza(rect(-55.42,-21.23,-49.56,-12.36).buffer(.815))
    t.path([(-50.12,-16.8),(-51.19,-26.72),(-59,-29.93),(-74,-30.66),(-84.69,-27.96),(-88.2,-17.26),(-85.8,-8.68),(-80.6,-4.85),(-66.8,-4.05),(-55.6,-5.04),(-51.6,-10.1),(-50.12,-16.8)],2.14)
    t.path([(-42.35,-14.75),(-45.7,-9.71),(-48.4,-8.05),(-53,-8.25)],1.72)
    t.path([(-19.86,-17),(-20.6,-25.45),(-21.68,-35.34),(-21.68,-45.21),(-18.13,-52.15),(-17.86,-55.28)],3.62)
    t.path([(-21.1,-34),(-32.23,-33.33),(-42.76,-30.84),(-51.4,-26.6)],2.14)
    t.path([(-20.61,-23.63),(-24.71,-23.47),(-28.22,-23.77),(-30.11,-27.42),(-30.24,-33.37)],1.54)
    t.stone.append(Point(-27.78,-24.27).buffer(1.88))
    t.path([(-21.05,-41.72),(-16.77,-41.5),(-16.79,-34.7),(-12.54,-31.64),(-6.41,-30.02),(-3.67,-25.29)],2.294)
    t.path([(-19.3,-52.417),(-8.3,-50.14),(3.09,-49.19),(8.18,-43.56),(9.21,-35.7),(7.48,-28.52)],3.285)
    t.stone.extend([rect(-15.61,-46.,6.04,-34.),rect(-15.67,-52.7,-10.52,-43.53)])
    # Articulated frontage along the park retaining wall; both ends feed a crossing.
    t.path([(-64,-61.92),(-63,-55.31),(-51,-46.1),(-37.3,-44.43),(-20,-45.43)],2.81)
    t.path([(-53.21,-47.26),(-59.51,-39.22),(-63.12,-30.2)],1.77)
    t.path([(-76.16,-30.14),(-81,-41.62),(-87,-44),(-98,-43.8),(-104.56,-47.4)],2.26)
    t.stone.append(Point(-85.38,-17.32).buffer(3.72))
    # The full landward rim underneath the deck stays stone, including both stair returns.
    apron=[(-10.62,-6.668),(-10.47,1.25)]
    apron.extend((x,sqrt(35.28**2-x*x)-33.08)for x in range(-10,22))
    apron.extend([(24,-4.32),(30,-6.),(29.41,-14.64),(23.5,-19.7),(16.12,-19.64),(3.8,-14.894),(-8.05,-13.22)])
    t.plaza(Polygon(apron).buffer(.41))
    t.path([(-10.27,-3.5),(-16.62,-3.89),(-21,-5.43),(-24.8,-10.3),(-28.68,-13.73)],1.879)
    t.path([(12.57,-24.72),(21.65,-32.62),(22.97,-43.26),(19.38,-49.44),(4.6,-49.75),(3.42,-55.5)],2.518)
    t.path([(18.86,-49.5),(31.27,-45.42),(47.39,-47),(61.41,-42.34),(66.7,-35.64),(65,-24),(58.2,-13.1),(49.64,-7.45),(37.65,-6.3),(28.4,-9.61),(26,-12.2)],2.59)
    t.path([(46.09,-46.78),(46.633,-54.18),(51.65,-60.21)],2.53)
    # English mixed border and open pergola. Sunken court sits on the rear slope.
    t.path([(15.31,-19.58),(24.77,-22.76),(37.3,-24.5),(48.2,-24.5),(58.66,-22.615),(64.38,-23.95)],2.726)
    t.path([(24.29,-22.36),(27.35,-15.21),(32.94,-7.4)],1.911)
    t.path([(24.5,-22.67),(28.84,-31.62),(38.43,-38.23),(48.31,-38.42),(56.,-34.53),(60.1,-28.77),(58.66,-22.63)],1.94)
    t.path([(44.05,-46.58),(44.05,-38),(44.05,-33.47),(44.05,-25.3),(44.05,-15.93),(44.05,-6.83)],2.123)
    t.path([(29.31,-12.68),(41.12,-13.38),(51.3,-13.9),(56.18,-16.46)],1.735)
    t.path([(28.84,-31.59),(44.05,-31.57),(58.72,-31.37)],1.72)
    t.plaza(Point(44.05,-24.5).buffer(4.476,quad_segs=24))
    t.stone.append(Point(44.05,-24.5).buffer(4.86,quad_segs=24))
    pergola(t,(35.1,-24.5,0),0,8.14)
    pergola(t,(44.05,-17.92,0),90,4.35)
    lay=joined(t.walks+t.plazas+t.stone)
    rose=Polygon([(28,-21.71),(32.83,-10.38),(49.38,-10.453),(56.88,-17.41),(59.11,-30.54),(52.497,-36.19),(39.61,-37.76),(29.41,-32.72)])
    for bed in parts(rose.difference(lay.buffer(.47)).buffer(-.45).buffer(.398)):
        if bed.area>2:t.bed(bed)
    for x,y,angle in [(31.67,-8.61,82),(37.32,-7.54,95),(48.43,-8.049,69),(53.96,-11.96,56),(63.3,-23.89,5),(49.9,-39.57,98),
                       (39.92,-39.56,92),(21.58,-37.35,8),(-39.18,-33.08,70),(-62.08,-31.49,100),(-89.17,-18.9,19),(-76.09,-5.92,94),
                       (-63.5,-5.58,85),(-16.92,-4.955,100)]:
        t.stone.append(parcel((x,y,0),angle,2.38,3.04).buffer(.174))
        t.seat(x,y,angle)
    t.kit.seats.append([-27.7,-24.93,-.4,90])
    for x,y,radius in [(16.17,-34.1,3.13),(27.63,-38.63,2.4),(56.4,-42.,2.61),(-33.6,-40.4,2.52),(-47.64,-39.62,2.77),(-69.43,-37.11,2.14)]:
        for a in parts(Point(x,y).buffer(radius,quad_segs=12).difference(lay.buffer(.51))):
            if a.area>2.21:t.bed(a)
    # A recessed garden room replaces the lawn strip at the former parking lot.
    t.bed(Polygon([(-41.76,-52.03),(-42.52,-48.76),(-35.22,-46.85),(-24.17,-48.39),(-26,-52.32)]).buffer(.228))
    t.bed(Polygon([(7.8,-52.86),(9.3,-50.4),(19.69,-51.3),(28.67,-49.32),(26.4,-53.42)]).buffer(.273))
    rose_beds(t)
    m=Mesh('ParkEntrances',True)
    for x in (-23.02,-12.32):
        m.box(86,(x,-52.51,.049),(.64,.74,1.814))
        m.box(77,(x,-52.51,.976),(.762,.84,.13))
        m.box(161,(x,-52.51,1.077),(.615,.694,.094))
    for a,b in [(-28.16,-23.27),(-12.02,-7.68)]:
        volume_wall(m,(a,-52.51),(b,-52.51),.39,.39,-1.,-1.,.455,86)
    k.put(185,(-25.68,-52.761,-.135),0,range_m=129)
    for x in [-21.692,-20.05,-18.37,-16.67,-14.99]:
        k.put(182,(x,-53.,level(x,-53.)),range_m=132)
        k.block((x,-53.,level(x,-53.)+.36),(.124,.124,.71))
    t.plaza(rect(-22.77,-55.3,-12.63,-50.57))
    # Low wall follows the bends, with openings at actual mouths.
    front=t.roads['HonDori'][0].offset_curve(5.689)
    for seg in paths(front.intersection(rect(-89,-69,66,-45)).difference(joined(t.walks+t.plazas).buffer(.75)).difference(rect(-28.5,-60,-7.,-45))):
        if seg.length<1.14:continue
        railing(m,seg,.861,2.211,False)
    # The edge over the harbour, not an isolated straight rail across a sidewalk.
    guard=Line(coast).offset_curve(-.378)
    for seg in paths(guard.intersection(rect(-151,-13,97,8)).difference(rect(-10.6,-30,23.49,12))):
        if seg.length>1:railing(m,seg,1.104)
    k.put(m,range_m=0)
    laid=joined(t.walks+t.stone+t.plazas+t.furniture+t.beds+[rect(-83,-27,-50.4,-8.13),rect(-51.8,-10.64,-44.88,-5.2),rect(-16.,-47,5.7,-33.9)])
    sh.prepare(laid)
    for x,y in [(-89.6,-34.2),(-73.78,-42.5),(-48,-44.5),(-24.16,-45.),(-16.,-30.42),(16.,-46.1),(21.4,-34.2),(29.9,-17.4),(40.7,-9.78),(52.4,-18.7),(54.4,-41.38),(40.,-43.54),(63.3,-34.6)]:
        if laid.distance(Point(x,y))>.21:t.tree(x,y,.79,rng.randrange(360),True)
    # Offset from the *edges* of the actual paving. Exclude all walls, benches,
    # kerbs, building footprints, flower beds, the gateway and the deck steps.
    route=joined(t.walks+t.plazas)
    blocked=joined([rect(-29,-53.72,-7,-51.535),rect(-11.,-14.24,24.,6.1),front.buffer(.73),
                    guard.buffer(.825),Point(-32.766,-27.684).buffer(1.32)]+
                   [Point(*p[:2]).buffer(max(sx,sy)/2+.41)for *p,sx,sy,sz,a in k.boxes if min(sx,sy)<1.1])
    feasible=site.buffer(-1.05).intersection(route.buffer(1.17)).difference(laid.buffer(.493)).difference(t.verge.buffer(.837)).difference(blocked)
    # Keep the single right-hand lantern by the cherry, outside the wall.
    # The other four light smaller intersections out of the fountain sightline.
    for x,y in [(14.94,-24.47),(-94.11,-43.52),(-57.26,-47.68),(31.96,-31.09),(59.45,-24.87)]:
        pt=Point(x,y)
        area=feasible
        if x==14.94:
            area=site.difference(laid.buffer(.506)).difference(blocked).intersection(pt.buffer(1.82))
        if not area.contains(pt):x,y=sh.shortest_line(pt,area).coords[-1]
        t.lamp(x,y,True)
        feasible=feasible.difference(Point(x,y).buffer(6.91))
    for x,y in [(-16.29,-52.07),(-23.09,-35.86),(-41.49,-32.63),(-56.6,-30.47),(-86,-24),(-84.08,-4.95),(-53.99,-3.46),(10.41,-36.03),(20.4,-47.71),(28.93,-15.73),(35.47,-4.28),(49.15,-5.88),(56.23,-11.85),(63.4,-36.74),(47.53,-48.32),(40.17,-27.92)]:
        anchor=Point(x,y)
        if not feasible.contains(anchor):
            p=sh.shortest_line(anchor,feasible)
            if p.length>3.18:continue
            x,y=p.coords[-1]
        t.lamp(x,y)
        feasible=feasible.difference(Point(x,y).buffer(6.46))
    laid=joined([laid,*t.furniture])
    for j in range(365):
        x,y=rng.uniform(-98.,71.),rng.uniform(-51.,1.62)
        if (x>-89 and x<24 and y>-36.1) or x>25 and y>-36.1 or not site.contains(Point(x,y)):continue
        if laid.distance(Point(x,y))<.554 or t.verge.distance(Point(x,y))<2.:continue
        if j%4==0:t.tree(x,y,rng.uniform(.251,.47),rng.uniform(-120,240))
        else:t.shrub((x,y,level(x,y)-.041),rng.uniform(.51,1.249),rng.uniform(0,360),93)
