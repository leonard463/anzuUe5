from pathlib import Path
import json
import unreal as u

base=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
finishes=json.loads((base/'Intermediate/YamatePlan/Yamate.json').read_text(encoding='utf-8'))['coats']
folder='/Game/Anzu/Architecture'
lib=u.EditorAssetLibrary
edit=u.MaterialEditingLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
models={}
scans={
    65:('Plaster','painted_plaster_wall',2.81,.59),
    69:('Timber','weathered_brown_planks',1.45,.62),
    77:('Granite','rough_plaster_03',2.84,.37),
    79:('Drain','concrete_wall_007',2.12,.53),
    82:('Roof','rough_plaster_03',1.83,.23),
    103:('Garden','aerial_grass_rock',3.87,.78),
    104:('Garden','aerial_grass_rock',3.87,.78),
    107:('Pavers','concrete_wall_007',2.95,.28),
    108:('Sandstone','rough_plaster_03',1.63,.44),
    163:('PeaStone','asphalt_04',1.63,.62),
    175:('Humus','bark_willow_02',1.02,.84),
}
def asset(label,kind,factory):
    path=folder+'/'+label
    return lib.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset(label,folder,kind,factory())
def save(m):
    if not lib.save_loaded_asset(m,False):raise RuntimeError(m.get_name())
def prop(src,key,pin=''):
    typ=getattr(u.MaterialProperty,'MP_'+key,None)
    if typ is None:typ=getattr(u.MaterialProperty,'MP_'+key.replace('DATA_','DATA'))
    if not edit.connect_material_property(src,pin,typ):raise RuntimeError(key)
