"""Indoor water, rendered separately from the solid tub and from outdoor rain."""
import unreal as u

edit = u.MaterialEditingLibrary
lib = u.EditorAssetLibrary
folder = '/Game/Anzu/Materials'
name = 'M_AnzuBathWater'
path = folder + '/' + name
mat = (lib.load_asset(path) if lib.does_asset_exist(path)
       else u.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, u.Material, u.MaterialFactoryNew()))
edit.delete_all_material_expressions(mat)
for key, value in {
    'blend_mode': u.BlendMode.BLEND_TRANSLUCENT,
    'translucency_lighting_mode': u.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING,
    'two_sided': True,
    'tangent_space_normal': True,
    'screen_space_reflections': True,
    'refraction_method': u.RefractionMode.RM_PIXEL_NORMAL_OFFSET,
}.items():
    mat.set_editor_property(key, value)


def node(cls, x, y):
    return edit.create_material_expression(mat, cls, x, y)


def code(title, y, sources, out, text):
    expr = node(u.MaterialExpressionCustom, -560, y)
    expr.set_editor_property('description', title)
    expr.set_editor_property('output_type', u.CustomMaterialOutputType.CMOT_FLOAT3)
    for pin, source in sources:
        edit.add_custom_input(expr, pin)
        assert edit.connect_material_expressions(source, '', expr, pin)
    for pin in out:
        edit.add_custom_output(expr, pin, u.CustomMaterialOutputType.CMOT_FLOAT1)
    expr.set_editor_property('code', text)
    return expr


uv = node(u.MaterialExpressionTextureCoordinate, -1120, -320)
time = node(u.MaterialExpressionTime, -1120, -105)
depth = node(u.MaterialExpressionSceneDepth, -1120, 180)
eye = node(u.MaterialExpressionPixelDepth, -1120, 450)
surface = code('Capillary ripples over simulated waves', -310, [('AtCm', uv), ('Seconds', time)], [], r"""
float2 p = AtCm * .01;
float2 a = float2(.82,.57);
float2 b = float2(-.48,.88);
float2 slope = a*.012*sin(dot(p,a)*44.7 + 2.45*Seconds + .72*sin(p.y*14.));
slope += b*.008*sin(dot(p,b)*67.8 - 3.37*Seconds + .37*sin(p.x*22.));
slope += .005*sin(p*float2(121.,100.) + 3.9*Seconds + sin(p.yx*19.));
return normalize(float3(-slope,1.));
""")
column = code('Optical path, rim and contact', 130,
              [('AtCm', uv), ('Seconds', time), ('Bed', depth), ('Eye', eye)],
              ['Coverage', 'GlossWidth', 'Distortion', 'Reflectivity'], r"""
float pathCm = max(0., Bed-Eye);
float column = min(95., pathCm);
float grazing = pow(1.-saturate(abs(Parameters.CameraVector.z)),5.);
float contact = 1.-smoothstep(.3,3.6,column);
float2 rim = pow(abs(AtCm)/float2(126.5,70.7),2.8);
float edge = smoothstep(.78,1.02,rim.x+rim.y);
float2 p = AtCm*.71+float2(.14,-.19)*Seconds;
float2 id = floor(p);
float3 h = frac(float3(id.xyx)*float3(.1031,.1030,.0973));
h += dot(h,h.yzx+33.33);
float2 jitter = frac((h.xx+h.yz)*h.zy);
float r = length(frac(p)-.2-.6*jitter);
float foam = edge*step(.62,jitter.y)*(1.-smoothstep(.028,.072,abs(r-(.06+jitter.x*.19))));
float attenuation = 1.-exp(-column*.0051);
Coverage = saturate((.078+.72*attenuation+.39*grazing+.16*contact+.50*foam)*smoothstep(.0,.48,pathCm));
GlossWidth = .061+.039*edge+.19*foam;
Reflectivity = .255+.14*foam;
Distortion = 1.+.053*smoothstep(1.2,32.,column)*(1.-grazing);
float3 water = lerp(float3(.42,.67,.68),float3(.054,.34,.38),saturate(attenuation*2.1));
return lerp(water,float3(.83,.91,.89),saturate(foam+.30*contact));
""")
for expr, pin, prop in ((surface,'','NORMAL'), (column,'','BASE_COLOR'),
                        (column,'Coverage','OPACITY'), (column,'GlossWidth','ROUGHNESS'),
                        (column,'Reflectivity','SPECULAR'), (column,'Distortion','REFRACTION')):
    assert edit.connect_material_property(expr, pin, getattr(u.MaterialProperty, 'MP_'+prop))
if edit.recompile_material(mat) or not lib.save_loaded_asset(mat, False):
    raise RuntimeError(path)
