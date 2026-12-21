import json
import struct
import runpy
from pathlib import Path
import unreal as u

data=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_content_dir()))/'AnzuData'
surfaces=data.parent.parent/'Art'/'Surfaces'
scene=json.loads((data/'scene.json').read_text(encoding='utf-8-sig'))
materials=scene['materials']
out='/Game/Anzu'
tools=u.AssetToolsHelpers.get_asset_tools()
lib=u.EditorAssetLibrary
edit=u.MaterialEditingLibrary
for folder in ['Textures','Geometry','Materials']:
    if not lib.does_directory_exist(out+'/'+folder):
        lib.make_directory(out+'/'+folder)

def setup(asset,**props):
    for key,value in props.items():
        asset.set_editor_property(key,value)
    return asset

def create(name,cls,factory):
    base=out+'/Materials'
    if lib.does_asset_exist(base+'/'+name):
        return lib.load_asset(base+'/'+name)
    asset=tools.create_asset(name,base,cls,factory())
    if asset is None:
        raise RuntimeError(f'Unable to create {base}/{name}')
    return asset

def save(obj):
    if not lib.save_loaded_asset(obj,False):
        raise RuntimeError(obj.get_name())

def source(path):
    candidate=surfaces/Path(path).name
    return candidate if candidate.is_file() else data/path

def texture_size(path):
    with path.open('rb') as stream:
        if path.suffix.lower()=='.png':
            stream.seek(16)
            return struct.unpack('>II',stream.read(8))
        # JPEG SOF dimensions, skipping embedded profiles.
        stream.seek(2)
        while True:
            tag,size=struct.unpack('>HH',stream.read(4))
            if tag in (0xffc0,0xffc1,0xffc2):
                _,height,width=struct.unpack('>BHH',stream.read(5))
                return width,height
            stream.seek(size-2,1)

# Reuse the existing PBR maps. The additional field is evaluated in metres,
# independently of the UV atlas. One field covers 16.384 m of street.
weather_only = '-anzuweathering' in u.SystemLibrary.get_command_line().lower()
weathering = { 'M_Asphalt':'Pavement', 'M_GlassMist':'Interior',
               'M_Brick':'Facade', 'M_Plaster':'Facade', 'M_Stone':'Facade',
               'M_Concrete':'Facade', 'M_Wall':'Facade', 'M_Paving':'Facade',
               'M_Iron':'Oxide', 'M_Cast':'Oxide', 'M_ParkIron':'Oxide' }

add_avatar_motion=runpy.run_path(str(data.parent.parent/'Tools'/'AvatarMotion.py'))['add_avatar_motion']
motion_only = '-anzumotion' in u.SystemLibrary.get_command_line().lower()
avatar_only = motion_only or '-anzuavatar' in u.SystemLibrary.get_command_line().lower()
avatar_mats = {n['mat'] for n in scene['nodes'] if n['group']=='Avatar' and n['mesh']>=0}
for i in avatar_mats:
    materials[i]['avatar']=True
hosiery_color_only = '-anzuwhitefiber' in u.SystemLibrary.get_command_line().lower()
hosiery_only = hosiery_color_only or '-anzuhosiery' in u.SystemLibrary.get_command_line().lower()
wardrobe_only = hosiery_only or '-anzuwardrobe' in u.SystemLibrary.get_command_line().lower()
fabrics = {
    6: ('Poplin',5.5,.28,.685,.22), 7: ('Twill',3.6,.145,.409,.095),
    8: ('Poplin',6.4,.307,.695,.24), 9: ('Poplin',4.9,.225,.639,.18),
    10: ('Twill',3.6,.145,.409,.095), 15: ('Poplin',5.6,.256,.62,.165),
    12: ('Jersey',2.25,.16,.441,.116),
    21: ('Poplin',5.1,.245,.71,.22), 22: ('Twill',6.7,.27,.715,.225),
    23: ('Twill',7.7,.33,.745,.25), 24: ('Twill',5.9,.29,.78,.31),
    25: ('Jersey',2.25,.16,.441,.116), 27: ('Poplin',5.7,.27,.72,.20)
}
for node in scene['nodes']:
    if node['group']=='Avatar' and node['mesh']>=0 and node['tag'] in fabrics:
        item = materials[node['mat']]
        item['garment'] = node['tag']
        item['detail'] = ''
        if node['tag']==12:
            item['albedo'] = 'Textures/White20D_2K.png'

