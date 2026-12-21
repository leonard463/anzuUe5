import json
import runpy
from pathlib import Path
import unreal as u

root = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
data = json.loads((root/'Content/AnzuData/Anri/character.json').read_text(encoding='utf8'))
motion = runpy.run_path(str(root/'Tools/AvatarMotion.py'))['add_avatar_motion']
edit, lib = u.MaterialEditingLibrary, u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
folder = '/Game/Anzu/Anime'
lib.make_directory(folder)
atlas = lib.load_asset('/Game/Anzu/Textures/T_0072')
body = lib.load_asset('/Game/Anzu/Textures/T_0071')
for t in (atlas,body):
    u.log('Anime audit '+t.get_name()+' '+str(t.get_editor_property('srgb'))+' '+str(t.get_editor_property('compression_settings')))
for i in [271,272,273,277,285]:
    inst = lib.load_asset('/Game/Anzu/Materials/MI_%04d'%i)
    u.log('Anime audit '+str(i)+' '+str(inst.get_editor_property('parent').get_name())+' '+str(edit.get_material_instance_vector_parameter_value(inst,'Tint'))+' '+str(edit.get_material_instance_scalar_parameter_value(inst,'Fill')))

def asset(name,kind,factory):
    path=folder+'/'+name
    return lib.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset(name,folder,kind,factory())

def save(item):
    if not lib.save_loaded_asset(item,False):
        raise RuntimeError(item.get_name())

def node(graph,kind,x,y,**attrs):
    create=edit.create_material_expression_in_function if isinstance(graph,u.MaterialFunction) else edit.create_material_expression
    n=create(graph,getattr(u,'MaterialExpression'+kind),x,y)
    for key,value in attrs.items():
        n.set_editor_property(key,value)
    return n

def wire(a,b,key='',out=''):
    if not edit.connect_material_expressions(a,out,b,key):
        raise RuntimeError(a.get_name()+'->'+b.get_name()+'.'+key+' '+str(edit.get_material_expression_input_names(b)))

def custom(graph,x,y,name,code,inputs,size=3):
    n=node(graph,'Custom',x,y,description=name,code=code,output_type=getattr(u.CustomMaterialOutputType,'CMOT_FLOAT'+str(size)))
    for key,v in inputs.items():
        edit.add_custom_input(n,key)
        wire(v,n,key)
    return n

def function(name,signature,code,size=3):
    f=asset(name,u.MaterialFunction,u.MaterialFunctionFactoryNew)
    edit.delete_all_material_expressions_in_function(f)
    params={}
    for i,key in enumerate(signature.split()):
        kind='SCALAR' if key.startswith('_') else 'VECTOR3'
        key=key.strip('_')
        ty=next(getattr(u.FunctionInputType,k) for k in dir(u.FunctionInputType) if k.replace('_','').endswith(kind))
        params[key]=node(f,'FunctionInput',-1000,210*i,input_name=key,input_type=ty,sort_priority=i)
    n=custom(f,-470,80,name,code,params,size)
    output=node(f,'FunctionOutput',0,100,output_name='Result')
    wire(n,output)
    edit.update_material_function(f)
    save(f)
    return f

parents={role:asset('M_Anime_'+role,u.Material,u.MaterialFactoryNew) for role in ['Face','Skin','Eye']}
for m in parents.values():
    edit.delete_all_material_expressions(m)
    edit.recompile_material(m)

normal=function('MF_AnimeLighting','Surface Front UpAxis LocalOffset _Influence KeyDir _Control',"""
float3 f=normalize(Front+float3(-.00001,0,0));
float3 side=normalize(cross(f,UpAxis)+float3(0,.00001,0));
float3 n=normalize(f+side*clamp(dot(LocalOffset,side)/16.,-.7,.7)+UpAxis*clamp((dot(LocalOffset,UpAxis)-5.6)/20.,-.55,.65));
float3 hybrid=normalize(lerp(n,Surface,saturate(Influence)));
float a=dot(f,KeyDir);
float sideLight=1.-smoothstep(.105,.56,a);
float limit=max(0.,dot(hybrid,KeyDir)+.01)*sideLight;
return normalize(hybrid-KeyDir*limit*saturate(Control));
""")
shadow=function('MF_FaceShadow','Front UpAxis KeyDir Bent MapRG _Enabled _Feather',"""
float3 side=normalize(cross(Front,UpAxis)+float3(0,.00001,0));
float2 l=float2(dot(KeyDir,Front),dot(KeyDir,side));
l/=max(.001,length(l));
float feather=max(.015,Feather);
float edge=.75*dot(Bent,KeyDir)+.25*l.x;
float threshold=lerp(MapRG.r,MapRG.g,smoothstep(-.06,.06,l.y));
float angle=acos(clamp(l.x,-1.,1.))*.318309886;
float field=lerp(edge+.035,threshold-angle,saturate(Enabled));
return 1.-smoothstep(-feather,feather,field);
""",1)
tint=function('MF_ShadowColor','BaseDye ShadeColor _Weight _Strength _Floor',"""
float w=saturate(Weight)*saturate(Strength);
float3 tone=lerp(float3(1,1,1),saturate(ShadeColor),w);
return BaseDye*max(saturate(Floor),tone);
""")
rim=function('MF_RimLight','Surface EyeVec KeyDir _Amount',"""
float v=1.-saturate(dot(Surface,EyeVec));
return float3(.86,.92,1)*v*v*v*saturate(.58+.42*dot(KeyDir,Surface))*clamp(Amount,0.,.4);
""")

