"""Produce metre-scale, four-sided detail kits over the existing Yamate shells.
Run through Tools/Build.ps1 -Task Facades in an isolated Blender background process.
"""
from pathlib import Path
import json
import math
import struct
import bpy
from mathutils import Vector as Vec
import numpy as np

root = Path(__file__).resolve().parents[1]
data = root / "Content/AnzuData"
out = root / "Intermediate/StreetFacades"
out.mkdir(parents=True, exist_ok=True)
scene = json.loads((data / 'scene.json').read_text(encoding='utf-8-sig'))
library = {'meshes': [], 'nodes': []}
Z = Vec((0, 0, 1))
X = Vec((1, 0, 0))
Y = Vec((0, 1, 0))
RECESS, BRASS, CEDAR, IRON, TRIM, EAVE = 66, 67, 69, 70, 71, 72
ENAMEL, STONE, CONCRETE, SILL, LAMP, GREEN, SLATE = 73, 77, 79, 80, 81, 83, 85
vertices, faces, finishes = [], [], []
glazing = {}
pi, sin, cos = math.pi, math.sin, math.cos


def glass(index):
    """Find the actual outer planes, including projecting oriel windows."""
    m = scene['meshes'][index]
    node = next(n for n in scene['nodes'] if n['mesh'] == index)
    raw = (data / m['file']).read_bytes()
    n, count = struct.unpack_from('<ii', raw)
    v = np.frombuffer(raw, '<f4', n * 9, 16).reshape(-1, 9)
    idx = np.frombuffer(raw, '<i4', count, 16 + n * 36)
    result = {}
    for mat, indices in zip(node['slots'], np.split(idx, np.cumsum(m['sections'])[:-1])):
        if mat not in (68, 75, 84, 88):
            continue
        triangles = v[indices, :3].reshape(-1, 3, 3)
        span = np.ptp(triangles, axis=1)
        for a, b in ((0, 2), (2, 0)):
            mask = ((span[:, a] > .80) & (span[:, 1] > .74) &
                    (span[:, 1] < 2.4) & (span[:, b] < .001))
            for t in triangles[mask]:
                sign = 1 if t[0, b] > 0 else -1
                w = t[:, a] * (sign if a == 0 else -sign)
                bounds = (min(w), max(w), min(t[:, 1]), max(t[:, 1]))
                key = (a, sign, *(round(float(k), 3) for k in bounds))
                result[key] = max(abs(float(t[0, b])), result.get(key, 0))
    for (axis, sign, l, r, b, t), plane in sorted(result.items()):
        # Drop old recessed windows behind a projecting bay on the same storey.
        if any(aa == axis and ss == sign and hh > b + .5 and bb < t - .5 and
               min(r, rr) - max(l, ll) > .54 and p > plane + .18
               for (aa, ss, ll, rr, bb, hh), p in result.items()):
            continue
        yield (axis, sign, l, r, b, t, plane)


def join(rings, mat, close=True):
    n = len(rings[0])
    start = len(vertices)
    for ring in rings:
        vertices.extend(ring)
    for j in range(len(rings) - 1 if close else len(rings)):
        a = start + j * n
        b = start + ((j + 1) % len(rings)) * n
        for i in range(n):
            k = (i + 1) % n
            faces.append((a + i, a + k, b + k, b + i))
            finishes.append(mat)
    if close:
        faces.append(tuple(range(start, start + n))[::-1])
        faces.append(tuple(range(len(vertices) - n, len(vertices))))
        finishes.extend((mat, mat))


def sweep(a, b, up, section, mat):
    along = (b - a).normalized()
    u = (up - along * along.dot(up)).normalized()
    v = along.cross(u)
    join([[p + u * x + v * y for x, y in section] for p in (a, b)], mat)


def bar(a, b, depth, width, up, mat, bevel=.002):
    x, y = depth / 2, width / 2
    c = min(bevel, x * .7, y * .7)
    sweep(a, b, up, [(-x+c, -y), (x-c, -y), (x, -y+c), (x, y-c),
                      (x-c, y), (-x+c, y), (-x, y-c), (-x, -y+c)], mat)


def angles(n):
    return (2 * pi * i / n for i in range(n))