def textile_code(knit):
    shared = r"""
float3 anchor=float3(CutXY,CutZ.x);
float3 worldPoint=WSDemote(GetWorldPosition(Parameters));
float3 dpdx=ddx(worldPoint);
float3 dpdy=ddy(worldPoint);
float3 n=normalize(Parameters.TangentToWorld[2]);
float3 rowX=cross(dpdy,n);
float3 rowY=cross(n,dpdx);
float invArea=sign(dot(dpdx,rowX))/max(1.e-8,abs(dot(dpdx,rowX)));
float2 slopes;
float value;
float nap;
float relief=DepthScale;
float yieldColor=1.;
"""
    jersey = r"""
float2 field=KnitUV/max(RepeatCm,.1);
float4 yarn=Texture2DSample(YarnMap,YarnMapSampler,field);
float fromEdge=abs(CutZ.y);
float seamAA=clamp(fwidth(fromEdge),.024,.25);
float cuff=1.-smoothstep(WeltWidth-seamAA,WeltWidth+seamAA,fromEdge);
float heel=smoothstep(-1.2,1.4,anchor.x)*(1.-smoothstep(7.4,10.8,anchor.z));
float toe=1.-smoothstep(-12.,-10.6,anchor.x+.16*abs(anchor.y));
float zone=max(heel,toe);
float join=exp(-pow(abs(fromEdge-WeltWidth)/(.07+seamAA),2.));
float ridge=exp(-pow(abs(fromEdge-.17)/(.055+seamAA),2.));
float phase=KnitUV.x*RibCount/36.;
float fade=1.-smoothstep(.16,.57,fwidth(phase));
float rib=cos(6.2831853*phase)*fade*cuff;
float2 fiber=(yarn.rg-.5)*2.;
fiber.x+=.26*sin(6.2831853*phase)*fade*cuff;
float2 jacX=ddx(KnitUV);
float2 jacY=ddy(KnitUV);
slopes=float2(dot(fiber,jacX),dot(fiber,jacY));
float areaRef=max(1.e-8,length(cross(ddx(anchor),ddy(anchor))));
float stretch=clamp(length(cross(dpdx,dpdy))/areaRef,.68,2.2);
float chart=max(1.e-8,abs(jacX.x*jacY.y-jacX.y*jacY.x));
float fit=smoothstep(.38,1.16,areaRef/chart);
float cosEye=saturate(abs(dot(normalize(ToEye),n)));
float3 viewDir=normalize(ToEye);
float3 weft=normalize((dpdx*jacY.y-dpdy*jacX.y)*sign(jacX.x*jacY.y-jacX.y*jacY.x)+1.e-7);
float course=abs(dot(viewDir,weft));
float silk=pow(saturate(1.-course*course),8.)*smoothstep(.06,.56,cosEye);
float rim=pow(1.-cosEye,2.6);
float footprint=length(fwidth(KnitUV));
float yarnDetail=1.-smoothstep(.012,.09,footprint);
float2 driftUV=KnitUV/float2(18.,24.);
float variation=Texture2DSample(YarnMap,YarnMapSampler,driftUV).b-.5;
float stitch=(yarn.b-.5)*yarnDetail;
float extension=clamp(lerp(.82,1.12,fit)*sqrt(stretch),.74,1.42);
float packing=lerp(.79,1.27,smoothstep(.29,.96,CoverMap));
float thickness=OpticalDepth*packing*max(.28,1.+.79*stitch+.19*variation)/extension;
thickness*=1.+.12*zone+.96*join+.25*ridge;
float incidence=rsqrt(.048+.952*cosEye*cosEye);
float strandCover=1.-exp(-thickness*incidence);
FabricOpacity=saturate(lerp(strandCover,.957+.02*rib,cuff));
float3 yarnColor=Dye.rgb*lerp(float3(.887,.937,.993),float3(.979,.988,1.),cuff);
float whiteMask=smoothstep(.16,.70,min(YarnTint.r,min(YarnTint.g,YarnTint.b)));
float fiberValue=saturate(dot(yarnColor,float3(.2126,.7152,.0722)));
float3 whiteThread=float3(1.,.994,.985)*(.64+.36*fiberValue);
yarnColor=lerp(yarnColor,whiteThread,whiteMask*saturate(WhiteFiber));
yarnColor*=1.+.075*stitch+.061*variation+.047*rib-.065*join+.032*ridge;
float3 cloth=yarnColor*(1.+FiberFalloff*.35*rim);
float2 sparkleUV=KnitUV/float2(9.,8.)+float2(step(0.,anchor.y)*.337,.14);
float dots=Texture2DSample(YarnMap,YarnMapSampler,sparkleUV).a;
float glints=smoothstep(.13,.79,dots)*(1.-smoothstep(.014,.064,length(fwidth(sparkleUV))));
glints*=Lustre*(1.-.9*cuff)*smoothstep(.18,.74,cosEye);
float3 grad=(rowX*slopes.x+rowY*slopes.y)*invArea;
float detail=lerp(.27,1.,yarnDetail);
FabricNormal=normalize(n+grad*DepthScale*(detail+.54*cuff)/max(1.,length(grad)));
FabricRough=clamp(YarnRough+.154*cuff+.032*zone-.078*silk+.085*variation-.083*stitch-.13*glints+.032*(1.-yarnDetail),.29,.79);
FabricSpec=saturate(SpecLevel+.13*glints+.047*silk-.11*cuff);
FabricFuzz=sqrt(saturate(yarnColor))*(.42+.13*cuff+FiberFalloff*rim);
float invExposure=clamp(View.OneOverPreExposure,0.,60000.);
float ambientLevel=lerp(.18,1.,smoothstep(35.,480.,invExposure));
float sunFacing=smoothstep(.04,.77,dot(n,KeyDirection.rgb));
float wrapWeight=lerp(.81,1.,cosEye)*(1.-.74*sunFacing);
float whiteBounce=whiteMask*clamp(WhiteShadowLift,0.,.35)*ambientLevel*wrapWeight;
FabricFill=yarnColor*(AmbientFill+invExposure*whiteBounce);
return cloth;
"""
    if knit:
        return shared+jersey
    woven = r"""
float3 panel=anchor/RepeatCm;
float3 cutX=ddx(anchor);
float3 cutY=ddy(anchor);
float3 blend=abs(cross(cutX,cutY));
blend/=max(1.e-10,blend.x+blend.y+blend.z);
blend*=blend;
blend*=blend;
blend/=max(1.e-7,blend.x+blend.y+blend.z);
float4 a=Texture2DSample(YarnMap,YarnMapSampler,panel.yz)-.5;
float4 b=Texture2DSample(YarnMap,YarnMapSampler,panel.xz)-.5;
float4 c=Texture2DSample(YarnMap,YarnMapSampler,panel.xy)-.5;
float3 direction=2.*(float3(0.,a.rg)*blend.x+float3(b.r,0.,b.g)*blend.y+float3(c.rg,0.)*blend.z);
slopes=float2(dot(direction,cutX),dot(direction,cutY));
float2 optical=a.ba*blend.x+b.ba*blend.y+c.ba*blend.z;
value=optical.x;
nap=optical.y;
"""
    return shared+woven+r"""
float3 grad=(rowX*slopes.x+rowY*slopes.y)*invArea;
float area0=max(length(cross(cutX,cutY)),.000001);
float strain=clamp(log2(max(.00001,length(cross(dpdx,dpdy)))/area0),-.8,.8);
float3 sheetNormal=normalize(cross(cutX,cutY)+1.e-7);
float3 clothMap=anchor/max(3.7*RepeatCm,1.);
float2 coarse=Texture2DSample(YarnMap,YarnMapSampler,clothMap.yz).ba*blend.x
             +Texture2DSample(YarnMap,YarnMapSampler,clothMap.xz).ba*blend.y
             +Texture2DSample(YarnMap,YarnMapSampler,clothMap.xy).ba*blend.z-.5;
float fiberAA=1.-smoothstep(.04,.32,max(length(cutX),length(cutY)));
float bend=saturate(length(fwidth(n))/max(length(fwidth(anchor)),.015));
float napLight=dot(abs(sheetNormal),float3(.14,.39,.47));
float glossier=saturate((.78-YarnRough)*3.);
FabricNormal=normalize(n+grad*relief*(.26+.74*fiberAA)/max(1.,length(grad)));
FabricRough=clamp(YarnRough+nap*.21+coarse.y*.19-.055*strain+.024*bend-.05*napLight*glossier,.28,.94);
float3 color=Dye.rgb*(1.+value*.19+coarse.x*.12-.027*bend);
FabricFuzz=sqrt(saturate(color))*(.51+.12*(1.-glossier)+.16*napLight);
return color;
"""