def rgb(c):
    return 'float3('+','.join(f'{v:.7f}' for v in c)+')'

def iris():
    stops=data['iris']
    code=['float t=saturate(Atlas.g);','float3 dye='+rgb(stops[0][1:])+';']
    for a,b in zip(stops,stops[1:]):
        code.append(f'dye=lerp(dye,{rgb(b[1:])},saturate((t-{a[0]:.7f})/{max(.00001,b[0]-a[0]):.7f}));')
    return '\n'.join(code)+'\nreturn lerp('+rgb(data['pupil'])+',dye,Paint.r);'

def neutral_mask():
    name='T_FaceSDF_Neutral'
    if lib.does_asset_exist(folder+'/'+name):
        return lib.load_asset(folder+'/'+name)
    src=root/'Saved'/'Build'/(name+'.tga')
    src.write_bytes(bytes([0,0,2]+[0]*9+[4,0,4,0,32,40])+bytes([0,128,128,255])*16)
    task=u.AssetImportTask()
    for key,value in dict(automated=True,async_=False,save=False,filename=str(src),destination_path=folder,destination_name=name).items():
        task.set_editor_property(key,value)
    tools.import_asset_tasks([task])
    t=next(i for i in task.get_objects() if isinstance(i,u.Texture2D))
    t.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_MASKS)
    t.set_editor_property('srgb',False)
    save(t)
    return t