name = 'M_AnzuClothDrop'
path = folder + '/' + name
mat = (lib.load_asset(path) if lib.does_asset_exist(path)
       else u.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, u.Material, u.MaterialFactoryNew()))
edit.delete_all_material_expressions(mat)
mat.set_editor_property('blend_mode', u.BlendMode.BLEND_TRANSLUCENT)
mat.set_editor_property('two_sided', True)
mat.set_editor_property('shading_model', u.MaterialShadingModel.MSM_UNLIT)
uv = node(u.MaterialExpressionTextureCoordinate, -1120, -320)
drop = code('Water bead and highlight', -220, [('UV',uv)], ['Alpha'], r"""
float2 p = 2.*UV-1.;
float r = length(float2(p.x*(1.15+.33*p.y),p.y));
float glint = saturate(1.-length((p-float2(-.26,-.29))*float2(3.8,4.3)));
Alpha = (1.-smoothstep(.65,1.,r))*(.42+.31*r+.25*glint);
return float3(.54,.78,.96)*(1.3+4.2*glint+1.8*smoothstep(.48,.84,r));
""")
assert edit.connect_material_property(drop,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
assert edit.connect_material_property(drop,'Alpha',u.MaterialProperty.MP_OPACITY)
if edit.recompile_material(mat) or not lib.save_loaded_asset(mat, False):
    raise RuntimeError(path)
u.log('Anzu bath surface ready')


name = 'M_AnzuBathMist'
path = folder + '/' + name
mat = (lib.load_asset(path) if lib.does_asset_exist(path)
       else u.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, u.Material, u.MaterialFactoryNew()))
edit.delete_all_material_expressions(mat)
mat.set_editor_property('blend_mode', u.BlendMode.BLEND_TRANSLUCENT)
mat.set_editor_property('two_sided', True)
mat.set_editor_property('shading_model', u.MaterialShadingModel.MSM_UNLIT)
time = node(u.MaterialExpressionTime,-1060,-320)
depth = node(u.MaterialExpressionSceneDepth,-1060,100)
eye = node(u.MaterialExpressionPixelDepth,-1060,340)
uv = node(u.MaterialExpressionTextureCoordinate,-1060,520)
mist = code('Warm vapour, continuous convection', -180,
            [('Seconds',time), ('Bed',depth), ('Eye',eye), ('Sheet',uv)], ['Density'], r"""
struct VapourField
{
    float hash(float2 p)
    {
        float3 h=frac(p.xyx*float3(.1031,.1030,.0973));
        h+=dot(h,h.yzx+33.33);
        return frac((h.x+h.y)*h.z);
    }
    float noise2(float2 p)
    {
        float2 a=floor(p), w=frac(p);
        w=w*w*(3.-2.*w);
        return lerp(lerp(hash(a),hash(a+float2(1,0)),w.x),
                    lerp(hash(a+float2(0,1)),hash(a+1.),w.x),w.y);
    }
};
VapourField fog;
float3 cm = WSDemote(GetWorldPosition(Parameters))-float3(-7996.81,-31028.8,-139.);
float h = saturate(cm.z/72.);
float2 p = (cm.xy+float2(.43,-.63)*cm.z)*.044;
p += h*.76*float2(sin(Seconds*.67+cm.x*.027),cos(Seconds*.53+cm.y*.03));
float2 adv = float2(.057,-.045)*Seconds;
float n = fog.noise2(p*.53+adv);
float w = fog.noise2(p*1.4+n*1.74+adv*1.5);
float fine = fog.noise2(p*3.32+w*1.61-adv);
float field = smoothstep(.27,.77,.37*n+.45*w+.18*fine);
float2 radial = abs(cm.xy)/float2(124.,68.);
float plume = 1.-smoothstep(.50,1.,dot(radial,radial));
float fall = 1.-smoothstep(.07,.92,h);
float sheetFade = smoothstep(0.,.18,min(Sheet.x,1.-Sheet.x))*smoothstep(0.,.1,min(Sheet.y,1.-Sheet.y));
float facing = abs(dot(Parameters.CameraVector,Parameters.TangentToWorld[2]));
Density = (.018+.119*field)*plume*fall*sheetFade*smoothstep(.04,.50,facing)
    *smoothstep(0.,12.,Bed-Eye)*smoothstep(4.,36.,Eye);
return float3(1.24,1.39,1.46);
""")
assert edit.connect_material_property(mist,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
assert edit.connect_material_property(mist,'Density',u.MaterialProperty.MP_OPACITY)
if edit.recompile_material(mat) or not lib.save_loaded_asset(mat, False):
    raise RuntimeError(path)
u.log('Anzu bath steam ready')
