"""Master materials for Yamate stone, copper, spray and bark."""
import unreal as u
from pathlib import Path
import runpy

base=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
wave=runpy.run_path(str(base/'Tools/WaterSurface.py'))['_IMPULSE']

def textures(lib,tools):
    for name in ['BasinImpulse','HonedAggregate','ParkRhizome','SashProfiles']+(['YamateRunoff'] if (base/'Art/Surfaces/YamateRunoff.png').exists() else []):
        target='/Game/Anzu/Textures'
        task=u.AssetImportTask()
        for prop,val in dict(automated=True,async_=False,save=False,replace_existing=True,replace_existing_settings=True,
                             filename=str(base/'Art/Surfaces'/(name+'.png')),destination_path=target,destination_name='T_'+name).items():
            task.set_editor_property(prop,val)
        tools.import_asset_tasks([task])
        tex=next(t for t in task.get_objects() if isinstance(t,u.Texture2D))
        tex.set_editor_property('srgb',False)
        tex.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_MASKS)
        tex.set_editor_property('virtual_texture_streaming',False)
        if name=='BasinImpulse':
            tex.set_editor_property('never_stream',True)
            tex.set_editor_property('mip_gen_settings',u.TextureMipGenSettings.TMGS_NO_MIPMAPS)
        if not lib.save_loaded_asset(tex,False): raise RuntimeError(name)

