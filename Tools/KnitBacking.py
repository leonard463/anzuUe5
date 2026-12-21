"""Bake the surface under each knitted mesh from the shared source mesh, in linear space."""
import json
from pathlib import Path
import struct
import sys

import bpy
import numpy as np
from mathutils.bvhtree import BVHTree
from mathutils.geometry import barycentric_transform
from mathutils import Vector

sys.dont_write_bytecode = True
sys.path.insert(0,str(Path(__file__).resolve().parent))
from Tailor import data,vertex

def bake(scene):
    nodes = {n['tag']:n for n in scene['nodes'] if n['group']=='Avatar' and n['mesh']>=0}
    src = next(n for n in scene['nodes'] if n['label']=='AnzBodyLegs')
    material = scene['materials'][src['mat']]
    with (data/scene['meshes'][src['mesh']]['file']).open('rb') as f:
        count,size,_,_ = struct.unpack('<4i',f.read(16))
        v = np.fromfile(f,vertex,count)
        tris = np.fromfile(f,'<i4',size).reshape(-1,3)
    points = [Vector(p) for p in v['p']]
    coords = [Vector((u,t,0.)) for u,t in v['uv']]
    tree = BVHTree.FromPolygons(points,tris.tolist(),all_triangles=True)
    image = bpy.data.images.load(str(data/material['albedo']),check_existing=False)
    width,height = image.size
    pix = np.empty(width*height*4,dtype=np.float32)
    image.pixels.foreach_get(pix)
    pix = pix.reshape(height,width,4)[:,:,:3]
    bpy.data.images.remove(image)
    tint = np.array([material['tint'][c] for c in 'rgb'])**2.2
    for tag in (12,25):
        mesh = scene['meshes'][nodes[tag]['mesh']]
        with (data/mesh['file']).open('r+b') as f:
            count,_,_,_ = struct.unpack('<4i',f.read(16))
            cloth = np.fromfile(f,vertex,count)
            st = np.empty((count,2))
            for i,p in enumerate(cloth['p']):
                q,_,j,_ = tree.find_nearest(Vector(p))
                a,b,c = tris[j]
                uv = barycentric_transform(q,points[a],points[b],points[c],coords[a],coords[b],coords[c])
                st[i] = uv.x,uv.y
            xy = np.clip(st*[width,height]-.5,[0,0],[width-1.001,height-1.001])
            x,y = xy.astype(int).T
            t,r = (xy-np.floor(xy)).T[:,:,None]
            below = pix[y,x]*(1-t)+pix[y,x+1]*t
            above = pix[y+1,x]*(1-t)+pix[y+1,x+1]*t
            color = ((1-r)*below+r*above)*tint
            cloth['col'][:,:3] = np.rint(255*np.clip(color,0,1)).astype('u1')
            cloth['col'][:,3] = 255
            f.seek(16)
            cloth.tofile(f)
        mesh['color'] = True

if __name__=='__main__':
    path = data/'scene.json'
    scene = json.loads(path.read_text(encoding='utf-8-sig'))
    bake(scene)
    path.write_text(json.dumps(scene,ensure_ascii=False,separators=(',',':')),encoding='utf-8')
