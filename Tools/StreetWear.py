"""Generate a packed 4K maintenance and weathering field. One pixel covers 4 mm on asphalt."""
from pathlib import Path
import math
import sys
import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import PrepareSurfaces as p

N = p.N = 4096
p.ROOT.mkdir(parents=True, exist_ok=True)
rand = np.random.default_rng(439105)
fractures = np.zeros((N, N), np.float32)
repair = np.zeros_like(fractures)


def crack(x, y, yaw, length, size, depth=0):
    # Child fissures split off larger fractures. Keep the ends fine and antialiased.
    travelled = 0.
    heading = yaw
    while travelled < length:
        seg = min(length-travelled, rand.uniform(4, 21))
        yaw += .14*(heading-yaw) + rand.normal(0, .29)
        dx, dy = math.cos(yaw)*seg, math.sin(yaw)*seg
        thick = size * (1-travelled/length)**.45
        r = int(seg + thick + 3)
        ix = np.arange(int(x)-r, int(x)+r+1)
        iy = np.arange(int(y)-r, int(y)+r+1)
        u, v = ix[None,:]-x, iy[:,None]-y
        t = np.clip((dx*u+dy*v)/(seg*seg), 0, 1)
        dist = np.hypot(u-dx*t, v-dy*t)
        region = np.ix_(iy % N, ix % N)
        fractures[region] = np.maximum(fractures[region], np.clip(thick+.62-dist,0,1))
        x, y = x+dx, y+dy
        travelled += seg
        if depth < 2 and rand.random() < .092:
            crack(x, y, yaw+rand.choice((-1,1))*rand.uniform(.4,1.3), seg*rand.uniform(4,16), thick*.69, depth+1)


for i in range(19):
    mode = rand.uniform(0, 2*math.pi)
    origin = rand.uniform(0, N, size=2)
    for k in range(rand.integers(2,5)):
        crack(*origin, mode+k*2.21, rand.uniform(100,528), rand.uniform(.75,1.87))

# Saw cuts with crumbling edges and dark bitumen joints. Heights vary across the patch.
for x,y,w,h,yaw in [(650,566,210,126,.04),(1646,3302,260,187,-.035),(3397,1810,129,288,.013),
                     (283,2390,114,92,-.02),(2340,1020,322,57,.018),(3203,3181,106,82,.06)]:
    r = max(w,h)+32
    xx = np.arange(x-r,x+r)
    yy = np.arange(y-r,y+r)
    u,v = xx[None,:]-x, yy[:,None]-y
    q = np.abs(math.cos(yaw)*u+math.sin(yaw)*v)-w
    s = np.abs(math.cos(yaw)*v-math.sin(yaw)*u)-h
    dist = np.maximum(q,s) + rand.standard_normal(q.shape)*.92
    region = np.ix_(yy % N, xx % N)
    repair[region] = np.clip(.5-dist*.29,0,1) * rand.uniform(.55,.94)
    fractures[region] = np.maximum(fractures[region], np.clip(1.-abs(dist)*.39,0,1)*.89)
    for sx,sy in [(-1,1),(1,-1)]:
        crack(x+w*sx,y+h*sy,math.atan2(sy,sx),rand.uniform(33,158),1.14)

cloud = p.noise(rand,9)*.14 + p.noise(rand,38)*.07 + p.noise(rand,144)*.05
chips = np.maximum(p.noise(rand,1263)-1.58,0)
repair *= np.clip(1+cloud*.31-chips*.21,.4,1.3)
fractures *= np.clip(p.noise(rand,1348)*.17+.83,.33,1.)
patina = .5 + cloud + p.noise(rand,612)*.056 - chips*.143
# Vertical runoff and grime accumulated along irregular mortar and metal.
drip = .47*p.noise(rand,69,6) + .39*p.noise(rand,259,14) + .15*p.noise(rand,1078,58)
runoff = np.maximum(drip-.34,0)*.79 + .14 + .18*cloud + .19*chips
p.write('YamateWear', repair, fractures, patina, runoff)