def build(key,i):
    if key in models:return models[key]
    m=asset('M_Bluff_'+key,u.Material,u.MaterialFactoryNew)
    edit.delete_all_material_expressions(m)
    window=key=='AutomotiveGlass'
    edit.set_base_material_usage(m,u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES,True)
    if not window:edit.set_base_material_usage(m,u.MaterialUsage.MATUSAGE_NANITE,True)
    m.set_editor_property('two_sided',window or key in ('Garden','Humus'))
    m.set_editor_property('tangent_space_normal',False)
    if window:
        m.set_editor_property('blend_mode',u.BlendMode.BLEND_TRANSLUCENT)
        m.set_editor_property('translucency_lighting_mode',u.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    if key=='Clearcoat':
        m.set_editor_property('shading_model',u.MaterialShadingModel.MSM_CLEAR_COAT)
    def node(typ,x,y,**kwargs):
        e=edit.create_material_expression(m,getattr(u,'MaterialExpression'+typ),x,y)
        for k,v in kwargs.items():e.set_editor_property(k,v)
        return e
    scalar=u.CustomMaterialOutputType.CMOT_FLOAT1
    vec=u.CustomMaterialOutputType.CMOT_FLOAT3
    shader=node('Custom',-415,-35,description='Yamate / '+key,output_type=vec)
    def link(name,src):
        edit.add_custom_input(shader,name)
        if not edit.connect_material_expressions(src,'',shader,name):raise RuntimeError(name)
    def texture(pin,name,y,typ):
        tex=lib.load_asset('/Game/Anzu/Textures/T_'+name)
        if not tex:raise RuntimeError(name)
        link(pin,node('TextureObject',-1230,y,texture=tex,sampler_type=getattr(u.MaterialSamplerType,'SAMPLERTYPE_'+typ)))
    link('Finish',node('VectorParameter',-1270,-620,parameter_name='Tint',default_value=u.LinearColor(.44,.46,.5,1)))
    for y,name,v in [(-362,'Rough',.62),(-168,'Metal',.1)]:
        link(name,node('ScalarParameter',-1270,y,parameter_name=name,default_value=v))
    code=r"""
float3 N=normalize(Parameters.TangentToWorld[2]);
float3 tone=Finish.rgb;
Grain=Rough;
Alloy=Metal;
Skin=N;
"""
    if i in scans:
        _,tex,period,bump=scans[i]
        texture('ColorMap',tex+'_Diffuse',105,'COLOR')
        texture('Bump',tex+'_nor_dx',351,'NORMAL')
        texture('Arm',tex+'_arm',585,'MASKS')
        texture('Wear','YamateWear',819,'MASKS')
        code+=f'float period={period},depth={bump};\n'
        code+=r"""
float3 p=WSDemote(GetWorldPosition(Parameters))*.01;
float3 q=pow(abs(N),6.);
q/=max(.001,q.x+q.y+q.z);
float2 a=p.yz*float2(1.,-1.)/period;
float2 b=p.xz*float2(1.,-1.)/period;
float2 c=p.xy/period;
float2 plane=abs(N.z)>.67?p.xy:float2(dot(p.xy,float2(.973,1.019)),-p.z);
float4 stain=Texture2DSample(Wear,WearSampler,plane/float2(6.8,4.27));
float4 variation=Texture2DSample(Wear,WearSampler,(plane.yx+.38*plane)*.048);
float3 albedo=Texture2DSample(ColorMap,ColorMapSampler,a).rgb*q.x+
              Texture2DSample(ColorMap,ColorMapSampler,b).rgb*q.y+
              Texture2DSample(ColorMap,ColorMapSampler,c).rgb*q.z;
float2 ax=Texture2DSample(Bump,BumpSampler,a).rg*2.-1.;
float2 ay=Texture2DSample(Bump,BumpSampler,b).rg*2.-1.;
float2 az=Texture2DSample(Bump,BumpSampler,c).rg*2.-1.;
float3 delta=float3(0.,ax.x,-ax.y)*q.x+float3(ay.x,0.,-ay.y)*q.y+float3(az,0.)*q.z;
float2 ar=Texture2DSample(Arm,ArmSampler,plane/period).rg;
float damp=saturate(stain.a*.71+.69*variation.b-.35);
Skin=normalize(N+depth*(delta-N*dot(N,delta)));
Grain=clamp(.71*Rough+.29*ar.y+.085*(stain.b-.49)-.044*damp,.175,.96);
tone*=max(.28,ar.x)*(.956+.23*(variation.b-.5)-.173*damp);
"""
        if key=='Garden':
            texture('Soil','bark_willow_02_Diffuse',1055,'COLOR')
            code+=r"""
float2 rot=float2(c.x*.756+c.y*.653,c.y*.756-c.x*.653);
float3 longGrass=Texture2DSample(ColorMap,ColorMapSampler,rot*.417).rgb;
float3 grass=Texture2DSample(ColorMap,ColorMapSampler,rot*2.43).rgb;
float3 soil=Texture2DSample(Soil,SoilSampler,plane*.77).rgb;
float growth=smoothstep(.026,.218,albedo.g*.62+longGrass.g*.55+grass.g*.22);
float dry=smoothstep(.43,.79,.33*stain.b+variation.a*.54+soil.g*.51);
float3 lawn=lerp(float3(.027,.055,.011),float3(.146,.205,.052),growth)*(.86+.35*stain.b);
lawn=lerp(lawn,soil*float3(.94,.902,.539),dry*.79);
tone=lawn*tone*(.86+.39*grass.g);
"""
        elif key=='Roof':
            code+='tone*=.728+.567*albedo+.135*stain.b;\n'
        elif key=='Plaster':
            texture('Aging','worn_plaster_wall_Diffuse',1053,'COLOR')
            texture('Fissure','worn_plaster_wall_nor_dx',1272,'NORMAL')
            code+=r"""
float2 runoff=plane*float2(.244,.154)+.057*variation.ba;
float3 chalk=Texture2DSample(Aging,AgingSampler,runoff).rgb;
float2 crack=Texture2DSample(Fissure,FissureSampler,runoff).rg*2.-1.;
float rain=Texture2DSample(Wear,WearSampler,plane*float2(.752,.139)).a;
float damage=smoothstep(.34,.857,rain*.41+.56*damp+.33*(.52-chalk.g));
tone*=lerp(albedo,albedo*(.469+2.09*chalk),damage)*(.97-.179*rain);
Skin=normalize(Skin+float3(crack.x*q.y,crack.x*q.x,-crack.y)*damage*.58);
"""
        elif key in ('Granite','Sandstone'):
            code+=r"""
float2 stones=plane/float2(.903,.599);
stones.x+=.5*floor(stones.y);
float2 d=abs(frac(stones+.5)-.5);
float join=1.-smoothstep(.003,.008+min(.12,fwidth(stones.x)),min(d.x,d.y*.658));
float cast=frac(sin(dot(floor(stones),float2(23.4,12.5)))*4379.5);
tone*=lerp(.19+.52*albedo,.115,join)*(.92+.111*cast);
Grain+=join*.057;
"""
        elif key=='Pavers':code+='tone*=albedo*1.82;\n'
        elif key=='Humus':code+='tone*=albedo*1.25;\n'
        elif key=='Timber':code+='tone*=albedo*1.39;\n'
        else:code+='tone*=.096+albedo*1.17;\n'
    elif key=='Clearcoat':
        texture('Film','HonedAggregate',203,'MASKS')
        code+=r"""
float3 p=WSDemote(GetWorldPosition(Parameters))*.01;
float2 uv=float2(p.x+p.z*.76,p.y+.63*p.z)*3.18;
float4 flake=Texture2DSample(Film,FilmSampler,uv);
float3 bump=float3(flake.rg-.5,flake.b-.5);
Skin=normalize(N+.016*(bump-N*dot(bump,N)));
Grain=Rough+.047*(flake.b-.5);
tone*=.957+.105*flake.a;
"""
        prop(node('Constant',-410,435,r=1.),'CUSTOM_DATA_0')
        prop(node('Constant',-410,582,r=.109),'CUSTOM_DATA_1')
    if window:
        link('Density',node('ScalarParameter',-1314,88,parameter_name='Density',default_value=.425))
        link('Eye',node('CameraVectorWS',-1314,229))
        code+='Coverage=lerp(Density,.912,pow(1.-saturate(abs(dot(N,normalize(Eye)))),3.));\n'
        edit.add_custom_output(shader,'Coverage',scalar)
        prop(shader,'OPACITY','Coverage')
    if key=='Signal':
        link('Power',node('ScalarParameter',-1281,100,parameter_name='Power',default_value=1.))
        code+='Glow=tone*Power;\n'
        edit.add_custom_output(shader,'Glow',vec)
        prop(shader,'EMISSIVE_COLOR','Glow')
    for pin,channel in [('Skin','NORMAL'),('Grain','ROUGHNESS'),('Alloy','METALLIC')]:
        edit.add_custom_output(shader,pin,vec if pin=='Skin' else scalar)
        prop(shader,channel,pin)
    shader.set_editor_property('code',code+'return clamp(tone,.001,.88);')
    prop(shader,'BASE_COLOR')
    errors=edit.recompile_material(m)
    if errors:raise RuntimeError(key+' '+str(errors))
    save(m)
    models[key]=m
    return m

build('Pavers',107)
for tag,(index,r,g,b,rough,metal) in finishes.items():
    model=scans[index][0] if index in scans else 'Anodized'
    if tag in ('Pearl','Cloud','Quartz','Carbon','Aegean','Port','Pewter','Cypress','Ruby','Lens','Rosso','Modena','Corsa','Pacific','Celeste','Ivory','Lagoon'):model='Clearcoat'
    if tag in ('LightGlass','PrivacyGlass'):model='AutomotiveGlass'
    if tag.startswith('LED'):model='Signal'
    parent=build(model,index)
    item=asset('MI_Bluff_'+tag,u.MaterialInstanceConstant,u.MaterialInstanceConstantFactoryNew)
    edit.set_material_instance_parent(item,parent)
    edit.clear_all_material_instance_parameters(item)
    edit.set_material_instance_vector_parameter_value(item,'Tint',u.LinearColor(r,g,b,1.))
    for k,v in [('Rough',rough),('Metal',metal),('Density',.815 if tag=='PrivacyGlass' else .259),('Power',42. if tag=='LEDClock' else 2.4)]:
        if k=='Density' and model!='AutomotiveGlass' or k=='Power' and model!='Signal':continue
        edit.set_material_instance_scalar_parameter_value(item,k,float(v))
    edit.update_material_instance(item)
    save(item)
u.log('Yamate surfaces ready: %d parents, %d variants'%(len(models),len(finishes)))

def vinyl(name):
    title='T_Vinyl_'+name
    path=base/'Art/YamateVinyl'/(name+'.png')
    destination='/Game/Anzu/Textures'
    record=u.AssetImportTask()
    for prop_name,val in dict(automated=True,async_=False,save=False,replace_existing=True,
                              replace_existing_settings=True,filename=str(path),
                              destination_path=destination,destination_name=title).items():
        record.set_editor_property(prop_name,val)
    tools.import_asset_tasks([record])
    source=next(t for t in record.get_objects() if isinstance(t,u.Texture2D))
    source.set_editor_property('srgb',True)
    source.set_editor_property('virtual_texture_streaming',False)
    source.set_editor_property('address_x',u.TextureAddress.TA_CLAMP)
    source.set_editor_property('address_y',u.TextureAddress.TA_CLAMP)
    source.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_BC7)
    save(source)
    m=asset('M_Vinyl_'+name,u.Material,u.MaterialFactoryNew)
    edit.delete_all_material_expressions(m)
    edit.set_base_material_usage(m,u.MaterialUsage.MATUSAGE_NANITE,True)
    m.set_editor_property('shading_model',u.MaterialShadingModel.MSM_CLEAR_COAT)
    sample=edit.create_material_expression(m,u.MaterialExpressionTextureSample,-535,-192)
    sample.set_editor_property('texture',source)
    prop(sample,'BASE_COLOR','RGB')
    for i,(key,r) in enumerate([('ROUGHNESS',.294),('METALLIC',.032),('CUSTOM_DATA_0',.82),('CUSTOM_DATA_1',.168)]):
        scalar=edit.create_material_expression(m,u.MaterialExpressionConstant,-339,100+i*118)
        scalar.set_editor_property('r',r)
        prop(scalar,key)
    errors=edit.recompile_material(m)
    if errors:raise RuntimeError(name+' '+str(errors))
    save(m)

for design in ('AnriOffice','AnriSchool','AnzuAlice','AnzuSchool','AnriDisc','AnzuDisc'):vinyl(design)
u.log('Yamate vinyl ready: four passenger car wraps and two rear disc prints')