def wear_code(group):
    common = r"""
float3 metres = WSDemote(GetWorldPosition(Parameters))*.01;
float3 aged = Pigment.rgb * (1.+finish.a*GrainTint);
"""
    if group=='Interior':
        return common+r"""
// Each pane uses one unit-wide UV island after U=32. Use the ray through the
// glass for the rear surface, and a nearer plane for drapes and blinds.
float islandID=floor((PaneUV.x-31.75)*.5);
float2 pane=float2(PaneUV.x-32.-2.*islandID,1.-PaneUV.y);
float4 haze=Texture2DSample(WearMap,WearMapSampler,pane*.217+float2(.27,.516));
if(PaneUV.x<31.9) return aged;
float3 rightEdge=normalize(float3(-n.y,n.x,.0001));
float2 origin=(pane-.5)*float2(1.53,1.36)+float2(0.,.36);
float2 ray=-float2(dot(ToEye,rightEdge),ToEye.z)/max(.12,abs(dot(ToEye,n)));
float2 halfRoom=float2(1.63,1.34);
float2 edgeDist=(halfRoom-sign(ray)*origin)/max(.0004,abs(ray));
float roomDepth=min(3.18,min(edgeDist.x,edgeDist.y));
float2 hit=origin+ray*roomDepth;
float rear=step(3.179,roomDepth);
float sideWall=step(edgeDist.x,edgeDist.y)*(1.-rear);
float floorPlane=step(hit.y,-1.339);
float2 nearLayer=origin+ray*.115;
float2 innerLayer=origin+ray*.218;
float3 room=lerp(float3(.044,.038,.032),float3(.126,.110,.087),smoothstep(-1.31,.88,hit.y));
room*=.73+.28*sideWall+.12*rear;
room=lerp(room,float3(.054,.033,.019),floorPlane);
room*=.74+.26*smoothstep(.0,.32,1.34-abs(hit.y));
float phase=frac(sin(islandID*5.372+13.54)*174.41);
float pleat=.5+.5*sin(innerLayer.x*53.+innerLayer.y*.88+phase*6.);
float curtain=smoothstep(.44,.472,abs(innerLayer.x)+.036*pleat+.19*(phase-.5));
float3 cloth=lerp(float3(.122,.127,.112),float3(.247,.214,.163),phase);
room=lerp(room,cloth*(.65+.35*pleat),curtain*.84);
float shade=smoothstep(.51,.56,nearLayer.y+.45*phase);
float louver=smoothstep(.06,.19,frac(nearLayer.y*22.));
room=lerp(room,float3(.113,.106,.095)*(.47+.48*louver),shade);
float rim=min(min(pane.x,1.-pane.x),min(pane.y,1.-pane.y));
float dust=.044*haze.a+.081*(1.-smoothstep(.0,.066,rim));
FineNormal=normalize(float3(FineNormal.xy*.18,FineNormal.z));
FineRough=.079+dust;
return lerp(aged,room*float3(.79,.915,.98),.72)*(1.-dust);
"""
    if group=='Pavement':
        return common+r"""
float2 uvRoad=metres.xy/16.384;
float4 large=Texture2DSample(WearMap,WearMapSampler,uvRoad*float2(.436,.531)+.317);
float2 wearUV=uvRoad+float2(large.b-.5,large.a-.35)*.0024;
float4 wear=Texture2DSample(WearMap,WearMapSampler,wearUV);
float2 adjacent=float2(1./4096.,0.);
float gxRoad=Texture2DSample(WearMap,WearMapSampler,wearUV+adjacent).g;
float gyRoad=Texture2DSample(WearMap,WearMapSampler,wearUV+adjacent.yx).g;
float3 rut=float3(gxRoad-wear.g,gyRoad-wear.g,0.)*.41;
float2 tang=float2(dot(rut,Parameters.TangentToWorld[0]),dot(rut,Parameters.TangentToWorld[1]));
float sealed=wear.r*smoothstep(.12,.62,large.b);
float split=wear.g*(.49+.51*saturate(large.b+.15));
FineNormal=normalize(float3(FineNormal.xy*(1.-.32*sealed)+tang,FineNormal.z));
FineRough=clamp(FineRough+(wear.b-.5)*.18-.115*sealed+.064*split,.37,.98);
aged*=1.+(large.b-.5)*.34+(wear.b-.5)*.27;
aged*=lerp(float3(1.,1.,1.),float3(.647,.68,.715),sealed);
return aged*(1.-.59*split);
"""
    vertical=r"""
float2 xy=float2(dot(metres.xy,float2(.887,.972)), -metres.z);
float4 coat=Texture2DSample(WearMap,WearMapSampler,xy/float2(9.61,6.771));
float4 patina=Texture2DSample(WearMap,WearMapSampler,metres.xy/7.879+float2(.319,.174));
float downpour=saturate(coat.a*.89+coat.b*.39-.22)*(1.-abs(n.z));
float grit=lerp(coat.b,patina.b,abs(n.z))-.5;
"""
    if group=='Facade':
        return common+vertical+r"""
float stain=saturate(downpour*.88+grit*.25);
FineRough=clamp(FineRough+.12*grit-.043*stain,.28,.98);
return aged*(1.+.234*grit)*(1.-stain*float3(.168,.167,.191));
"""
    return common+vertical+r"""
float scuff=smoothstep(.51,.86,patina.a*.58+coat.a*.42+finish.b*.33);
float oxide=smoothstep(.59,.994,downpour+grit*.29);
FineRough=clamp(FineRough+.129*oxide-.112*scuff+.14*grit,.19,.94);
return lerp(aged*(1.+.17*grit)+.023*scuff,float3(.173,.072,.036),.32*oxide);
"""

