"""Run from Blender with anri_OL.blend open. Keep the source wardrobe intact."""
import sys,struct,json
from pathlib import Path
import bpy
import numpy as np
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parent))
import ImportAnzBody as body
from Tailor import data
out=data/'Anri'/'Office'
out.mkdir(exist_ok=True)
parts=[]

def save(label,tag,mat,mesh,mask=None,flat=None,colors=None,corrections=()):
    v,sk,tri=mesh
    if mask is not None:
        tri=tri[mask]
    if colors is None:
        idx,inv=np.unique(tri,return_inverse=True)
        values=v[idx]
    else:
        keys=np.column_stack((tri.ravel(),np.repeat(colors,3)))
        pairs,inv=np.unique(keys,axis=0,return_inverse=True)
        idx=pairs[:,0]
        values=v[idx]
        values['col'][:,:3]=palette[pairs[:,1]]
    if tag==1:
        # The school model owns the body. Transfer only the shoe delta by source
        # vertex order, before duplicating that section for the office costume.
        with (data/'Anri'/(label+'.anz')).open('rb') as original:
            nv,nt,_,_=struct.unpack('<4i',original.read(16))
            base=np.fromfile(original,body.vertex,nv)
            original.read(nt*4)
            skin=np.fromfile(original,body.influence,nv)
        if flat is not None:
            base['p']+=values['p']-flat[idx]
        values=base
        sk=sk.copy()
        sk[idx]=skin
    if tag==25:
        # Coverage of plain nylon with a denser reinforced toe, heel and waistband.
        x,h,d=values['p'].T
        edge=np.clip((h-.844)/.039,0,1)
        foot=np.maximum(np.clip((-d-.100)/.035,0,1),np.clip((d-.010)/.047,0,1))*np.clip((.151-h)/.054,0,1)
        values['col'][:,3]=np.rint(143+110*np.maximum(edge,foot))
    path=out/(label+'.anz')
    with path.open('wb') as dst:
        dst.write(struct.pack('<4i',len(idx),tri.size,1,int(flat is not None)+len(corrections)))
        values.tofile(dst)
        inv.ravel().astype('<i4').tofile(dst)
        sk[idx].tofile(dst)
        if flat is not None:
            (flat[idx]-values['p']).astype('<f4').tofile(dst)
        for code,delta in corrections:
            delta[idx].astype('<f4').tofile(dst)
    part=dict(tag=tag,outfit=0,file='Anri/Office/'+path.name,label=label)
    if corrections:
        part['correctives']=[code for code,delta in corrections]
    part['mat' if isinstance(mat,int) else 'material']=mat
    parts.append(part)
    print('Anri OL',label,len(idx),tri.size//3,flush=True)

arm=bpy.data.objects['Armature']
arm.data.pose_position='REST'
objs=[o for o in bpy.data.objects if o.type=='MESH' and o.name.startswith('OL.')]
# Codes are shared with the per-side pose drivers in AnzuRig.
families=['Underarm ease','Reach','Side ease','Cuff clearance','Walking ease']
codes={name+'.'+side:2*i+j for i,name in enumerate(families) for j,side in enumerate('LR')}
for o in [bpy.data.objects['body'],*objs]:
    for m in o.modifiers:
        panel=o.name.split(' ')[0] in ('OL.01','OL.04','OL.05')
        m.show_viewport=not panel and m.type=='SOLIDIFY' and 'Ink' not in m.name and m.thickness>0
    keys=o.data.shape_keys
    if keys and o.name.startswith('OL.'):
        if keys.animation_data:
            for driver in keys.animation_data.drivers:
                if any(driver.data_path=='key_blocks["'+label+'"].value' for label in codes):
                    driver.mute=True
        for k in keys.key_blocks:
            if k.name in codes:
                k.value=0.
graph=bpy.context.evaluated_depsgraph_get()

def slots(obj):
    m=obj.evaluated_get(graph).data
    m.calc_loop_triangles()
    return np.asarray([m.polygons[t.polygon_index].material_index for t in m.loop_triangles])

source=bpy.data.objects['body']
heel=source.data.shape_keys.key_blocks['OL • heel lift']
heel.value=1.
graph.update()
raised=body.surface('body',graph)
knit=slots(source)==2
heel.value=0.
graph.update()
flat=body.surface('body',graph)
v,sk,tri=raised
center=flat[0]['p'][tri].mean(1)
lower=(center[:,1]<.877)&(abs(center[:,0])<.18)
arms=~lower & (abs(center[:,0])>=.166)
save('legs',1,271,raised,lower,flat[0]['p'])
save('arms',1,272,raised,arms)
save('Black50D',25,'OfficeNylon',raised,knit,flat[0]['p'])
from OfficeWaist import trim
trim(out/'Black50D.anz')
# Keep the existing Anri torso across both outfits.
for ob in objs:
    name=ob.name
    key=name.split(' ')[0]
    material='M_Solid_V_Poplin'
    tag=21
    if key in ('OL.04','OL.05'):
        material='M_Solid_V_Twill'
        tag=23 if key=='OL.04' else 27
    elif key=='OL.06':
        material='OfficeSilk'
    elif key in ('OL.07','OL.08'):
        material='M_AnriPins'
        if key=='OL.07': tag=26
    ids=[]
    mesh=body.surface(name,graph,source_ids=ids)
    corrections=[]
    colors=slots(ob)
    # Freeze UV and hard-normal seams at rest. The solidified mesh keeps its
    # vertex order even where its loop normals split differently after bending.
    if ob.data.shape_keys:
        for k in ob.data.shape_keys.key_blocks:
            if k.name not in codes:
                continue
            k.value=1.
            graph.update()
            posed=ob.evaluated_get(graph)
            trans=np.array(posed.matrix_world)
            xyz=np.asarray([v.co[:] for v in posed.data.vertices])
            p=body.to_game(xyz @ trans[:3,:3].T + trans[:3,3])
            body.pose(arm,p,body.bind(posed,p))
            corrections.append((codes[k.name],p[ids[0]]-mesh[0]['p']))
            k.value=0.
            graph.update()
    palette=np.rint(255*np.array([m.diffuse_color[:3] for m in ob.data.materials])).astype('u1')
    save(key,tag,material,mesh,colors=colors,corrections=corrections)
(out/'outfit.json').write_text(json.dumps(dict(pieces=parts),indent=2),encoding='utf-8')
