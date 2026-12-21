"""Street convex mirrors. World axes are UE metres, +X forward, +Y right."""
from Grade import *


def build_mirrors(k):
    # Separate the hinge from the plumb post, so only the head nods.
    post=Mesh('CurvePost')
    for a,b,r,m in [(-.164,.048,.128,77),(.006,3.106,.049,90),(.123,.224,.054,99),
                    (.655,.803,.05,106),(.867,1.015,.05,106),(2.945,3.101,.059,70),(3.10,3.128,.062,90)]:
        post.tube(m,(0,0,a),(0,0,b),r,20)
    post.tube(70,(0,0,3.02),(.172,0,3.02),.039,14)
    for s in (-1,1):
        post.tube(99,(.162,s*.042,3.02),(.162,s*.077,3.02),.047,12)
        post.tube(118,(.162,s*.077,3.02),(.162,s*.091,3.02),.024,6)
    post.export(k)
    head=Mesh('CurveHead')
    silver=k.palette('CurveSilver',127,(.81,.855,.88),.057,.997)
    head.tube(70,O,(.081,0,0),.042,18)
    # Spun back shell, rolled vermilion rim, rubber seal, 800 mm class lens.
    for a,b,r,s,m in [(.047,.081,.051,.291,90),(.081,.117,.291,.404,90),
                      (.117,.149,.404,.412,90),(.149,.172,.412,.403,90),
                      (.172,.176,.403,.388,90),(.176,.18,.388,.377,99)]:
        head.tube(m,(a,0,0),(b,0,0),r,64,s,False)
    radius=1.49
    def surface(step,t):
        a=step*.377/10
        x=sqrt(radius*radius-a*a)
        v=(x,a*cos(t),a*sin(t))
        return move(v,X,.18-sqrt(radius*radius-.377**2)),unit(v)
    for i in range(10):
        for j in range(64):
            ring=[(i,j),(i+1,j),(i+1,j+1)]
            if i:ring.append((i,j+1))
            pts,normals=zip(*(surface(r,t*tau/64) for r,t in ring))
            head.face(silver,pts,X,normals=normals)
    # Short rain visor over the top arc, leaving the lower field unobstructed.
    for j in range(32):
        def section(t):
            a=.39+2.36*t/32
            return [(.148,r*cos(a),r*sin(a)) for r in (.407,.416)]+[
                (.183+.096*sin(pi*t/32),r*cos(a),r*sin(a))for r in (.416,.407)]
        a,b=section(j),section(j+1)
        for h in range(4):
            u=(h+1)%4
            head.face(90,[a[h],b[h],b[u],a[u]])
        if not j:head.face(90,a)
        if j==31:head.face(90,b[::-1])
    head.export(k)


def eye(p,h):
    return at(p,level(*p[:2])+h)


