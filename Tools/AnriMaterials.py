"""Generate the unique Anri materials. Fabric and skin use the shared game masters."""
import json
import runpy
from pathlib import Path
import unreal as u

data = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_content_dir()))/'AnzuData'/'Anri'
source = json.loads((data/'character.json').read_text(encoding='utf-8'))
edit = u.MaterialEditingLibrary
lib = u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
folder = '/Game/Anzu/Materials'
add_avatar_motion=runpy.run_path(str(data.parents[2]/'Tools'/'AvatarMotion.py'))['add_avatar_motion']

def rgb(c):
    return 'float3('+','.join(f'{v:.7f}' for v in c)+')'

def ramp(key,axis):
    stops = source[key]
    lines = ['float t=saturate('+axis+');', 'float3 dye='+rgb(stops[0][1:])+';']
    for left,right in zip(stops,stops[1:]):
        span = max(right[0]-left[0],.00001)
        lines.append(f'dye=lerp(dye,{rgb(right[1:])},saturate((t-{left[0]:.7f})/{span:.7f}));')
    return '\n'.join(lines)+'\n'

def material(name,code,roughness,highlight,ambient,detail=None):
    path = folder+'/'+name
    mat = lib.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset(name,folder,u.Material,u.MaterialFactoryNew())
    edit.delete_all_material_expressions(mat)
    mat.set_editor_property('two_sided',True)
    def node(kind,x,y,**values):
        n = edit.create_material_expression(mat,getattr(u,'MaterialExpression'+kind),x,y)
        for k,v in values.items():
            n.set_editor_property(k,v)
        return n
    def link(a,b,pin):
        if not edit.connect_material_expressions(a,'',b,pin):
            raise RuntimeError(name+' '+pin)
    def output(n,key):
        if not edit.connect_material_property(n,'',getattr(u.MaterialProperty,'MP_'+key)):
            raise RuntimeError(name+' '+key)
    tone = node('VertexColor',-1100,0)
    color = node('Custom',-715,0,description=name,code=code,output_type=u.CustomMaterialOutputType.CMOT_FLOAT3)
    def bind(n,key):
        edit.add_custom_input(color,key)
        link(n,color,key)
    bind(tone,'Paint')
    if detail=='eyes':
        bind(node('TextureSample',-1100,225,texture=lib.load_asset('/Game/Anzu/Textures/T_0072')),'Atlas')
    elif detail=='hair':
        bind(node('TextureCoordinate',-1100,225),'Strand')
    output(color,'BASE_COLOR')
    output(node('Constant',-420,250,r=roughness),'ROUGHNESS')
    output(node('Constant',-420,390,r=highlight),'SPECULAR')
    fill = node('Multiply',-365,100,const_b=ambient)
    link(color,fill,'A')
    output(fill,'EMISSIVE_COLOR')
    add_avatar_motion(mat)
    errors=edit.recompile_material(mat)
    if errors:
        raise RuntimeError(name+' shader compilation failed\n'+'\n'.join(map(str,errors)))
    if not lib.save_loaded_asset(mat,False):
        raise RuntimeError(name)

material('M_AnriEyes',ramp('iris','Atlas.g')+'return lerp('+rgb(source['pupil'])+',dye,Paint.r);',.28,.30,.45,'eyes')
material('M_AnriHair',ramp('violet','Paint.r')+"""
float width=.42+4.5*pow(abs(Strand.x),10.);
float flare=Paint.b*saturate(2.05-1.7*abs(Strand.y)/width);
dye=lerp(dye,float3(1.,.7011,.5906),flare);
return lerp(dye,float3(1.,.7011,.6376),Paint.g);
""",.43,.32,.24,'hair')
material('M_AnriPins','return Paint.rgb;',.34,.42,.23)

def cloth(name,parent,params,nylon=False):
    path=folder+'/'+name
    item=lib.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset(name,folder,u.MaterialInstanceConstant,u.MaterialInstanceConstantFactoryNew())
    edit.set_material_instance_parent(item,lib.load_asset(folder+'/'+parent))
    if nylon:
        # Keep the school 50D optical model and replace the white atlas with black yarn.
        edit.set_material_instance_texture_parameter_value(item,'albedo',lib.load_asset('/Engine/EngineResources/WhiteSquareTexture'))
        edit.set_material_instance_vector_parameter_value(item,'Tint',u.LinearColor(.019,.014,.024,1.))
    for key,value in params.items():
        edit.set_material_instance_scalar_parameter_value(item,key,float(value))
    edit.update_material_instance(item)
    if not lib.save_loaded_asset(item,False):
        raise RuntimeError(name)

# Only the two uniforms share this instance. Alice keeps its own lighter knit.
school=lib.load_asset(folder+'/MI_0282')
for key,value in dict(OpticalDepth=.94,Rough=.48,Lustre=.34).items():
    edit.set_material_instance_scalar_parameter_value(school,key,value)
edit.update_material_instance(school)
if not lib.save_loaded_asset(school,False):
    raise RuntimeError('MI_0282')
cloth('OfficeNylon','MI_0282',dict(OpticalDepth=.98,WeltWidth=3.45,RibCount=180.,Rough=.47,Lustre=.34,Fill=.014),True)
cloth('OfficeSilk','M_Solid_V_Twill',dict(RepeatCm=3.5,YarnDepth=.112,Rough=.346,FuzzWeight=.085,FibreSpecular=.42,Fill=.014))
cloth('OfficePoplin','M_Solid_V_Poplin',dict(RepeatCm=5.2,YarnDepth=.243,Rough=.671,FuzzWeight=.21,FibreSpecular=.30,Fill=.012))
cloth('OfficeTwill','M_Solid_V_Twill',dict(RepeatCm=5.9,YarnDepth=.276,Rough=.633,FuzzWeight=.21,FibreSpecular=.31,Fill=.014))
