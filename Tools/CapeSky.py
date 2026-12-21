"""Bring the local linear EXR into UE without resampling the galactic coordinates."""
from pathlib import Path
import unreal as u

def build(edit,lib,tools,master):
    path='/Game/Anzu/Textures/T_Galaxy'
    if not lib.does_asset_exist(path):
        task=u.AssetImportTask()
        root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
        for k,v in dict(automated=True,async_=False,save=False,filename=str(root/'Art/MilkyWay.exr'),
                        destination_path='/Game/Anzu/Textures',destination_name='T_Galaxy').items():
            task.set_editor_property(k,v)
        tools.import_asset_tasks([task])
        tex=task.get_objects()[0]
        if not isinstance(tex,u.Texture2D):
            raise RuntimeError('Expected an equirectangular Texture2D')
        tex.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_HDR_COMPRESSED)
        tex.set_editor_property('srgb',False)
        tex.set_editor_property('virtual_texture_streaming',False)
        tex.set_editor_property('address_y',u.TextureAddress.TA_CLAMP)
        tex.set_editor_property('max_texture_size',8192)
        if not lib.save_loaded_asset(tex,False):
            raise RuntimeError('Could not save sky')
    else:
        tex=lib.load_asset(path)

    def galaxy(mat):
        mat.set_editor_property('two_sided',True)
        mat.set_editor_property('blend_mode',u.BlendMode.BLEND_ADDITIVE)
        mat.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
        mat.set_editor_property('use_translucency_vertex_fog',False)
        source=edit.create_material_expression(mat,u.MaterialExpressionTextureObject,-1080,100)
        source.set_editor_property('texture',tex)
        source.set_editor_property('sampler_type',u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
        ray=edit.create_material_expression(mat,u.MaterialExpressionCameraVectorWS,-1080,-200)
        body=edit.create_material_expression(mat,u.MaterialExpressionCustom,-480,-120)
        body.set_editor_property('description','June star field above Tsumekizaki')
        body.set_editor_property('output_type',u.CustomMaterialOutputType.CMOT_FLOAT3)
        city=edit.create_material_expression(mat,u.MaterialExpressionScalarParameter,-1080,320)
        city.set_editor_property('parameter_name','City')
        for key,src in [('Galaxy',source),('ViewDir',ray),('Town',city)]:
            edit.add_custom_input(body,key)
            if not edit.connect_material_expressions(src,'',body,key):
                raise RuntimeError(key)
        body.set_editor_property('code',r"""
float3 d=-normalize(ViewDir.yzx);
float3 core=normalize(float3(.314,.359,.878));
float3 along=normalize(float3(-.888,.45,.134));
float3 pole=normalize(cross(along,core));
float2 uv=float2(.5-atan2(dot(d,along),dot(d,core))*.159154943,
                 .5-asin(clamp(dot(d,pole),-1.,1.))*.318309886);
float2 dx=ddx(uv),dy=ddy(uv);
dx.x-=round(dx.x);
dy.x-=round(dy.x);
float3 stars=Texture2DSampleGrad(Galaxy,GalaxySampler,uv,dx*.68,dy*.68).rgb;
float3 dust=Texture2DSampleLevel(Galaxy,GalaxySampler,uv,2.25).rgb;
float haze=exp(-4.2*max(d.y,0.));
float3 air=lerp(float3(.009,.019,.052),float3(.055,.072,.114),haze);
float3 light=1.85*dust*float3(1.,.946,1.21)+max(stars-dust,0.)*float3(1.52,1.63,1.91);
float3 cape=(air+light*smoothstep(.01,.204,d.y))*2.7;
float3 port=lerp(float3(.09,.23,.57),float3(.38,.53,.82),haze)
            +float3(.70,.37,.16)*exp(-10.5*max(d.y,0.))
            +light*smoothstep(.12,.46,d.y)*.27;
return lerp(cape,port,Town)*smoothstep(-.025,.022,d.y);
""")
        if not edit.connect_material_property(body,'',u.MaterialProperty.MP_EMISSIVE_COLOR):
            raise RuntimeError('Missing sky emission')
    master('M_IzuJune',galaxy)
    u.log('Anzu galaxy imported')