def site_mirror(t,name,base,driver,join,road,obstacles,gates,prior):
    line,half,*_=t.roads[road]
    u=line.project(Point(join[:2]))
    watch=eye(driver,1.34)
    options=[]
    sites=[base]
    for offset in (0.,3.7,-3.7,5.,-5.,2.,-2.,6.75,-6.75,8.,-8.):
        at_u=u+offset
        if not .5<at_u<line.length-.5:continue
        q,_,right=locate(line,at_u)
        for side in (-1,1):
            pos=move(q,right,side*(half+.68))
            g=Point(pos[:2])
            if t.asphalt.distance(g)<.51 or gates.distance(g)<.36 or obstacles.distance(g)<.55:continue
            if any(dist(pos[:2],p[:2])<3.9 for p in prior):continue
            sites.append(pos)
    for site_pos in sites:
        foot=eye(site_pos,0.)
        hub=move(foot,Z,3.02)
        for s in (-1,1):
            length=(line.length-u if s>0 else u)
            if length<4:continue
            # Oncoming traffic keeps left. As its direction is -s*tangent,
            # the near lane centre is +s*right in Unreal coordinates.
            for reach in (16.,12.,8.,5.):
                if reach>length+.1:continue
                q,forward,right=locate(line,u+s*min(length,reach))
                target=eye(move(q,right,s*half*.46),1.19)
                # Iterate about the actual convex vertex, not the base of the pole.
                face=hub
                for _ in range(7):
                    a=unit(sub(watch,face))
                    b=unit(sub(target,face))
                    normal=unit(add(a,b))
                    bearing=unit(flat(normal))
                    hinge=move(hub,bearing,.162)
                    face=move(hinge,normal,.18+1.49-sqrt(1.49**2-.377**2))
                toward=dot(bearing,unit(flat(sub(join,face))))
                clear=Line([watch[:2],face[:2],target[:2]])
                blocked=obstacles.intersects(clear) or gates.intersects(Point(foot[:2]))
                if not blocked:
                    for end in (watch,target):
                        for step in range(1,10):
                            pt=blend(face,end,step*.1)
                            if level(*pt[:2])>pt[2]-.3:
                                blocked=True
                                break
                # Main road on the far side of the corner usually has the
                # clearest sight line. Reject grazing views through a wall.
                merit=2.4*toward+1.3*dot(a,normal)+reach/24.-10.*blocked-abs(normal[2]+.16)*1.9-.061*dist(foot[:2],join[:2])
                options.append((merit,normal,hinge,face,target,toward,blocked,foot))
    if not options:raise ValueError('No approach at '+name)
    _,normal,hinge,face,target,toward,blocked,foot=max(options,key=lambda p:p[0])
    yaw=face_angle(normal)
    pitch=degrees(asin(normal[2]))
    a,b=[unit(sub(p,face)) for p in (watch,target)]
    residual=degrees(acos(max(-1.,min(1.,dot(b,sub(mul(normal,2*dot(normal,a)),a))))))
    t.kit.put('CurvePost',foot,yaw,range_m=142)
    t.kit.block(move(foot,Z,1.48),(.104,.104,3.12),yaw)
    t.kit.put('CurveHead',hinge,yaw,pitch=pitch,range_m=142)
    return dict(name=name,road=road,post=foot,join=join,eye=watch,target=target,
                yaw=yaw,pitch=pitch,center=toward,driver=dot(a,normal),
                approach=dot(b,normal),blocked=bool(blocked),error=residual)


def align_mirrors(t,stations,built,gates):
    build_mirrors(t.kit)
    # Keep clear of crosswalk landings, trees, utilities, signal
    # columns and other street furniture (also on the opposite curb).
    posts=[Point(p[:2]).buffer(.44) for (model,*_),items in t.kit.groups.items()
           if model in (137,138,179,180,85,'SM_Yamate_BluffPole','SM_Yamate_CurbPole',
                        'SM_Yamate_Hydrant','SM_Yamate_AvenueLantern') for p in items]
    gates=joined([gates,*posts,*t.tactile])
    sh.prepare(gates)
    audit=[]
    for key,end,gap,base in stations:
        line,r,*_=t.roads[key]
        sign=-1 if end==0 else 1
        join=locate(line,end)[0]
        road=min((k for k in t.roads if k!=key),key=lambda k:(
            round(t.roads[k][0].distance(Point(join[:2])),3),-t.roads[k][1]))
        p,_,right=locate(line,end-sign*(gap+1.62))
        driver=move(p,right,-sign*.45*r)
        audit.append(site_mirror(t,key+('/end' if sign>0 else '/start'),base,driver,join,road,built,gates,[a['post']for a in audit]))
    base,driver,join=t.parking_mirror
    audit.append(site_mirror(t,'GardenParking',base,driver,join,'HonDori',built,gates,[a['post']for a in audit]))
    for row in audit:
        assert row['center']>.45 and min(row['driver'],row['approach'])>.52 and row['error']<.05 and not row['blocked'],row
    (t.kit.folder/'mirror_survey.json').write_text(json.dumps(audit,indent=1),encoding='utf-8')
    print('Convex mirrors:',len(audit),'max reflection error',max(s['error']for s in audit))
