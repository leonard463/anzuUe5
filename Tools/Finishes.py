"""Extra master materials for geometry where the imported Unity UVs flatten steep surfaces."""
import unreal as u

def build(edit,lib,master,attach,dest):
    prop=u.MaterialProperty
    def node(cls,x,y,**params):
        item=edit.create_material_expression(mat,getattr(u,'MaterialExpression'+cls),x,y)
        for k,v in params.items():
            item.set_editor_property(k,v)
        return item
    def assign(expr,field,pin=''):
        if not edit.connect_material_property(expr,pin,getattr(prop,'MP_'+field)):
            raise RuntimeError('Missing material property '+field)
    def link(source,target,slot,out=''):
        if not edit.connect_material_expressions(source,out,target,slot):
            raise RuntimeError('Missing input '+slot)
    def configure(asset,**params):
        nonlocal mat
        mat=asset
        for key,val in params.items():
            mat.set_editor_property(key,val)
        edit.set_base_material_usage(mat,u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES,True)
        if params.get('blend_mode')!=u.BlendMode.BLEND_TRANSLUCENT:
            edit.set_base_material_usage(mat,u.MaterialUsage.MATUSAGE_NANITE,True)
    def texture(num):
        return lib.load_asset('/Game/Anzu/Textures/T_%04d'%num)

    def basalt(asset):
        configure(asset,two_sided=True,tangent_space_normal=False)
        rock=node('TextureObject',-1300,-400,texture=texture(55))
        normal=node('TextureObject',-1300,-80,texture=texture(56),sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        grass=node('TextureObject',-1300,170,texture=texture(8))
        vc=node('VertexColor',-1300,385)
        cover=node('ScalarParameter',-1300,600,parameter_name='Grass',default_value=0.)
        surface=node('Custom',-735,0,description='Izu andesite, weathering and tidal wetness',
                     output_type=u.CustomMaterialOutputType.CMOT_FLOAT3)
        for key,src in [('RockTex',rock),('Bumps',normal),('Sod',grass),('Paint',vc),('Meadow',cover)]:
            edit.add_custom_input(surface,key)
            link(src,surface,key)
        edit.add_custom_output(surface,'StoneNormal',u.CustomMaterialOutputType.CMOT_FLOAT3)
        edit.add_custom_output(surface,'Grain',u.CustomMaterialOutputType.CMOT_FLOAT1)
        surface.set_editor_property('code',r"""
float3 p=WSDemote(GetWorldPosition(Parameters))*.01;
float3 n=normalize(Parameters.TangentToWorld[2]);
float3 w=pow(abs(n),4.0);
w/=max(.0001,w.x+w.y+w.z);
float3 q=p*.28;
float2 a=q.yz*float2(1.,-1.),b=q.xz*float2(1.,-1.),c=q.xy;
float3 base=Texture2DSample(RockTex,RockTexSampler,a).rgb*w.x
           +Texture2DSample(RockTex,RockTexSampler,b).rgb*w.y
           +Texture2DSample(RockTex,RockTexSampler,c).rgb*w.z;
float3 slow=Texture2DSample(RockTex,RockTexSampler,(p.xy+p.z*float2(.22,.83))*.041).rgb;
float2 nx=Texture2DSample(Bumps,BumpsSampler,a).rg*2.-1.;
float2 ny=Texture2DSample(Bumps,BumpsSampler,b).rg*2.-1.;
float2 nz=Texture2DSample(Bumps,BumpsSampler,c).rg*2.-1.;
float3 grad=float3(0.,nx.x,-nx.y)*w.x+float3(ny.x,0.,-ny.y)*w.y+float3(nz,0.)*w.z;
float3 turf=Texture2DSample(Sod,SodSampler,p.xy*.52).rgb;
float mottling=saturate(dot(slow,float3(.74,1.48,.36)));
float greenery=smoothstep(.43,.86,n.z+.15*(mottling-.5))*max(Meadow,saturate((Paint.g-Paint.r)*4.));
float wet=1.-smoothstep(-16.7,-14.9,p.z+mottling*.83);
float factor=.84+.44*mottling;
float3 stone=base*(.26+.83*Paint)*factor*float3(.91,.985,1.04);
StoneNormal=normalize(n+(grad-n*dot(n,grad))*(.83-.49*greenery));
Grain=lerp(.76+.11*mottling,.32,wet);
return lerp(stone,turf*float3(.57,.78,.54)*factor,greenery)*(1.-.31*wet);
""")
        assign(surface,'BASE_COLOR')
        assign(surface,'NORMAL','StoneNormal')
        assign(surface,'ROUGHNESS','Grain')

    def leaf(asset):
        configure(asset,two_sided=True,blend_mode=u.BlendMode.BLEND_MASKED,opacity_mask_clip_value=.41,
                  shading_model=u.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
        albedo=node('TextureSampleParameter2D',-1540,-400,texture=texture(42),
                    parameter_name='Canopy',sampler_type=u.MaterialSamplerType.SAMPLERTYPE_COLOR)
        tint=node('VectorParameter',-1540,100,parameter_name='Tint',default_value=u.LinearColor(1,1,1,1))
        vc=node('VertexColor',-1540,340)
        pigment=node('Custom',-910,-155,description='Leaf clusters with crown-scale variation',
                     output_type=u.CustomMaterialOutputType.CMOT_FLOAT3)
        for key,src in [('Base',albedo),('Tone',tint),('Brush',vc)]:
            edit.add_custom_input(pigment,key)
            link(src,pigment,key)
        pigment.set_editor_property('code',r"""
float3 p=WSDemote(GetWorldPosition(Parameters))*.01;
float canopy=.85+.087*sin(p.x*1.91+p.y*.71+p.z)+.064*cos(p.x*2.47-p.z*2.33)*sin(p.y*4.49-p.x*.38);
float3 lamina=Base*Tone*Brush;
float wax=saturate((lamina.g-lamina.r)*5.);
float3 leaf=lerp(lamina,lamina*float3(.94,.75,.84)+dot(lamina,float3(.04,.066,.03)),wax);
return saturate(leaf*(canopy+.042*sin(dot(p,float3(6.2,5.7,4.1)))));
""")
        scatter=node('Multiply',-450,180,const_b=.40)
        link(pigment,scatter,'A')
        assign(pigment,'BASE_COLOR')
        assign(scatter,'SUBSURFACE_COLOR')
        assign(albedo,'OPACITY_MASK','A')
        if lib.does_asset_exist('/Game/Anzu/Textures/T_LeafFilm'):
            film=node('TextureSample',-920,620,texture=lib.load_asset('/Game/Anzu/Textures/T_LeafFilm'),
                      sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL)
            assign(film,'NORMAL')
        assign(node('Constant',-420,320,r=.71),'ROUGHNESS')
        assign(node('Constant',-420,470,r=.23),'SPECULAR')

    def cabinet(asset):
        configure(asset,two_sided=False,blend_mode=u.BlendMode.BLEND_TRANSLUCENT,
                  translucency_lighting_mode=u.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
        assign(node('Constant3Vector',-520,-200,constant=u.LinearColor(.32,.5,.52,1)),'BASE_COLOR')
        assign(node('Constant',-460,-60,r=.032),'OPACITY')
        assign(node('Constant',-460,120,r=.103),'ROUGHNESS')
        assign(node('Constant',-460,240,r=.065),'SPECULAR')

    mat=None
    def instance(i,parent,**params):
        attach(i,parent)
        inst=lib.load_asset(dest+'/MI_%04d'%i)
        for key,value in params.items():
            if key=='Canopy':
                edit.set_material_instance_texture_parameter_value(inst,key,texture(value))
            elif key=='Tint':
                edit.set_material_instance_vector_parameter_value(inst,key,u.LinearColor(*value,1.))
            else:
                edit.set_material_instance_scalar_parameter_value(inst,key,value)
        edit.update_material_instance(inst)
        if not lib.save_loaded_asset(inst,False):
            raise RuntimeError(inst.get_name())

    instance(186,master('M_LowIronGlass',cabinet))
    cliff=master('M_IzuBasalt',basalt)
    instance(197,cliff,Grass=1.)
    for i in (198,201,202):
        instance(i,cliff,Grass=0.)
    canopy=master('M_LeafScatter',leaf)
    for i,tex,color in [
        (29,22,(.48,.56,.36)), (165,42,(.87,1.02,.61)), (167,42,(.96,.97,.71)),
        (168,44,(1.01,1.16,.77)),(177,49,(1.10,1.21,1.17)),(178,50,(1.02,1.12,.96)),
        (180,42,(.76,1.04,.56)), (206,42,(.54,.76,.44))]:
        instance(i,canopy,Canopy=tex,Tint=color)
    u.log('Anzu coastal finishes complete')