def turned(origin, axis, profile, mat, sides=20):
    axis = axis.normalized()
    u = axis.orthogonal().normalized()
    v = axis.cross(u)
    radial = [u * cos(t) + v * sin(t) for t in angles(sides)]
    join([[origin + axis * h + q * r for q in radial] for h, r in profile], mat)


def pipe(a, b, radius, mat, n=10):
    turned(a, b - a, [(0, radius), ((b - a).length, radius)], mat, n)


def torus(center, axis, radius, wire, mat, segments=32, sides=6):
    u = axis.orthogonal().normalized()
    v = axis.cross(u)
    rings = []
    for t in angles(segments):
        r = u * cos(t) + v * sin(t)
        rings.append([center + r * (radius + wire * cos(a)) - axis * (wire * sin(a))
                      for a in angles(sides)])
    join(rings, mat, False)


def bend(points, axis, radius, mat, sides=10):
    """A pipe following a planar path, using shared rings throughout a bend."""
    rings = []
    for i, p in enumerate(points):
        tangent = (points[min(i+1, len(points)-1)] - points[max(i-1, 0)]).normalized()
        side = tangent.cross(axis)
        rings.append([p + (axis * cos(t) + side * sin(t)) * radius for t in angles(sides)])
    join(rings, mat)


class Wall:
    def __init__(self, outward, plane):
        self.out = outward
        self.along = Z.cross(outward)
        self.base = outward * plane

    def __call__(self, x, h, forward=0):
        return self.base + x * self.along + h * Z + forward * self.out

    def across(self, l, r, h, offset, depth, width, finish, bevel=.002):
        bar(self(l, h, offset), self(r, h, offset), depth, width, self.out, finish, bevel)

    def jamb(self, x, b, t, offset, depth, width, finish, bevel=.002):
        bar(self(x, b, offset), self(x, t, offset), depth, width, self.out, finish, bevel)


def molding(f, start, end, width, band):
    direction=(end-start).normalized()
    cross=direction.cross(f.out)
    profile=[(-.009,-.50),(.003,-.50),(.008,-.46),(.009,-.37),
             (.003,-.30),(.003,.30),(.009,.37),(.008,.46),(.003,.50),(-.009,.50)]
    spans=[]
    for point,s in [(start,0.),(end,(end-start).length)]:
        points=[]
        for z,v in profile:
            glazing[len(vertices)+len(spans)*len(profile)+len(points)]=(24.+s*.89,1.-(band+.5+.92*v)/4.)
            points.append(point+f.out*z+cross*(width*v))
        spans.append(points)
    join(spans,TRIM)