def build_textures():
    paths={'Ripple.png':'normal','LeafFilm.png':'normal',
           'wood_table_001.jpg':'albedo','wood_table_001-normal.jpg':'normal',
           'wood_table_001-mask.png':'mask'}
    paths.update({key+'.png':'mask' for key in ('Mineral','Timber','Satin','Glaze')})
    for m in materials:
        for key in ('albedo','normal','mask','detail'):
            if m[key]:
                paths[m[key]]=key
    paths['YamateWear.png']='mask'
    yarn_paths={'Anzu'+item[0]+'.png' for item in fabrics.values()}
    if wardrobe_only:
        paths={k:v for k,v in paths.items() if any(m.get('garment') and m['albedo']==k for m in materials)}
    if not weather_only:
        paths.update({k:'mask' for k in yarn_paths})
    if hosiery_only:
        paths={'AnzuJersey.png':'mask','Textures/0075.png':'albedo','Textures/White20D_2K.png':'albedo'}
    if avatar_only:
        paths={k:v for k,v in paths.items() if k in yarn_paths or
               any(materials[i][role]==k for i in avatar_mats for role in maps)}
    result={}
    tasks=[]
    for path,role in sorted(paths.items()):
        if motion_only or hosiery_color_only or (wardrobe_only and path not in yarn_paths and path!='Textures/White20D_2K.png'):
            result[path]=lib.load_asset(out+'/Textures/T_'+Path(path).stem.replace('-','_'))
            continue
        if weather_only and path!='YamateWear.png':
            result[path]=lib.load_asset(out+'/Textures/T_'+Path(path).stem.replace('-','_'))
            continue
        task=setup(u.AssetImportTask(),automated=True,async_=False,save=False,
                   replace_existing=True,replace_existing_settings=True,
                   filename=str(source(path)),destination_path=out+'/Textures',
                   destination_name='T_'+Path(path).stem.replace('-','_'))
        tasks.append((path,role,task))
    tools.import_asset_tasks([t for _,_,t in tasks])
    for path,role,task in tasks:
        tex=next((obj for obj in task.get_objects() if isinstance(obj,u.Texture2D)),None)
        if tex is None:
            raise RuntimeError(f'No Texture2D imported from {path}')
        setup(tex,virtual_texture_streaming=False,never_stream=False,lod_bias=0)
        width,height=texture_size(source(path))
        if min(width,height)<2048:
            # Preserve normalized UVs and the original source. Build the full mip
            # chain even for irregular atlas sizes like 384x492 and 2048x320.
            setup(tex,power_of_two_mode=u.TexturePowerOfTwoSetting.RESIZE_TO_SPECIFIC_RESOLUTION,
                  resize_during_build_x=max(width,2048),resize_during_build_y=max(height,2048),
                  mip_gen_settings=u.TextureMipGenSettings.TMGS_FROM_TEXTURE_GROUP)
            u.log(f'Anzu build resize {path} from {width}x{height}')
        if role=='normal':
            setup(tex,compression_settings=u.TextureCompressionSettings.TC_NORMALMAP,srgb=False,flip_green_channel=True)
        elif role in ('mask','detail'):
            setup(tex,compression_settings=u.TextureCompressionSettings.TC_MASKS,srgb=False)
        else:
            setup(tex,compression_settings=u.TextureCompressionSettings.TC_DEFAULT,srgb=True)
        save(tex)
        result[path]=tex
    return result