def master(role):
    m=parents[role]
    m.set_editor_property('two_sided',True)
    face,eye=role=='Face',role=='Eye'
    if face:
        m.set_editor_property('blend_mode',u.BlendMode.BLEND_MASKED)
        m.set_editor_property('opacity_mask_clip_value',.46)
    def n(kind,x,y,**a):
        return node(m,kind,x,y,**a)
    def param(k,d,x,y,group='Surface'):
        return n('ScalarParameter',x,y,parameter_name=k,default_value=d,group=group)
    def vec(k,d,x,y):
        return n('VectorParameter',x,y,parameter_name=k,default_value=u.LinearColor(*d,1),group='Palette')
    def cpd(k,i,d,y):
        return n('VectorParameter',-3440,y,parameter_name=k,default_value=u.LinearColor(*d,1),use_custom_primitive_data=True,primitive_data_index=i)
    def emit(value,p,out=''):
        if not edit.connect_material_property(value,out,getattr(u.MaterialProperty,'MP_'+p)):
            raise RuntimeError(role+' '+p)
    def invoke(f,x,y,**a):
        call=n('MaterialFunctionCall',x,y)
        call.set_material_function(f)
        for k,v in a.items():
            wire(v,call,k)
        return call
    tex=n('TextureSampleParameter2D',-3080,1200,parameter_name='Albedo',texture=body if role=='Skin' else atlas,group='Palette')
    paint=n('VertexColor',-3080,1520)
    if face:
        emit(tex,'OPACITY_MASK','A')
    if eye:
        base=custom(m,-2350,1250,'Anri iris',iris(),dict(Paint=paint,Atlas=tex))
    else:
        base=custom(m,-2350,1250,'Linear skin','return Atlas*Paint*Dye;',dict(Atlas=tex,Paint=paint,Dye=vec('Tint',(1.,.805,.676) if face else (1.,.797,.694),-3080,1700)))
    sun=cpd('KeyDirectionWS',8,(0.,0.,1.),-90)
    vn=n('VertexNormalWS',-3460,640)
    surf=n('VertexInterpolator',-3020,640)
    wire(vn,surf)
    m.set_editor_property('tangent_space_normal',False)
    front=cpd('HeadForwardWS',0,(-1.,0.,0.),-630)
    up=cpd('HeadUpWS',4,(0.,0.,1.),-360)
    origin=cpd('HeadPivotWS',12,(0.,0.,0.),230)
    delta=n('Subtract',-2800,280)
    wire(n('WorldPosition',-3430,440),delta,'A')
    wire(origin,delta,'B')
    if face or eye:
        bent=invoke(normal,-2190,80,Surface=surf,Front=front,UpAxis=up,LocalOffset=delta,Influence=param(role+'NormalInfluence',.25 if face else .12,-2760,820,'Form'),KeyDir=sun,Control=param('SideLightFilter',.985,-2750,996,'Form'))
    else:
        bent=surf
    if not eye:
        ring=custom(m,-2230,-730,'Jaw seam falloff',"""
float h=dot(P,Axis);
float r=length(P-Axis*h);
float throat=(1.-smoothstep(4.05,5.96,r))*smoothstep(-3.72,-.04,h)*(1.-smoothstep(3.6,5.68,h));
return saturate(throat*Amount)*smoothstep(121.,125.,Rest.x);
""",dict(P=delta,Axis=up,Rest=n('TextureCoordinate',-2820,-1010,coordinate_index=2),Amount=param('NeckBlend',1.,-2810,-790,'Form')),1)
        bent=custom(m,-1670,-594,'Shared neck normal',"""
float3 radial=P-Axis*dot(P,Axis);
float3 curve=normalize(radial+Fwd*.62-Axis*1.46);
return normalize(lerp(N,curve,Weight));
""",dict(N=bent,P=delta,Axis=up,Fwd=front,Weight=ring))
    emit(bent,'NORMAL')
    if face:
        field=n('TextureSampleParameter2D',-2250,570,parameter_name='FaceSDFMap',texture=neutral_mask(),sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS,group='Face SDF')
        dark=invoke(shadow,-1590,130,Front=front,UpAxis=up,KeyDir=sun,Bent=bent,MapRG=field,Enabled=param('UseFaceSDF',0.,-2250,875,'Face SDF'),Feather=param('FaceShadowSoftness',.10,-2250,1050,'Form'))
    else:
        dark=custom(m,-1590,140,'Soft band','return 1.-smoothstep(-.18,.24,dot(N,K));',dict(N=bent,K=sun),1)
    floor=param(role+'MinLight',.55 if face else .45,-1650,1070,'Form')
    toned=invoke(tint,-1040,670,BaseDye=base,ShadeColor=vec(role+'ShadowColor',(.94,.695,.715),-1670,635),Weight=dark,Strength=param(role+'ShadowStrength',.30 if face else .19,-1650,892,'Form'),Floor=floor)
    edge=invoke(rim,-1100,1460,Surface=surf,EyeVec=n('CameraVectorWS',-1610,1400),KeyDir=sun,Amount=param('RimStrength',.052 if not eye else .011,-1620,1610,'Form'))
    if face:
        toned=custom(m,-760,1040,'Bangs and cheek volume',"""
float h=dot(Delta,Axis);
float s=abs(dot(Delta,cross(Forward,Axis)));
float fringe=smoothstep(6.2,13.2,h);
float contour=smoothstep(3.,9.,s);
float jaw=1.-smoothstep(-.6,3.5,h);
float form=.78*fringe+.56*contour+.56*jaw;
float3 shadowColor=lerp(float3(1.,1.,1.),float3(.54,.265,.31),saturate(form*saturate(Bangs)));
float sun=smoothstep(.25,.75,dot(Forward,Key));
return Dye*shadowColor*(1.-saturate(SunFade)*sun);
""",dict(Dye=toned,Delta=delta,Axis=up,Forward=front,Key=sun,Bangs=param('FringeStrength',.39,-1540,1870,'Form'),SunFade=param('SunCompress',.15,-1550,2070,'Form')))
    if eye:
        toned=custom(m,-740,1040,'Iris and catchlight',"""
float day=smoothstep(.18,.72,dot(Forward,Key));
float value=dot(Dye,float3(.21,.72,.07));
return saturate(Dye*lerp(Boost,.74,day)*(1.+.22*smoothstep(.5,.95,value)));
""",dict(Dye=toned,Key=sun,Forward=front,Boost=param('IrisGain',1.36,-1570,1800,'Palette')))
    code="""float boost=lerp(.86,1.13,saturate(Least));
float response=lerp(1.,boost,saturate(Band));
return saturate(Palette*(response+EdgeTint));"""
    result=custom(m,-695,60,'Diffuse response',code,dict(Palette=toned,Band=dark,Least=floor,EdgeTint=edge))
    if not eye:
        result=custom(m,-360,-155,'Shared neck dye','return lerp(Diffuse,Neck,Weight);',dict(Diffuse=result,Neck=vec('NeckTint',(.805,.378,.248),-960,-470),Weight=ring))
    emit(result,'BASE_COLOR')
    emit(param(role+'Roughness',.8 if face else .39 if eye else .76,-515,420),'ROUGHNESS')
    emit(param(role+'Specular',.1 if face else .24 if eye else .16,-515,600),'SPECULAR')
    emit(param(role+'Metallic',0.,-515,790),'METALLIC')
    motion(m)
    errors=edit.recompile_material(m)
    if errors:
        raise RuntimeError(str(errors))
    save(m)
    return m

def instance(name,parent,mouth=False):
    item=asset('MI_Anime'+name,u.MaterialInstanceConstant,u.MaterialInstanceConstantFactoryNew)
    edit.set_material_instance_parent(item,parent)
    if mouth:
        edit.set_material_instance_vector_parameter_value(item,'Tint',u.LinearColor(1.,1.,1.,1.))
    edit.update_material_instance(item)
    save(item)

for role in ['Face','Skin','Eye']:
    mat=master(role)
    instance(role,mat)
    if role=='Face':
        instance('Mouth',mat,True)
u.log('Anime ready materials')
