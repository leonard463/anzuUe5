import unreal as u

edit = u.MaterialEditingLibrary
lib = u.EditorAssetLibrary
folder = '/Game/Anzu/Materials'
name = 'M_MeadowTrail'
path = folder + '/' + name
mat = (lib.load_asset(path) if lib.does_asset_exist(path)
       else u.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, u.Material, u.MaterialFactoryNew()))
edit.delete_all_material_expressions(mat)
mat.set_editor_property('two_sided', True)
mat.set_editor_property('tangent_space_normal', False)
layer = edit.create_material_expression(mat, u.MaterialExpressionCustom, -510, -70)
layer.set_editor_property('output_type', u.CustomMaterialOutputType.CMOT_FLOAT3)
for i, (pin, num) in enumerate((('Lawn',8),('Dirt',38),('Blades',9),('Grains',39))):
    source = edit.create_material_expression(mat, u.MaterialExpressionTextureObject, -960, i*194-310)
    source.set_editor_property('texture', lib.load_asset('/Game/Anzu/Textures/T_%04d'%num))
    if i>1:
        source.set_editor_property('sampler_type', u.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    edit.add_custom_input(layer, pin)
    assert edit.connect_material_expressions(source, '', layer, pin)
edit.add_custom_output(layer, 'GrassNormal', u.CustomMaterialOutputType.CMOT_FLOAT3)
edit.add_custom_output(layer, 'Dryness', u.CustomMaterialOutputType.CMOT_FLOAT1)
layer.set_editor_property('code', r"""
float2 p=(WSDemote(GetWorldPosition(Parameters)).xy+float2(6215.,35530.))*.01;
float2 a=.52*p;
float2 b=float2(.63*p.x+.77*p.y,.63*p.y-.77*p.x)*.31;
float2 d=p*.82;
float3 grass=Texture2DSample(Lawn,LawnSampler,a).rgb;
float3 tuft=Texture2DSample(Lawn,LawnSampler,b).rgb;
float3 earth=Texture2DSample(Dirt,DirtSampler,d).rgb;
float variation=Texture2DSample(Dirt,DirtSampler,b*.33).g;
float2 j=p+float2(sin(p.y*2.8+p.x*.54),cos(p.x*2.1+.76*p.y))*.168;
float path=length((j-float2(3.2,.95))*float2(.367,1.36));
path=min(path,length((j-float2(5.1,1.74))*float2(.6,1.96)));
path=min(path,length((j-float2(3.13,1.61))*float2(1.02,1.24)));
path=min(path,length((j-float2(-.19,.49))*float2(.87,1.72)));
path=min(path,length((j-float2(-.67,-1.36))*float2(.74,.91)));
float scatter=dot(grass-tuft,float3(.45,1.4,.35))+.41*(earth.g-variation);
float wear=1.-smoothstep(.45,1.32,path+scatter*1.46);
float3 fresh=lerp(grass,tuft,.18+.21*saturate(variation*3.))*float3(.38,.84,.27);
float3 worn=earth*float3(1.25,1.13,.95)+float3(.067,.055,.028);
float2 n1=Texture2DSample(Blades,BladesSampler,a).rg*2.-1.;
float2 n2=Texture2DSample(Grains,GrainsSampler,d).rg*2.-1.;
GrassNormal=normalize(float3(lerp(n1*.52,n2*.49,wear),1.));
Dryness=lerp(.78,.93,wear);
return lerp(fresh*(.87+variation*.66),worn,wear);
""")
for key, prop in [('', 'BASE_COLOR'), ('Dryness', 'ROUGHNESS'), ('GrassNormal', 'NORMAL')]:
    assert edit.connect_material_property(layer, key, getattr(u.MaterialProperty,'MP_'+prop))
result = edit.recompile_material(mat)
if result:
    raise RuntimeError(str(result))
if not lib.save_loaded_asset(mat, False):
    raise RuntimeError(path)
u.log('Anzu meadow trail ready')