def kind(m):
    if m.get('garment') in (12,25):
        return 'Nylon'
    if m['shader'].startswith('Yamate/'):
        return 'Water'
    if m['translucent']:
        return 'Glass'
    return 'Cut' if m['cutoff'] else 'Solid'

maps=('albedo','normal','mask','detail')
textures=build_textures()

# Grain wavelength in centimetres, slope gain, roughness spread and pigment gain.
profiles={'Mineral':(118.,.54,.43,.46),'Timber':(62.,.31,.36,.31),
          'Glaze':(40.,.16,.22,.10),'Satin':(32.,.22,.29,.12)}
def finish(m):
    if kind(m)!='Solid':
        return None
    label=m['label']
    if label in ('M_Oak','M_Honey','M_DarkOak','M_Walnut','M_Wenge'):
        m.update(albedo='wood_table_001.jpg',normal='wood_table_001-normal.jpg',
                 mask='wood_table_001-mask.png',normalScale=.38)
    if label in ('M_Brass','M_Iron','M_Gold','M_Silver','M_Cast','M_Radiator','M_Chrome',
                 'M_ParkIron','M_SlateRib','CatchChrome','CatchRail','Door-m89-323b43'):
        return 'Satin'
    if label in ('M_Enamel','M_Porcelain','M_Tile','M_BlueTile','M_Cobalt','M_Azure','M_Celadon',
                 'M_Shell','M_Bath','M_Sash','M_GateTile','M_Vermilion','CatchRose','CatchMilk',
                 'CatchMint','CatchCoral','M_GlassMist','M_Sill','M_Trim'):
        return 'Glaze'
    if label in ('M_Pine','M_Eave') or Path(m['albedo']).stem in ('0003','0019','0043','wood_table_001'):
        return 'Timber'
    if (Path(m['albedo']).stem in ('0000','0011','0013','0016','0027','0028','0033','0038','0046')
        or Path(m['normal']).stem in ('0006','0036') or label in ('M_SlateRoof','M_Slate','M_Terracotta','M_Grout')):
        return 'Mineral'
    return None

for item in materials:
    item['finish']=finish(item)

def usage(mat,flag):
    if hasattr(edit,'set_base_material_usage'):
        edit.set_base_material_usage(mat,flag,True)
    else:
        edit.set_material_usage(mat,flag)