def build(edit,lib,master,attach):
    def graph(asset,code,sources,transparent=False):
        def node(kind,x,y,**params):
            expr=edit.create_material_expression(asset,getattr(u,'MaterialExpression'+kind),x,y)
            for key,val in params.items():expr.set_editor_property(key,val)
            return expr
        asset.set_editor_property('two_sided',True)
        asset.set_editor_property('tangent_space_normal',False)
        edit.set_base_material_usage(asset,u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES,True)
        if transparent:
            asset.set_editor_property('blend_mode',u.BlendMode.BLEND_TRANSLUCENT)
            asset.set_editor_property('translucency_lighting_mode',u.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
            asset.set_editor_property('compute_fog_per_pixel',True)
            asset.set_editor_property('refraction_method',u.RefractionMode.RM_PIXEL_NORMAL_OFFSET)
        else:
            edit.set_base_material_usage(asset,u.MaterialUsage.MATUSAGE_NANITE,True)
        vec=u.CustomMaterialOutputType.CMOT_FLOAT3
        scalar=u.CustomMaterialOutputType.CMOT_FLOAT1
        shader=node('Custom',-490,0,description=asset.get_name(),output_type=vec)
        for j,(pin,src) in enumerate(sources.items()):
            x,y=-1220,j*230-400
            if src.startswith('@'):
                value=node(src[1:],x,y)
            else:
                typ='MASKS' if src in ['BasinImpulse','HonedAggregate','YamateWear','YamateRunoff','ParkRhizome','SashProfiles'] else 'COLOR'
                if src.endswith('_nor_dx'):typ='NORMAL'
                if src.endswith('_arm'):typ='MASKS'
                value=node('TextureObject',x,y,texture=lib.load_asset('/Game/Anzu/Textures/T_'+src),
                           sampler_type=getattr(u.MaterialSamplerType,'SAMPLERTYPE_'+typ))
            edit.add_custom_input(shader,pin)
            if not edit.connect_material_expressions(value,'',shader,pin):raise RuntimeError(pin)
        outputs={'':'BASE_COLOR','FinishNormal':'NORMAL','RoughOut':'ROUGHNESS','SpecOut':'SPECULAR'}
        if transparent: outputs.update(CoverageOut='OPACITY',RefractOut='REFRACTION')
        else: outputs.update(MetalOut='METALLIC',OcclusionOut='AMBIENT_OCCLUSION')
        for pin,prop in outputs.items():
            if pin:edit.add_custom_output(shader,pin,vec if pin=='FinishNormal' else scalar)
            if not edit.connect_material_property(shader,pin,getattr(u.MaterialProperty,'MP_'+prop)):raise RuntimeError(prop)
        if asset.get_name()=='M_YamateLeaf':
            asset.set_editor_property('shading_model',u.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
            edit.add_custom_output(shader,'Through',vec)
            if not edit.connect_material_property(shader,'Through',u.MaterialProperty.MP_SUBSURFACE_COLOR):raise RuntimeError('Transmission')
        shader.set_editor_property('code',code)

    runpy.run_path(str(base/'Tools/YamateSurfaces.py'))['dress'](graph,master,attach)
    foundation="""
float3 p=WSDemote(GetWorldPosition(Parameters))*.01;
float3 geo=normalize(Parameters.TangentToWorld[2]);
float2 area=p.xy-float2(4.4,-16.8);
float distancePool=length(area);
float theta=atan2(area.y,area.x);
float edge=distancePool-(3.56+.27*cos(4.*theta)-.11*cos(8.*theta)+.043*cos(12.*theta));
float2 uv=p.xy;
float4 relief=Texture2DSample(Grain,GrainSampler,uv*.92);
float4 slow=Texture2DSample(Grain,GrainSampler,uv*.083);
float2 micro=(relief.rg-.5);
MetalOut=0.;SpecOut=.42;OcclusionOut=1.;
"""
    plaza=foundation+"""
float2 layout=UV+(relief.ba-.5)*.00017;
float3 pigment=Texture2DSample(Tile,TileSampler,layout).rgb;
float2 dx=float2(.00028,0.);
float l=Texture2DSample(Tile,TileSampler,layout-dx).g;
float r=Texture2DSample(Tile,TileSampler,layout+dx).g;
float t=Texture2DSample(Tile,TileSampler,layout-dx.yx).g;
float b=Texture2DSample(Tile,TileSampler,layout+dx.yx).g;
float2 mortar=float2(b-t,l-r);
float recess=saturate((.25*(l+r+t+b)-pigment.g)*7.);
float seams=saturate(length(mortar)*3.3);
float4 wear=Texture2DSample(Dirt,DirtSampler,uv*.18);
float shade=(.80+.36*slow.a)*(.77+.44*relief.a);
float wet=smoothstep(.045,.42,.49-edge*.72+(slow.a-.5)*.68+(relief.b-.55)*.69);
float grit=smoothstep(.23,.58,.64-relief.b+wear.r*.45+.45*recess);
float salt=smoothstep(.6,.87,wear.g+.17*slow.b)*.28;
float3 stone=lerp(pigment,float3(.173,.126,.091),grit*.42);
stone=lerp(stone,float3(.32,.32,.284),salt)*shade;
RoughOut=lerp(.71-.14*relief.b+.16*grit,.225+.23*relief.b,wet);
OcclusionOut=1.-.43*recess-.14*grit-.25*(1.-smoothstep(0.,.14,edge));
FinishNormal=normalize(geo+float3(mortar*1.08+micro*(.55+.38*grit)*(1.-wet*.47),0));
return stone*(1.-wet*.39)*(1.-.12*seams);
"""
    bed=foundation+wave+"""
float2 grout=abs(frac(area*8.)-.5);
float joint=1.-smoothstep(.476,.498,max(grout.x,grout.y));
float variation=Texture2DSample(Grain,GrainSampler,(floor(area*8.)+.5)*.019).a;
float3 tile=lerp(float3(.072,.122,.114),float3(.216,.257,.22),variation);
float3 calcite=lerp(float3(.092,.091,.076),tile,joint)*(.80+.4*relief.a);
float focus=clamp(.51+1.54*impactData.a,.68,1.9);
FinishNormal=normalize(geo+float3(micro*.42,0.));
RoughOut=.43;OcclusionOut=.68+.32*joint;
return calcite*focus*(.71+.32*smoothstep(-.12,-.64,edge));
""".replace('smoothstep(-.12,-.64,edge)','(1.-smoothstep(-.64,-.12,edge))')
    stone=foundation+"""
float3 w=pow(abs(geo),5.);
w/=max(.001,w.x+w.y+w.z);
float4 gx=Texture2DSample(Grain,GrainSampler,p.yz*.83);
float4 gy=Texture2DSample(Grain,GrainSampler,p.xz*.83);
float4 g=gx*w.x+gy*w.y+relief*w.z;
float3 detail=float3(0,gx.rg-.5)*w.x+float3(gy.r-.5,0,gy.g-.5)*w.y+float3(micro,0)*w.z;
float3 pores=Texture2DSample(Surface,SurfaceSampler,p.yz*.47).rgb*w.x+Texture2DSample(Surface,SurfaceSampler,p.xz*.47).rgb*w.y+Texture2DSample(Surface,SurfaceSampler,p.xy*.47).rgb*w.z;
float4 run=Texture2DSample(Dirt,DirtSampler,float2((p.x+p.y)*.34,-p.z*.19));
float nearRim=(1.-smoothstep(.22,.56,edge))*smoothstep(-.97,-.67,p.z);
float stain=smoothstep(.22,.77,run.r*.56+g.b*.53+.19*slow.a);
float damp=nearRim*(1.-smoothstep(-.62,-.43,p.z+.064*(g.b+slow.a-1.2)-.089*stain));
float tarnish=1.-smoothstep(.21,.81,run.r*.65+slow.a*.28+g.a*.29);
FinishNormal=normalize(geo+(detail-geo*dot(detail,geo))*.79);
OcclusionOut=.8+.2*g.b;
RoughOut=lerp(.77-.21*g.b,.25,damp);
float3 stone=(.076+pores*1.93)*float3(1.12,1.035,.91)*(.66+.61*g.a)*(.94+.1*slow.a);
return stone*(1.-.38*damp)*(1.-.21*stain);
"""
    bronze=stone[:stone.index('float3 stone=')]+"""
float oxide=smoothstep(.22,.75,tarnish+(g.b-.48)*.83+(slow.a-.51)*.58);
float rain=smoothstep(.33,.84,run.r*.86+g.a*.34);
float3 copper=lerp(float3(.18,.106,.054),float3(.047,.104,.087),oxide);
MetalOut=lerp(.83,.29,oxide);
RoughOut=.245+.26*oxide-.098*rain;
FinishNormal=normalize(geo+(detail-geo*dot(detail,geo))*.38);
return copper*(.55+.55*g.a)*(1.-rain*.27);
"""
    bark=stone[:stone.index('float3 stone=')].replace('*.47).rgb','*float2(.63,.54)).rgb')+"""
float3 grooves=Texture2DSample(Bole,BoleSampler,p.yz*float2(.73,-.62)).rgb*w.x+
               Texture2DSample(Bole,BoleSampler,p.xz*float2(.73,-.62)).rgb*w.y+
               Texture2DSample(Bole,BoleSampler,p.xy*.73).rgb*w.z;
float side=saturate(.48-.5*geo.x);
float moss=smoothstep(.545,.89,.48*side+.34*slow.a+.5*g.b-.11*p.z);
float3 trunk=lerp(grooves*.76,pores*.53,.28)*float3(.94,.92,.86);
RoughOut=.82-.15*g.b;
return lerp(trunk,float3(.066,.084,.031),moss*.52)*(.64+.63*g.a);
"""
    lawn=foundation+"""
float3 contact=Texture2DSample(Root,RootSampler,saturate((p.xy+float2(99.,51.))/float2(128.,64.))).rgb;
float2 drift=float2(slow.b,slow.a)*.084;
float3 turf=Texture2DSample(Grass,GrassSampler,p.xy*.38+drift).rgb;
float3 broad=Texture2DSample(Grass,GrassSampler,float2(p.y,-p.x)*.106).rgb;
float3 soil=Texture2DSample(Earth,EarthSampler,p.xy*.56).rgb;
float wear=smoothstep(.30,.89,.65*contact.g+.32*contact.r+.48*(relief.b-.42)+.29*slow.a);
float3 meadow=lerp(turf,broad,.23)*float3(.46,.63,.26)*(.41+.68*slow.a);
float3 loam=soil*float3(.45,.35,.236)*(.6+.5*relief.a);
FinishNormal=normalize(geo+float3(micro*1.34,0.));
OcclusionOut=.93-.18*contact.b-.32*contact.r;
RoughOut=.87+relief.b*.08;
return lerp(meadow,loam,wear)*(.94-.16*contact.b-.25*contact.r);
"""
    trim=foundation+"""
float4 band=Texture2DSample(Profile,ProfileSampler,UV);
float painted=step(23.9,UV.x)*step(UV.x,42.);
float2 slopes=lerp(micro*.16,(band.rg-.5)*.87,painted);
FinishNormal=normalize(geo+slopes.x*Parameters.TangentToWorld[0]+slopes.y*Parameters.TangentToWorld[1]);
RoughOut=.40+.13*relief.a-.11*band.a*painted;
OcclusionOut=1.-painted*saturate(.55-band.a);
float3 enamel=float3(.608,.612,.565)*(.87+.18*relief.a);
return enamel*lerp(1.,band.b*1.48,painted);
"""
    source=dict(Grain='HonedAggregate',Surface='0000',Dirt='YamateWear')
    for name,code,inputs,indices in [
        ('M_SquareStone',plaza,dict(Grain='HonedAggregate',UV='@TextureCoordinate',Tile='0013',Dirt='YamateWear'),[8]),
        ('M_TreeLawn',lawn,dict(Grain='HonedAggregate',Grass='0008',Earth='0000',Root='ParkRhizome'),[25]),
        ('M_SashTrim',trim,dict(Grain='HonedAggregate',Profile='SashProfiles',UV='@TextureCoordinate'),[71]),
        ('M_PoolLining',bed,dict(Grain='HonedAggregate',Bake='BasinImpulse',AnzuClock='@Time'),[160]),
        ('M_WetLimestone',stone,source,[9,11,161]),
        ('M_CastPatina',bronze,source,[13]),
        ('M_TrunkRelief',bark,dict(source,Bole='0043'),[145])]:
        parent=master(name,lambda m:graph(m,code,inputs))
        for i in indices:attach(i,parent)

    spray="""
float3 geo=normalize(Parameters.TangentToWorld[2]);
float3 world=WSDemote(GetWorldPosition(Parameters))*.01;
float2 q=float2(UV.x*.71,UV.y*.28);
float4 bands=Texture2DSample(Grain,GrainSampler,q*float2(.67,.13));
float4 noise=Texture2DSample(Grain,GrainSampler,q*.20+float2(world.x*.11,-Clock*.074));
float density=smoothstep(.14,.75,.52*bands.a+.39*noise.a+.1*noise.b);
float edge=abs(dot(geo,normalize(WSDemote(GetWorldCameraOrigin(Parameters))*.01-world)));
float head=1.-edge;
float air=smoothstep(.49,.9,density+.2*head);
float2 tilt=(noise.rg+bands.rg-1.)*.66;
FinishNormal=normalize(geo+tilt.x*Parameters.TangentToWorld[0]+tilt.y*Parameters.TangentToWorld[1]);
SpecOut=.256;
RoughOut=.053+air*.108;
RefractOut=1.018+.032*head;
CoverageOut=(.05+.23*density+.22*head*head+.13*air)*WEIGHT;
return lerp(float3(.119,.208,.204),float3(.66,.73,.74),.11+.85*air);
"""
    for name,weight in [('Sheet',.77),('Jet',1.07),('Bead',1.49)]:
        master('M_Cascade'+name,lambda m:graph(m,spray.replace('WEIGHT',str(weight)),dict(Grain='HonedAggregate',UV='@TextureCoordinate',Clock='@Time'),True))
    def stains(asset):
        asset.set_editor_property('blend_mode',u.BlendMode.BLEND_TRANSLUCENT)
        asset.set_editor_property('material_domain',u.MaterialDomain.MD_DEFERRED_DECAL)
        def node(cls,x,y):
            return edit.create_material_expression(asset,getattr(u,'MaterialExpression'+cls),x,y)
        mask=node('Custom',-470,0)
        mask.set_editor_property('output_type',u.CustomMaterialOutputType.CMOT_FLOAT1)
        wear=node('TextureObject',-1020,200)
        wear.set_editor_property('texture',lib.load_asset('/Game/Anzu/Textures/T_HonedAggregate'))
        wear.set_editor_property('sampler_type',u.MaterialSamplerType.SAMPLERTYPE_MASKS)
        for pin,src in [('UV',node('TextureCoordinate',-1020,-120)),('Mottle',wear)]:
            edit.add_custom_input(mask,pin)
            edit.connect_material_expressions(src,'',mask,pin)
        mask.set_editor_property('code',"""
float2 q=frac(UV)-.5;
float4 pattern=Texture2DSample(Mottle,MottleSampler,UV*float2(.161,.086));
float dist=length(q*float2(1.,.84))+.18*(pattern.a-.5);
return (1.-smoothstep(.08,.435,dist))*(.16+.36*pattern.b)*(1.-smoothstep(.38,.495,abs(q.y)));
""")
        tint=node('Constant3Vector',-440,285)
        tint.set_editor_property('constant',u.LinearColor(.059,.043,.025,1.))
        sheen=node('Constant',-450,465)
        sheen.set_editor_property('r',.243)
        for src,key in [(mask,'OPACITY'),(tint,'BASE_COLOR'),(sheen,'ROUGHNESS')]:
            if not edit.connect_material_property(src,'',getattr(u.MaterialProperty,'MP_'+key)):raise RuntimeError(key)
    master('M_SplashMarks',stains)
    u.log('Anzu courtyard materials ready')
