"""Bake an index-only play-distance LOD using Blender's bundled meshoptimizer."""
import ctypes as ct
from pathlib import Path
import sys
import json
import numpy as np

root = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).resolve().parents[1] / 'Content/AnzuData'
output = Path(sys.argv[2]) if len(sys.argv) > 2 else root / 'GarmentLODs.bin'
library = Path(sys.argv[3]) if len(sys.argv) > 3 else Path(sys.executable).parents[3] / 'blender.shared/meshoptimizer.dll'
simplify = ct.CDLL(str(library)).meshopt_simplifyWithAttributes
P, S = ct.c_void_p, ct.c_size_t
simplify.argtypes = [P,P,S,P,S,S,P,S,P,S,P,S,ct.c_float,ct.c_uint,P]
simplify.restype = S
scene = json.loads((root/'scene.json').read_text(encoding='utf-8-sig'))
targets = {5:.36, 6:.25, 7:.25, 8:.185, 9:.25, 10:.48, 14:.28, 15:.46}
blocks = []
for n in scene['nodes']:
    if n['group'] != 'Avatar' or n['outfit'] != 0 or n['tag'] not in targets:
        continue
    source = (root/scene['meshes'][n['mesh']]['file']).read_bytes()
    count, size, bones, morphs = np.frombuffer(source, '<i4', 4)
    assert bones and not morphs
    vertices = np.frombuffer(source, '<f4', count*9, 16).reshape(-1,9)
    indices = np.frombuffer(source, '<u4', size, 16+36*count)
    out = np.empty_like(indices)
    scale = float(np.ptp(vertices[:,:3],axis=0).max())
    attributes = np.ascontiguousarray(vertices[:,3:8])
    weights = np.array([.022,.022,.022,.038,.038],dtype='<f4')
    error = ct.c_float()
    end = simplify(out.ctypes.data,indices.ctypes.data,size,vertices.ctypes.data,count,36,
                   attributes.ctypes.data,20,weights.ctypes.data,5,None,
                   int(size*targets[n['tag']]/3)*3,.0025/scale,0,ct.byref(error))
    rows, faces = np.unique(out[:end],return_inverse=True)
    assert end and end%3 == 0 and rows.max() < count
    faces = faces.reshape(-1,3)[:,[0,2,1]]
    header = np.array([n['tag'], count, len(rows), end],dtype='<i4')
    blocks.append(header.tobytes()+rows.astype('<i4').tobytes()+faces.astype('<i4').tobytes())
    print(f"tag {n['tag']}: {count} -> {len(rows)} vertices, {end//3} triangles, weighted error {error.value*scale:.5f}")
output.parent.mkdir(parents=True,exist_ok=True)
output.write_bytes(b''.join(blocks))