def master(m):
    mode=kind(m)
    flags=''.join(k[0] for k in maps if m[k])
    name='M_'+mode+'_'+(flags or 'V')
    family=m['finish']
    garment=m.get('garment')
    if garment:
        textile,repeat_cm,depth,roughness,fuzz=fabrics[garment]
        name+='_'+textile
        if textile=='Jersey':
            name+='_'+str(garment)
    if family:
        name+='_'+family
    wear=weathering.get(m['label'])
    if wear:
        name+='_'+wear
    if mode=='Cut':
        name+='_%03d'%round(m['cutoff']*1000)
    skinned=m.get('avatar') and mode in ('Solid','Cut')
    if skinned and not garment:
        name+='_Character'
    if name in masters:
        return masters[name]
    if avatar_only and not garment and not skinned and lib.does_asset_exist(out+'/Materials/'+name):
        masters[name]=lib.load_asset(out+'/Materials/'+name)
        return masters[name]
    mat=create(name,u.Material,u.MaterialFactoryNew)
    edit.delete_all_material_expressions(mat)
    setup(mat,two_sided=True)
    if mode in ('Water','Glass','Nylon'):
        setup(mat,blend_mode=u.BlendMode.BLEND_TRANSLUCENT,
              translucency_lighting_mode=u.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    if mode=='Cut':
        setup(mat,blend_mode=u.BlendMode.BLEND_MASKED,opacity_mask_clip_value=m['cutoff'])
    usage(mat,u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
    if mode in ('Solid','Cut'):
        usage(mat,u.MaterialUsage.MATUSAGE_NANITE)

    def expr(name,x,y,**args):
        obj=edit.create_material_expression(mat,getattr(u,'MaterialExpression'+name),x,y)
        return setup(obj,**args)
    def connect(value,outlet,other,pin):
        if isinstance(pin,int):
            pin=edit.get_material_expression_input_names(other)[pin]
        if not edit.connect_material_expressions(value,outlet,other,pin):
            raise RuntimeError(f'{name} {value.get_name()} {outlet} -> {other.get_name()} {pin}')
    def output(value,prop,channel=''):
        if not edit.connect_material_property(value,channel,getattr(u.MaterialProperty,'MP_'+prop)):
            raise RuntimeError(name+' '+prop)
    def multiply(a,b,x,y,ca='',cb=''):
        mul=expr('Multiply',x,y)
        connect(a,ca,mul,'A')
        connect(b,cb,mul,'B')
        return mul
    def scalar(key,val,y,x=-820):
        return expr('ScalarParameter',x,y,parameter_name=key,default_value=val)
    def remap(source,channel,low,high,x,y):
        mix=expr('LinearInterpolate',x,y,const_a=low,const_b=high)
        connect(source,channel,mix,'Alpha')
        return mix
    def sample(key,y,typ):
        t=expr('TextureSampleParameter2D',-1150,y,parameter_name=key,texture=textures[m[key]],sampler_type=typ)
        coords=uv
        if key=='detail':
            coords=multiply(uv0,scalar('WeaveRepeat',1.,2030,-1930),-1550,1910)
        connect(coords,'',t,0)
        return t
    def pair(a,b,y,default):
        joined=expr('AppendVector',-2070,y)
        connect(scalar(a,default,y,-2390),'',joined,0)
        connect(scalar(b,default,y+150,-2390),'',joined,1)
        return joined
    if flags or mode=='Water':
        uv0=expr('TextureCoordinate',-1950,-240)
        scale=multiply(uv0,pair('TileU','TileV',-720,1.),-1720,-420)
        uv=expr('Add',-1480,-170)
        connect(scale,'',uv,'A')
        connect(pair('OffsetU','OffsetV',-1110,0.),'',uv,'B')
    vc=expr('VertexColor',-980,220)
    tint=expr('VectorParameter',-980,-50,parameter_name='Tint',default_value=u.LinearColor(1,1,1,1))
    base=tint if garment in (12,25) else multiply(vc,tint,-680,50)
    if m['albedo']:
        albedo=sample('albedo',-410,u.MaterialSamplerType.SAMPLERTYPE_COLOR)
        base=multiply(base,albedo,-430,20)
        if mode=='Cut':
            output(albedo,'OPACITY_MASK','A')
    elif mode=='Cut':
        output(vc,'OPACITY_MASK','A')
    if m['detail']:
        detail=sample('detail',1820,u.MaterialSamplerType.SAMPLERTYPE_MASKS)
        grain=remap(detail,'R',.933,1.067,-640,1830)
        base=multiply(base,grain,-180,10)
    if garment not in (12,25):
        output(multiply(base,scalar('Fill',0.,590),-200,310),'EMISSIVE_COLOR')
    metal=scalar('Metal',0.,790)
    if m['mask']:
        mask=sample('mask',810,u.MaterialSamplerType.SAMPLERTYPE_MASKS)
        output(remap(mask,'G',.31,1.,-450,1130),'AMBIENT_OCCLUSION')
        metal=multiply(metal,mask,-450,760,'','R')
        rough=remap(mask,'A',.941,.43,-450,960)
    else:
        rough=scalar('Rough',.65,980)
    if m['detail']:
        rough=multiply(rough,remap(detail,'B',1.07,.93,-650,2080),-325,1000)
    output(metal,'METALLIC')
    if m['normal'] or family:
        mix=expr('Constant3Vector',-800,1290,constant=u.LinearColor(0,0,1,1))
    if m['normal']:
        n=sample('normal',1390,u.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        flat=mix
        mix=expr('LinearInterpolate',-380,1350)
        connect(flat,'',mix,'A')
        connect(n,'',mix,'B')
        connect(scalar('Relief',.5,1510),'',mix,'Alpha')
    if garment:
        knit = textile=='Jersey'
        setup(mat,shading_model=u.MaterialShadingModel.MSM_DEFAULT_LIT if knit else u.MaterialShadingModel.MSM_CLOTH,
              tangent_space_normal=False,two_sided=not knit)
        fabric=expr('Custom',-110,1160,description=textile+' yarn',
                    output_type=u.CustomMaterialOutputType.CMOT_FLOAT3)
        sources=[
            ('CutXY',expr('TextureCoordinate',-1480,1820,coordinate_index=1)),
            ('CutZ',expr('TextureCoordinate',-1480,1960,coordinate_index=2)),
            ('Dye',base),
            ('YarnMap',expr('TextureObject',-1510,2210,texture=textures['Anzu'+textile+'.png'],
                            sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS)),
            ('RepeatCm',scalar('RepeatCm',repeat_cm,2330)),
            ('DepthScale',scalar('YarnDepth',depth,2470)),
            ('YarnRough',rough)]
        if knit:
            sources += [('KnitUV',expr('TextureCoordinate',-1460,1620,coordinate_index=3)),
                        ('OpticalDepth',scalar('OpticalDepth',.43,3780)),
                        ('RibCount',scalar('RibCount',96.,2600)),
                        ('WeltWidth',scalar('WeltWidth',2.25,2740)),
                        ('ToEye',expr('CameraVectorWS',-1510,2760)),
                        ('FiberFalloff',scalar('FiberFalloff',.22,3220)),
                        ('Lustre',scalar('Lustre',.66,3370)),
                        ('SpecLevel',scalar('FibreSpecular',.405,3520)),
                        ('AmbientFill',scalar('Fill',.012,3670)),
                        ('YarnTint',tint),
                        ('WhiteFiber',scalar('WhiteFiber',.93,3940)),
                        ('WhiteShadowLift',scalar('WhiteShadowLift',.22,4090)),
                        ('KeyDirection',expr('VectorParameter',-1440,4250,parameter_name='KeyDirectionWS',
                                             default_value=u.LinearColor(0,0,1,1),
                                             use_custom_primitive_data=True,primitive_data_index=8))]
            edit.add_custom_input(fabric,'CoverMap')
            connect(albedo if garment==12 else vc,'A',fabric,'CoverMap')
            edit.add_custom_output(fabric,'FabricOpacity',u.CustomMaterialOutputType.CMOT_FLOAT1)
            edit.add_custom_output(fabric,'FabricSpec',u.CustomMaterialOutputType.CMOT_FLOAT1)
            edit.add_custom_output(fabric,'FabricFill',u.CustomMaterialOutputType.CMOT_FLOAT3)
        for key,src in sources:
            edit.add_custom_input(fabric,key)
            connect(src,'',fabric,key)
        for key,typ in [('FabricNormal','FLOAT3'),('FabricRough','FLOAT1'),('FabricFuzz','FLOAT3')]:
            edit.add_custom_output(fabric,key,getattr(u.CustomMaterialOutputType,'CMOT_'+typ))
        fabric.set_editor_property('code',textile_code(knit))
        output(fabric,'BASE_COLOR')
        output(fabric,'NORMAL','FabricNormal')
        output(fabric,'ROUGHNESS','FabricRough')
        if knit:
            output(fabric,'OPACITY','FabricOpacity')
            output(fabric,'SPECULAR','FabricSpec')
            output(fabric,'EMISSIVE_COLOR','FabricFill')
        else:
            output(fabric,'SUBSURFACE_COLOR','FabricFuzz')
            output(scalar('FibreSpecular',.31,2890),'SPECULAR')
            output(scalar('FuzzWeight',fuzz,3040),'CUSTOM_DATA_0' if hasattr(u.MaterialProperty,'MP_CUSTOM_DATA_0') else 'CUSTOM_DATA0')
    elif family:
        # World projection keeps micro-relief at real scale on stretched UVs.
        # Transform slopes to the mesh tangent frame before mixing the scan.
        field=expr('TextureObject',-770,2440,texture=textures[family+'.png'],
                   sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS)
        length,gain,spread,tone=profiles[family]
        grain=expr('Custom',-70,740,description=family+' surface relief',
                   output_type=u.CustomMaterialOutputType.CMOT_FLOAT3)
        for key,src in [('FineField',field),('LayerTS',mix),('Pigment',base),('OldRough',rough),
                        ('GrainScale',scalar('GrainScale',1./length,2750)),
                        ('GrainDepth',scalar('GrainDepth',gain,2900)),
                        ('GrainWidth',scalar('GrainWidth',spread,3050)),
                        ('GrainTint',scalar('GrainTint',tone,3200))]:
            edit.add_custom_input(grain,key)
            connect(src,'',grain,key)
        edit.add_custom_output(grain,'FineNormal',u.CustomMaterialOutputType.CMOT_FLOAT3)
        edit.add_custom_output(grain,'FineRough',u.CustomMaterialOutputType.CMOT_FLOAT1)
        if wear:
            wear_map=expr('TextureObject',-770,3520,texture=textures['YamateWear.png'],
                          sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS)
            edit.add_custom_input(grain,'WearMap')
            connect(wear_map,'',grain,'WearMap')
            if wear=='Interior':
                for key,src in [('PaneUV',expr('TextureCoordinate',-760,3800)),
                                ('ToEye',expr('CameraVectorWS',-760,3950))]:
                    edit.add_custom_input(grain,key)
                    connect(src,'',grain,key)
        grain.set_editor_property('code',r"""
float3 p=WSDemote(GetWorldPosition(Parameters))*GrainScale;
float3 n=normalize(Parameters.TangentToWorld[2]);
float3 w=pow(abs(n),4.);
w/=max(.0001,w.x+w.y+w.z);
float4 gx=Texture2DSample(FineField,FineFieldSampler,p.yz)-.5;
float4 gy=Texture2DSample(FineField,FineFieldSampler,p.xz)-.5;
float4 gz=Texture2DSample(FineField,FineFieldSampler,p.xy)-.5;
float3 slope=float3(0.,gx.rg)*w.x+float3(gy.r,0.,gy.g)*w.y+float3(gz.rg,0.)*w.z;
float2 ts=float2(dot(slope,Parameters.TangentToWorld[0]),dot(slope,Parameters.TangentToWorld[1]));
FineNormal=normalize(float3(LayerTS.xy+ts*GrainDepth,max(.10,LayerTS.z)));
float4 finish=gx*w.x+gy*w.y+gz*w.z;
FineRough=clamp(OldRough+finish.b*GrainWidth,.045,.99);
"""+(wear_code(wear) if wear else 'return Pigment*(1.+finish.a*GrainTint);'))
        output(grain,'BASE_COLOR')
        output(grain,'NORMAL','FineNormal')
        output(grain,'ROUGHNESS','FineRough')
    else:
        output(base,'BASE_COLOR')
        output(rough,'ROUGHNESS')
        if m['normal']:
            output(mix,'NORMAL')
    if mode in ('Water','Glass'):
        fresnel=expr('Fresnel',-1050,1780)
        alpha=expr('LinearInterpolate',-400,1820,const_b=.85)
        connect(scalar('Transparency',.35,2010),'',alpha,'A')
        connect(fresnel,'',alpha,'Alpha')
        output(alpha,'OPACITY')
    if mode=='Water':
        npath='Ripple.png'
        wave=[]
        for i,(x,y) in enumerate(((.038,.016),(-.032,.041))):
            scroll=expr('Panner',-1500,2310+i*350,speed_x=x,speed_y=y)
            coords=uv if i==0 else multiply(uv,expr('Constant',-2140,2640,r=2.47),-1820,2640)
            connect(coords,'',scroll,0)
            tex=expr('TextureSample',-1120,2310+i*350,texture=textures[npath],sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL)
            connect(scroll,'',tex,0)
            wave.append(tex)
        avg=expr('LinearInterpolate',-740,2340,const_alpha=.5)
        for t,key in zip(wave,('A','B')):
            connect(t,'',avg,key)
        damp=expr('LinearInterpolate',-420,2340,const_alpha=.16)
        connect(expr('Constant3Vector',-770,2650,constant=u.LinearColor(0,0,1,1)),'',damp,'A')
        connect(avg,'',damp,'B')
        output(damp,'NORMAL')
    if skinned:
        add_avatar_motion(mat)
    errors=edit.recompile_material(mat)
    if errors:
        raise RuntimeError(name+' shader compilation failed\n'+'\n'.join(map(str,errors)))
    save(mat)
    masters[name]=mat
    return mat

masters={}
for index,m in enumerate(materials):
    if avatar_only and index not in avatar_mats:
        continue
    if motion_only and m.get('garment') in (12,25):
        continue
    if hosiery_only and m.get('garment') not in (12,25):
        continue
    if wardrobe_only and 'garment' not in m:
        continue
    if weather_only and m['label'] not in weathering:
        continue
    parent=master(m)
    inst=create('MI_%04d'%index,u.MaterialInstanceConstant,u.MaterialInstanceConstantFactoryNew)
    edit.set_material_instance_parent(inst,parent)
    edit.clear_all_material_instance_parameters(inst)
    mode=kind(m)
    water=mode=='Water'
    sea=m['shader']=='Yamate/Pacific'
    tint=[max(0,m['tint'][k])**2.2 for k in 'rgb']
    school_socks=m.get('garment')==25 and m['label']=='Costume-21-25'
    if school_socks:
        tint=[.705,.714,.786]
    if water:
        tint=[.015,.155,.225] if sea else [.13,.54,.59]
    edit.set_material_instance_vector_parameter_value(inst,'Tint',u.LinearColor(*tint,1.))
    fill=min(max(m['emission'][k] for k in 'rgb')/4000,.35)
    params={'Fill':fill,'Metal':m['metallic']}
    if water or any(m[k] for k in maps):
        repeat=.51 if sea else 1.58
        params.update(TileU=repeat if water else m['tiling']['x'],TileV=repeat if water else m['tiling']['y'],
                      OffsetU=m['offset']['x'],OffsetV=1.-m['tiling']['y']-m['offset']['y'])
    if not m['mask']:
        params['Rough']=.075 if water else max(.055,1.-m['smooth'])
    if m['normal']:
        params['Relief']=m['normalScale']
    if m['detail']:
        params['WeaveRepeat']=8. if '0026' in m['detail'] else 3.5
        if m['label'].startswith('Costume-'):
            params['WeaveRepeat']=42. if m['label'].endswith('-25') else 28.
    if mode in ('Water','Glass'):
        params['Transparency']=(.88 if sea else .42) if water else m['tint']['a']
    if 'garment' in m:
        tag=m['garment']
        textile,repeat_cm,depth,roughness,fuzz=fabrics[tag]
        params.update(Fill=.012,RepeatCm=repeat_cm,YarnDepth=depth,Rough=roughness,
                      FuzzWeight=fuzz,FibreSpecular=.37 if tag in (7,10) else .29)
        if textile=='Jersey':
            params.update(RibCount=196. if tag==25 else 180.,WeltWidth=2.05 if tag==25 else 2.25,
                          FiberFalloff=.32,Lustre=.46,FibreSpecular=.393,
                          OpticalDepth=.416,Fill=.033,WhiteFiber=.93,WhiteShadowLift=.22)
            if tag==25:
                params.update(OpticalDepth=.94,Rough=.48,Lustre=.34)
            if school_socks:
                params['WhiteFiber']=.50
    for k,v in params.items():
        edit.set_material_instance_scalar_parameter_value(inst,k,float(v))
    for k in maps:
        if m[k]:
            edit.set_material_instance_texture_parameter_value(inst,k,textures[m[k]])
    edit.update_material_instance(inst)
    save(inst)
u.log('Anzu materials complete: %d masters, %d textures'%(len(masters),len(textures)))
