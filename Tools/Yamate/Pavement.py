from Grade import *
from collections import Counter

def pavement(t):
    k=t.kit
    k.palette('Dimple',91,(.777,.571,.151),.692)
    k.palette('Moss',103,(.964,1.037,.926),.85)
    k.palette('Bank',175,(.415,.441,.269),.895)
    k.palette('Gravel',163,(.784,.741,.644),.873)
    k.palette('BluffGrass',104,(.726,.886,.651),.87)
    k.palette('WalkConcrete',79,(.812,.793,.731),.791)
    k.palette('Channel',79,(.446,.444,.397),.762)
    k.palette('CutStone',77,(.829,.783,.648),.782)
    k.palette('Understory',175,(.494,.403,.296),.92)
    k.palette('ChapelStone',108,(.847,.837,.766),.82)
    # The walled garden holds a separate raised lawn and its existing collision.
    core=rect(-90.31,-365.97,-51.48,-299.1).difference(rect(-53.72,-312.87,-51.3,-309.37))
    # Keep street-level turf out of the raised garden, including both
    # shoulders of the gate stairs. The opening itself remains walkable.
    core=joined([core,rect(-90.31,-299.18,-72.39,-296.47),
                rect(-69.33,-299.18,-51.48,-296.47)])
    inside=clean(site.difference(core))
    paving=joined(t.walks)
    terrace=joined(t.plazas)
    sill=joined(t.stone)
    lots=joined(t.lots)
    active=joined([t.asphalt,t.gutter,t.kerb,t.verge,paving,terrace,lots,sill])
    beds=joined(t.beds)
    back=joined(t.earth)
    street=joined(t.drive)
    hardedged=joined([widened(paving,.128),widened(terrace,.174)])
    t.hard=active
    labels=[
        (joined(t.white).intersection(t.asphalt),106,.98),
        (joined(t.amber).intersection(t.asphalt),91,1.),
        (joined(t.tactile).difference(t.kerb),'Dimple',.94),
        (t.asphalt,105,.78),(t.gutter,'Channel',1.06),(t.kerb,77,.94),
        (street,79,.83),(terrace,'CutStone',.98),(sill,'ChapelStone',.95),
        (paving,'ChapelStone',1.17),(hardedged,163,1.19),(t.verge,'WalkConcrete',1.15),
        (lots,105,1.186),(beds,'Understory',1.05),(back,'Bank',.8),
        (inside,'Moss',.82)]
    # Unioning every boundary and the elevation sampling grid *before* triangulation
    # makes all neighbouring materials share their xyz seam, including intersection mouths.
    polys=[]
    remainder=inside
    for g,m,uv in labels:
        piece=clean(remainder.intersection(g))
        if piece.is_empty:continue
        polys.append((piece,m,uv))
        remainder=clean(remainder.difference(g))
    borders=[p.boundary for p,m,uv in polys]+[inside.boundary]
    # Additional cross-sections keep wheels and door thresholds flush on curved grades.
    borders.extend(Line([(a,-421),(a,16)]) for a in range(-490,130,4))
    borders.extend(Line([(-490,a),(130,a)]) for a in range(-420,16,4))
    borders.extend(Line([(a,-54),(a,6)]) for a,_ in church_plate)
    borders.extend(Line([(-159,a),(80,a)]) for a in (-285.,-275.,-230.,-59.4,-41.,-15.))
    # Constrain the parking apron at Ishikawacho to its four grade breaks.
    borders.extend(Line([(x,-285.),(x,-273.)])for x in (-30.01,-27.9,-26.8,-25.4,-23.8,-22.512,-21.424,-20.338))
    borders.extend(Line([(-32.,y),(-14.,y)])for y in (-284.19,-282.8,-281.65,-280.38,-279.18,-278.1,-276.9,-275.66,-274.56))
    borders.extend(Line([(-22.8,y),(-12.2,y)]) for y in np.arange(-286.5,-243.,.5))
    borders.extend(Line([(x,-285.),(x,-271.)]) for x in (-20.337,-20.98,-19.83,-17.862,-15.63,-15.34,-14.49,-13.18))
    network=sh.union_all(borders,grid_size=.001)
    cells=sh.get_parts(sh.polygonize(sh.get_parts(network)))
    centers=sh.get_coordinates(sh.point_on_surface(cells))
    remaining=sh.contains_xy(inside,*centers.T)
    masks=[]
    for piece,m,uv in polys:
        mask=remaining & sh.contains_xy(piece,*centers.T)
        masks.append((mask,m,uv))
        remaining &= ~mask
    if remaining.any():masks.append((remaining,'Moss',.82))
    # Uniform shared edges instead of overlapping coplanar ground or detached grass sheets.
    tiles={}
    total=0
    terrain=sh.segmentize(cells,1.58)
    ht={}
    for mask,mat,repeat in masks:
        if not mask.any():continue
        tris=sh.get_parts(sh.constrained_delaunay_triangles(terrain[mask]))
        pos=sh.get_coordinates(tris).reshape(-1,4,2)[:,:3]
        total+=float(sh.area(tris).sum())
        unique,idmap=np.unique(pos.reshape(-1,2).round(5),axis=0,return_inverse=True)
        xx,yy=unique.T
        heights=np.array([grade(x,y) for x,y in unique.tolist()])
        # A 0.18m bevel rises from the drain. Preserve one height for vertices shared
        # by both shells even if the snap grid nudges the boundary by half a millimeter.
        if mat in (105,106,91,'Channel') and mat!=105:
            dz=np.zeros(len(xx))
        elif mat==105 and repeat<1.0:
            dz=np.zeros(len(xx))
        elif mat==77:
            edge=sh.boundary(t.gutter)
            d=sh.distance(sh.points(unique),edge)
            dz=np.where(d<.003,0.,np.clip(d/.175,0.,1.)*.082)
        else:dz=np.full(len(xx),.082)
        mouth=(xx>=-22.52)&(xx<=-20.31)&(yy>=-284.337)&(yy<=-275.459)
        for i in np.flatnonzero(mouth):
            dz[i]=apron_height(xx[i],yy[i])
        heights+=dz
        coords=[(x,y,ht.setdefault((x,y),h)) for (x,y),h in zip(unique.tolist(),heights.tolist())]
        for a,b,c in idmap.reshape(-1,3):
            points=[coords[a],coords[b],coords[c]]
            j=(int((points[0][0]+502)//91),int((points[0][1]+440)//89))
            if j not in tiles:tiles[j]=Mesh('Ground_%02d_%02d'%j,True)
            # Two metre material projection over the chamfer keeps curb aggregates small.
            uv=[((x*.839-y*.544)*repeat,(x*.544+y*.839)*repeat) if mat in (105,25,'Moss','Bank','Verge','Understory') else (y*repeat,x*repeat)for x,y,_ in points]
            tiles[j].face(mat,points,Z,uv)
    if abs(total-inside.area)>.32:raise ValueError(('ground gap',total,inside.area))
    print('Ground %.2f square metres, %.4f m2 discrepancy, %s shared vertices'%(total,total-inside.area,len(ht)))
    for tile in tiles.values():k.put(tile,range_m=0,shadow=False)
    return polys