def window(model, axis, sign, l, r, b, t, plane):
    f = Wall((X if axis == 2 else -Y) * sign, plane)
    front = axis == 0 and sign == 1
    cafe = model == 64 and front and b < 1
    trim = CEDAR if cafe or model == 72 else (SLATE if model == 174 else TRIM)
    x = .5 * (l + r)
    if not front or (not cafe and b>.89):
        k = len(vertices)
        island = 32. + 2*(len(glazing)//4)
        for a, h, u, v in ((l,b,0,0),(r,b,1,0),(r,t,1,1),(l,t,0,1)):
            glazing[len(vertices)] = (island+u, v)
            vertices.append(f(a,h,.009))
        faces.append((k,k+1,k+2,k+3))
        finishes.append(68)
    base = .082 if front else .038
    if trim==TRIM:
        molding(f,f(l-.064,t+.052,base+.067),f(r+.064,t+.052,base+.067),.071,1)
        for side in (l-.017,r+.017):
            molding(f,f(side,b-.032,base+.037),f(side,t+.012,base+.037),.059,0)
    for side in (l+.037,r-.037):
        f.jamb(side,b+.018,t-.019,base+.021,.014,.009,RECESS,.001)
    if not cafe:
        f.across(l+.05,r-.05,b+.036,base+.036,.012,.009,RECESS)
        for x0 in (l+.11,r-.11):
            f.across(x0-.031,x0+.031,b-.031,base+.13,.009,.012,IRON)
        f.jamb(x+.048,(b+t)*.5-.116,(b+t)*.5+.073,base+.086,.025,.018,IRON)
        pipe(f(x+.049,(b+t)*.5+.028,base+.088),f(x+.049,(b+t)*.5+.028,base+.111),.011,BRASS,12)
    # Folded drip flashing, sill returns and the meeting stile's sliding track.
    f.across(l-.068,r+.068,b-.018,base+.054,.142,.013,95)
    f.across(l-.074,r+.074,b-.034,base+.123,.012,.029,EAVE)
    for end in (l+.053,r-.053):
        f.jamb(end,b+.041,t-.035,base+.042,.021,.014,IRON)
        if b>1.8:
            for h in (b+.147,t-.142):
                pipe(f(end,h,base+.042),f(end,h,base+.059),.009,TRIM,8)
    if not cafe and r-l>1.15:
        for dx in (-.035,.035):
            f.jamb(x+dx,b+.033,t-.033,base+.063,.026,.018,TRIM)
        f.jamb(x+.066,(b+t)*.5-.06,(b+t)*.5+.06,base+.069,.019,.012,IRON)
    for edge, side in ((l, -1), (r, 1)):
        f.jamb(edge + side * .02, b - .045, t + .046, base - .025, .122, .092, trim, .007)
        f.jamb(edge - side * .029, b, t, base + .018, .021, .014, IRON)
        f.jamb(edge + side * .052, b - .044, t + .043, base + .04, .014, .021, SILL)
        for h in (b + .154, t - .154):
            pipe(f(edge, h, base + .033), f(edge, h, base + .043), .01, BRASS, 8)
    f.across(l - .072, r + .072, t + .055, base, .132, .092, trim, .006)
    f.across(l - .108, r + .108, b - .069, base, .228, .087, SILL, .01)
    f.across(l - .08, r + .08, b - .116, base + .064, .066, .032, trim)
    for h in (b + .016, t - .016):
        f.across(l, r, h, base - .014, .062, .031, IRON)
        f.across(l, r, h, base + .022, .021, .011, ENAMEL)
    # Stepped sash, centre rail with locking stile and a top light.
    f.jamb(x - .012, b, t, .035, .058, .036, trim)
    f.jamb(x + .017, b, t, .06, .057, .031, trim)
    f.across(l, r, t - (.39 if cafe else .284), .042, .057, .032, trim)
    if cafe:
        for xp in ((l + x) * .5, (x + r) * .5):
            f.jamb(xp, b, t, .039, .061, .028, CEDAR)
    # Folded zinc drip flashing, with raised clip seam and brackets.
    if t < 8.55 and not (5.64 < t < 5.9) and not cafe:
        for side in (l + .128, r - .128):
            bar(f(side, t-.115, .04), f(side, t+.049, .26), .031, .025, f.along, IRON)
        sweep(f(l-.125,t+.124), f(r+.125,t+.124), f.out,
              [(-.008,-.011), (.285,-.049), (.285,-.075), (.304,-.075),
               (.304,-.034), (.002,.012), (-.008,.012)], EAVE)
    if model in (68, 72) and not front and axis == 2 and b > 2.8:
        for edge, side in ((l, -1), (r, 1)):
            q = edge + side * .236
            for dx in (-.142, .142):
                f.jamb(q + dx, b - .035, t + .064, .056, .035, .045, trim)
            for h in np.linspace(b, t + .035, 17).tolist():
                sweep(f(q-.13, h, .051), f(q+.13, h, .051), f.out,
                      [(-.018,.016), (.018,-.031), (.028,-.022), (-.008,.025)], CEDAR)
    if front and b < 2 and not cafe and model != 68:
        for edge in (l + .078, r - .078):
            f.jamb(edge, b-.164, b+.23, .291, .023, .025, IRON)
            bar(f(edge, b-.187, .045), f(edge, b-.115, .29), .022, .024, f.along, IRON)
        for h in (b, b + .216):
            pipe(f(l+.058, h, .29), f(r-.058, h, .29), .014, IRON)
        for xp in np.linspace(l+.178, r-.178, 11).tolist():
            pipe(f(xp, b, .29), f(xp, b+.216, .29), .006, IRON, 8)



def rainwater(f, model, w, rear):
    # Roll-formed half-round collector fitted to the fascia. Outward-facing lip.
    h = 6.33 if model == 64 else 5.873
    eaves = .557
    reach = w + (.252 if model == 64 else .493)
    molding(f,f(-w,h-.173,.054),f(w,h-.173,.054),.086,2)
    f.across(-reach,reach,h-.098,.297,.432,.039,CEDAR,.006)
    f.across(-reach,reach,h-.122,.494,.039,.075,EAVE,.005)
    for q in np.linspace(-w+.14,w-.14,round(2*w/.68)).tolist():
        bar(f(q,h-.132,.015),f(q,h-.132,.484),.066,.087,Z,CEDAR,.006)
        bar(f(q,h-.298,.025),f(q,h-.155,.235),.053,.046,f.along,CEDAR,.005)
        turned(f(q,h-.131,.478),f.out,[(.012,.011),(.038,.012),(.042,.008)],IRON,8)
    for xx in (-w+.073,w-.073):
        if model in (68,72):
            molding(f,f(xx,.268,.021),f(xx,h-.241,.021),.097,3)
            f.jamb(xx,.19,.367,.018,.099,.155,SILL,.011)
    for side in (-1,1):
        x=side*(reach-.016)
        pipe(f(x,h,eaves-.081),f(x,h,eaves+.081),.007,IRON,10)
        for off in (.041,.098):
            x=side*(reach-off)
            bend([f(x,h+.084*sin(a),eaves+.084*cos(a)) for a in np.linspace(pi,2*pi,12).tolist()],f.along,.006,IRON,8)
    section = [(cos(a) * .081, sin(a) * .084) for a in np.linspace(pi, 2*pi, 16).tolist()]
    section += [(cos(a) * .074, sin(a) * .077) for a in np.linspace(2*pi, pi, 16).tolist()]
    sweep(f(-reach, h, eaves), f(reach, h, eaves), f.out, section, EAVE)
    pipe(f(-reach, h, eaves+.078), f(reach, h, eaves+.078), .009, IRON)
    for xx in np.linspace(-reach + .123, reach - .123, 15).tolist():
        bar(f(xx, h-.051, .147), f(xx, h-.086, .584), .025, .016, f.along, EAVE)
    for sign in (-1, 1):
        x = (w - .127) * sign
        if rear and sign == -1:
            continue
        turned(f(x,h-.207,eaves), Z, [(0,.049), (.022,.053), (.029,.046), (.067,.046),
               (.126,.094), (.132,.097), (.143,.099), (.157,.098)], EAVE, 24)
        points = [f(x, .128, .115), f(x, h-.685, .115)]
        for t in np.linspace(.05, 1, 14).tolist():
            points.append(f(x, h-.685+.468*t, .115+(eaves-.115)*t*t*(3-2*t)))
        points.append(f(x,h-.185,eaves))
        bend(points, f.along, .041, EAVE, 16)
        for k in (.23, 1.57, 3.114, h-.747):
            turned(f(x,k,.115), Z, [(-.028,.043), (-.024,.048), (.022,.048), (.028,.043)], IRON, 16)
            pipe(f(x,k,-.01), f(x,k,.103), .014, IRON)
            for dx in (-.054,.054):
                pipe(f(x+dx,k,.109), f(x+dx,k,.136), .01, BRASS, 6)
        turned(f(x,0,.115), Z, [(.035,.078), (.141,.078), (.152,.055), (.225,.055)], SILL, 18)


def condenser(f, x):
    # Ground plinth, isolation blocks, rounded enclosure and service cover.
    f.across(x-.515, x+.515, .082, .289, .509, .139, CONCRETE, .016)
    for p in (x-.287, x+.287):
        f.across(p-.037, p+.037, .196, .277, .378, .094, IRON, .012)
        f.across(p-.042, p+.042, .227, .293, .398, .021, TRIM)
    f.across(x-.439,x+.438,.537,.281,.342,.618,ENAMEL,.027)
    f.across(x-.452,x+.454,.846,.28,.367,.041,TRIM,.009)
    f.jamb(x+.329,.267,.815,.454,.016,.195,TRIM,.008)
    for z in np.linspace(.309,.567,13).tolist():
        f.across(x+.257,x+.396,z,.463,.01,.008,SLATE)
    for dx in (.256,.392):
        for h in (.291,.793):
            pipe(f(x+dx,h,.462),f(x+dx,h,.472),.007,IRON,8)
    f.across(x+.259,x+.396,.721,.466,.01,.046,GREEN)
    for sign in (-1, 1):
        for i in range(10):
            u = .148 + .026 * i
            pipe(f(x+sign*.437,.309,u), f(x+sign*.437,.764,u),.008, SLATE, 8)
    # Recess, profiled fan cowl, swept blades, centre cap, safety cage.
    center = f(x-.101, .538, .451)
    ax, right = f.out, f.along
    turned(center, ax, [(0,.271), (.01,.267)], RECESS, 48)
    torus(center + ax*.011, ax, .266, .012, SILL, 56, 10)
    for start in angles(4):
        rings = []
        for i in range(11):
            s = i / 10
            r = .032 + .209 * s
            a = start + s*.517
            u = right*cos(a) + Z*sin(a)
            v = ax.cross(u)
            c = center + u*r + ax*.025
            w = .021 + .067*sin(s*2.39)
            rings.append([c + v*w*cos(t) + ax*(.006*sin(t)+.007*cos(t)) for t in angles(8)])
        join(rings, IRON)
    turned(center, ax, [(.018,.053), (.038,.052), (.043,.047)], SILL, 26)
    for r in np.linspace(.053,.248,11).tolist():
        torus(center + ax*.046, ax, r, .0024, TRIM, 44, 6)
    for t in angles(8):
        d = right * cos(t) + Z * sin(t)
        pipe(center + d*.04 + ax*.049,center + d*.256 + ax*.049,.003,TRIM,6)
        pipe(center + d*.256 + ax*.049,center + d*.261 + ax*.005,.003,TRIM,6)
    for i in range(2):
        u = x+.451+.05*i
        p = [f(u,.345,.236), f(u+.064,.345,.236)]
        p.extend(f(u+.064+.082*sin(t),.427-.082*cos(t),.236) for t in np.linspace(.05,pi/2,10).tolist())
        p.extend(f(u+.146,.642+.142*sin(t),.094+.142*cos(t)) for t in np.linspace(0,pi/2,10).tolist())
        p.append(f(u+.146,.784,-.012))
        bend(p[:12], ax, .013, EAVE)
        bend(p[11:], right, .013, EAVE)


def porch(f, x, sign):
    # Spun metal exterior fitting on an arched arm. The bulb uses the original lamp finish.
    u = x + sign*.824
    p = f(u,2.01,.048)
    turned(p,f.out,[(-.061,.098),(.052,.096),(.063,.084),(.073,.079)],IRON,24)
    path = [f(u,2.01,.093),f(u,2.01,.201)]
    path.extend(f(u,1.927+.083*cos(a),.201+.083*sin(a)) for a in np.linspace(.04,pi/2,11).tolist())
    bend(path, f.along, .018, IRON)
    base = f(u,1.689,.284)
    turned(base,Z,[(0,.044),(.024,.081),(.132,.091),(.158,.072)],LAMP,24)
    turned(base,Z,[(-.024,.041),(-.01,.097),(.012,.098),(.017,.081)],IRON,28)
    turned(base,Z,[(.134,.142),(.142,.144),(.153,.141),(.173,.089),
                   (.197,.053),(.217,.04),(.238,.033)],IRON,32)
    for t in angles(6):
        v = f.along * cos(t) + f.out * sin(t)
        pipe(base + v*.085,base + v*.104 + Z*.148,.006,BRASS,8)
    u = x - sign*.846
    f.jamb(u,1.319,1.511,.045,.114,.128,EAVE,.014)
    turned(f(u,1.375,.102),f.out,[(0,.027),(.008,.027),(.014,.023)],BRASS,18)
    f.across(u-.039,u+.039,1.469,.102,.012,.025,RECESS)
    for i in range(4):
        f.across(u-.031,u+.031,1.439-.01*i,.106,.007,.004,SLATE)



def apartments():
    # Three storeys, four openings per storey, front stair and recessed rear facade.
    back = Wall(Y, 4.11)
    front = Wall(-Y, 4.11)
    for i, h in enumerate((0., 2.94, 5.88)):
        for side in (-1, 1):
            # Bracket-mounted condenser clear of the horizontal belt course.
            wall = Wall(Y, 4.11)
            wall.base += Z*(h + .238)
            condenser(wall, side * (4.035 if i != 1 else 1.345))
            for dx in (-.294,.294):
                x = side*(4.035 if i != 1 else 1.345) + dx
                bar(wall(x,.016,-.018),wall(x,.016,.527),.037,.032,wall.along, SLATE)
                if i:
                    bar(wall(x,-.229,.054),wall(x,.016,.411),.023,.028,wall.along, SLATE)
        # Slim cast-iron balcony guards in front of the rear openings.
        if i:
            for u in (-4.035,-1.345,1.345,4.035):
                for k in (-.812,.812):
                    bar(back(u+k,h+1.15,-.014),back(u+k,h+1.15,.323),.029,.04,back.along, IRON)
                    back.jamb(u+k,h+1.142,h+1.683,.308,.036,.035, IRON)
                for altitude, radius in [(1.251,.012),(1.565,.009),(1.679,.022)]:
                    pipe(back(u-.851,h+altitude,.308),back(u+.851,h+altitude,.308),radius,IRON)
                for dx in np.linspace(-.70,.70,13).tolist():
                    pipe(back(u+dx,h+1.25,.308),back(u+dx,h+1.683,.308),.009,IRON,8)
    for x in (-5.276, 5.276):
        pipe(back(x,.12,.182),back(x,9.29,.182),.061,EAVE,20)
        for h in (.294,1.28,3.21,4.773,6.137,7.83,9.158):
            turned(back(x,h,.182),Z,[(-.04,.061),(-.03,.073),(.024,.073),(.028,.066)],IRON,18)
            pipe(back(x,h,-.005),back(x,h,.157),.021,IRON,12)
        pipe(back(x,9.26,.188),back(x,9.26,-.053),.063,EAVE,20)
    # Metal apartment post boxes beside the common entrance. Keep the door aperture clear.
    u = 2.665
    front.jamb(u,.859,1.56,.058,.202,.727,IRON,.016)
    for dx in (-.172,.172):
        for i in range(4):
            h = .953+i*.168
            front.across(u+dx-.167,u+dx+.167,h,.165,.026,.158,ENAMEL,.006)
            front.across(u+dx-.13,u+dx+.13,h+.025,.179,.009,.031,RECESS)
            front.across(u+dx-.142,u+dx+.142,h+.045,.194,.037,.009,SILL)
            pipe(front(u+dx+.107,h-.039,.176), front(u+dx+.107,h-.039,.186),.013,BRASS,12)

def export(model):
    label = f'SM_Facade_{model:04d}' if model < 8000 else f'SM_Detail_{model-8000:04d}'
    if 2000 <= model < 3000:
        label = f'SM_Atelier_{model:04d}'
    slots = sorted(set(finishes))
    mesh = bpy.data.meshes.new(label)
    mesh.from_pydata(vertices, [], faces)
    for mat in slots:
        name = scene['materials'][mat]['label']
        mesh.materials.append(bpy.data.materials.get(name) or bpy.data.materials.new(name))
    material = np.array([slots.index(n) for n in finishes], dtype=np.int32)
    mesh.polygons.foreach_set('material_index', material)
    mesh.shade_smooth()
    mesh.set_sharp_from_angle(angle=math.radians(39))
    mesh.update()
    mesh.calc_loop_triangles()
    # Keep smooth normals and corner seams. Build metric planar UVs in object space.
    size = len(mesh.loop_triangles)
    triangles = np.empty((size, 3), np.int32)
    source = np.empty(size, np.int32)
    normal = np.empty((len(mesh.loops), 3), np.float32)
    face_normal = np.empty((len(faces), 3), np.float32)
    vindex = np.empty(len(mesh.loops), np.int32)
    mesh.loop_triangles.foreach_get("loops", triangles.ravel())
    mesh.loop_triangles.foreach_get("polygon_index", source)
    mesh.loops.foreach_get("vertex_index", vindex)
    mesh.corner_normals.foreach_get("vector", normal.ravel())
    mesh.polygons.foreach_get("normal", face_normal.ravel())
    if model<8000:
        # Use area-weighted normals only within the original smooth fans.
        area=np.empty(len(faces),np.float32)
        mesh.polygons.foreach_get("area",area)
        counts=[len(i) for i in faces]
        fans=np.column_stack((vindex,(normal*1024).round().astype(np.int32)))
        _,ids=np.unique(fans,axis=0,return_inverse=True)
        ids=ids.ravel()
        vectors=np.repeat(face_normal*np.sqrt(area[:,None]),counts,axis=0)
        weighted=np.zeros((int(ids.max())+1,3),np.float32)
        np.add.at(weighted,ids,vectors)
        weighted/=np.maximum(1e-8,np.linalg.norm(weighted,axis=1,keepdims=True))
        use=(normal*weighted[ids]).sum(1)>.70
        normal[use]=weighted[ids[use]]
    axes = np.repeat(np.argmax(np.abs(face_normal), axis=1), [len(i) for i in faces])
    xyz = np.array(vertices, dtype=np.float32)[vindex]
    # The bridge reads (east, up, south) and converts metres to UE centimetres.
    buf = np.empty((len(normal), 9), '<f4')
    buf[:, 0:3] = xyz[:, (0, 2, 1)] * (1, 1, -1)
    buf[:, 3:6] = normal[:, (0, 2, 1)] * (1, 1, -1)
    buf[:, 6] = np.where(axes == 0, xyz[:,1], xyz[:,0])
    buf[:, 7] = 1 - np.where(axes == 2, xyz[:,1], xyz[:,2])
    for i, key in enumerate(vindex):
        if key in glazing:
            buf[i, 6:8] = glazing[key]
    buf[:, 8].view('<u4')[:] = 0xffffffff
    if paints:
        colors = np.full((len(vertices),4),255,np.uint8)
        for i,rgb in paints.items():
            colors[i,:3] = rgb
        buf[:,8].view('<u4')[:] = colors.view('<u4').ravel()[vindex]
    if 2000 <= model < 3000:
        if not np.isfinite(buf[:,:8]).all() or (np.linalg.norm(normal,axis=1)<.87).any():
            raise ValueError(label+' invalid geometry')
        tri = xyz[triangles]
        area2 = np.linalg.norm(np.cross(tri[:,1]-tri[:,0],tri[:,2]-tri[:,0]),axis=1)
        if (area2<1.e-10).any():
            raise ValueError(label+' degenerate triangles')
    matid = material[source]
    sections = (np.bincount(matid) * 3).tolist()
    indices = triangles[np.argsort(matid, kind='stable')].astype('<i4')
    with (out / (label + '.anz')).open('wb') as stream:
        stream.write(struct.pack('<4i', len(normal), size * 3, 0, 0))
        stream.write(buf.tobytes())
        stream.write(indices.tobytes())
    library['nodes'].append(dict(mesh=len(library['meshes']), slots=slots, colliders=[]))
    library['meshes'].append(dict(label=label, skin=False, sections=sections,
                                  file='../../Intermediate/StreetFacades/'+label+'.anz'))
    print(f'{label}: {size:,} triangles in {len(slots)} material groups')
    bpy.data.meshes.remove(mesh)


atelier = root / 'Tools' / 'YamateAtelier.py'
exec(compile(atelier.read_text(encoding='utf-8-sig'), str(atelier), 'exec'))
make_atelier()
for model, w, d in [(64,4.49,3.48),(68,4.40,3.89),(72,4.18,3.62),(174,4.79,3.98),(76,5.62,4.11),(170,5.62,3.89)]:
    glazing.clear()
    vertices.clear()
    faces.clear()
    finishes.clear()
    for opening in glass(model):
        window(model, *opening)
    if model == 170:
        export(model)
        continue
    if model == 76:
        apartments()
        export(model)
        continue
    front, back = Wall(-Y,d), Wall(Y,d)
    rainwater(front,model,w,False)
    if model != 64:
        rainwater(back,model,w,True)
    pitch = 2*(w-.24)/3
    porch(front,0 if model == 72 else pitch, -1 if model == 72 else 1)
    condenser(back, -pitch if model in (64,72) else pitch)
    if model in (64, 68, 174):
        condenser(Wall(X,w), .056)
    export(model)
details = root / 'Tools' / 'YamateJoinery.py'
exec(compile(details.read_text(encoding='utf-8-sig'), str(details), 'exec'))
enclosure = root / 'Tools' / 'YamateEnvelope.py'
exec(compile(enclosure.read_text(encoding='utf-8-sig'), str(enclosure), 'exec'))
(out / 'kit.json').write_text(json.dumps(library, indent=2), encoding='utf-8')
