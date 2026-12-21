import unreal as u

lib = u.EditorAssetLibrary
edit = u.MaterialEditingLibrary
folder = '/Game/Anzu/Materials'

def passage(name, code, screen=False):
    path = folder + '/' + name
    mat = (lib.load_asset(path) if lib.does_asset_exist(path)
           else u.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, u.Material, u.MaterialFactoryNew()))
    edit.delete_all_material_expressions(mat)
    mat.set_editor_property('two_sided', True)
    mat.set_editor_property('blend_mode', u.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property('shading_model', u.MaterialShadingModel.MSM_UNLIT)
    if not screen:
        edit.set_base_material_usage(mat, u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
    node = edit.create_material_expression(mat, u.MaterialExpressionCustom, -410, 0)
    node.set_editor_property('output_type', u.CustomMaterialOutputType.CMOT_FLOAT3)
    node.set_editor_property('description', name)
    def pin(label, cls, y, default=None):
        src = edit.create_material_expression(mat, cls, -850, y)
        if default is not None:
            src.set_editor_property('parameter_name', label)
            src.set_editor_property('default_value', default)
        edit.add_custom_input(node, label)
        assert edit.connect_material_expressions(src, '', node, label)
    pin('Coord', u.MaterialExpressionTextureCoordinate, -240)
    if screen:
        pin('Seconds', u.MaterialExpressionScalarParameter, -60, 0.0)
        pin('Aspect', u.MaterialExpressionScalarParameter, 120, 1.77778)
    else:
        pin('ClockTime', u.MaterialExpressionTime, -50)
    edit.add_custom_output(node, 'Coverage', u.CustomMaterialOutputType.CMOT_FLOAT1)
    node.set_editor_property('code', code)
    output = node
    if not screen:
        output = edit.create_material_expression(mat, u.MaterialExpressionEyeAdaptationInverse, -160, -70)
        strength = edit.create_material_expression(mat, u.MaterialExpressionConstant, -410, 260)
        strength.set_editor_property('r', 1.0)
        for source, key in zip((node, strength), edit.get_material_expression_input_names(output)):
            assert edit.connect_material_expressions(source, '', output, key)
    assert edit.connect_material_property(output, '', u.MaterialProperty.MP_EMISSIVE_COLOR)
    assert edit.connect_material_property(node, 'Coverage', u.MaterialProperty.MP_OPACITY)
    result = edit.recompile_material(mat)
    if result:
        raise RuntimeError(str(result))
    if not lib.save_loaded_asset(mat, False):
        raise RuntimeError(path)

passage('M_CloverVortex', r"""
float2 p = Coord*2.-1.;
float r = length(p);
float t = ClockTime;
float a = atan2(p.y,p.x+.000001);
float v = a+4.55*log(1.+r*2.6)+t*1.05;
float bend = .32*sin(3.*a+8.7*r+t*1.8)+.15*cos(8.*v-2.1*t+7.*r);
float swirl = 4.*v + bend + .6*sin(2.*v-1.7*t);
float vein = .5+.5*sin(swirl);
float film = .5+.5*cos(7.*v+2.3*bend-1.64*t);
float froth = .5+.5*sin(22.*v+.75*cos(11.*v+t)+4.*bend-7.8*t);
float streamer = pow(vein,7.)*(.33+.67*film) + pow(film,16.)*.30;
float edge = exp2(-48.*abs(r-.966));
float well = exp2(-r*r*42.);
float ripples = pow(froth,9.)*smoothstep(.16,.58,r)*(.55*vein+.45*film);
float disk = smoothstep(.012,.13,r)*(1.-smoothstep(.97,1.002,r));
float sparks = 0.;
[unroll] for(int i=0;i<3;i++){
    float u = v*1.9098593 + i*4.25 - t*(.35+i*.12);
    float k = floor(u);
    float s = frac(sin((k+i*17.31)*83.71)*7713.8);
    float2 d = float2((frac(u)-.5)*.52*r,r-.12-.82*frac(12.*s-.145*t));
    sparks += exp2(-dot(d,d)*17500.)*smoothstep(.21,.5,r);
}
float light = disk*(streamer+.28*ripples);
Coverage = saturate(.22+.26*vein*disk+.13*r+.29*light+.26*edge+.5*sparks+.27*well);
float3 base = lerp(float3(.033,.10,.38),float3(.035,.62,.91),saturate(.28+.65*vein+.17*film-.40*well));
return base*(.45+.34*r)+float3(.39,.94,1.)*(light*1.86+edge*1.75+well*1.25)+float3(1.,.94,.63)*sparks*5.;
""")

passage('M_CloverArrival', r"""
float2 p=(Coord-.5)*float2(Aspect,1.)/min(1.,Aspect);
float r=length(p);
float t=Seconds;
float depart=smoothstep(.013,.595,t);
float arrive=smoothstep(.67,1.35,t);
float fade=1.-smoothstep(1.56,1.98,t);
float a=atan2(p.y,p.x+.000001);
float ring=.5+.5*sin(5.*a+30.*r+7.*t+.34*cos(7.*a-8.*r));
float sky=depart*(1.-smoothstep(.83,1.81,t));
float edge=saturate(1.1*r+.23*ring);
float3 color=lerp(float3(.83,.99,.98),float3(.105,.485,.78),edge*.78)*sky;
float opacity=sky;
float2 axis=float2(cos(.24+.43*(1.-arrive)),sin(.24+.43*(1.-arrive)));
float2 q=float2(dot(p,axis),dot(p,float2(-axis.y,axis.x)));
float outline=0., inset=0., gleam=0., dust=0.;
[unroll] for(int i=0;i<4;i++){
    float u=smoothstep(.60+.037*i,1.22+.037*i,t);
    float ang=1.48*(1.-u);
    float2 b=float2(dot(q,float2(cos(ang),sin(ang))),dot(q,float2(-sin(ang),cos(ang))));
    b.y+=.413*(1.-u);
    float scale=.122*(.37+.63*u+.077*sin(3.14159*u));
    float2 s=b/scale;
    s.y=-s.y-.014;
    float2 h=float2(abs(s.x),s.y);
    float d=length(h-float2(.235,.65))-.312;
    float flank=max(abs(s.x)*.766-s.y*.628,-s.y);
    d=(s.y<.466)?flank:d;
    float width=max(.003,min(.035,fwidth(d)));
    outline=max(outline,1.-smoothstep(.008,.012+width,d));
    inset=max(inset,1.-smoothstep(-.021,-.019+width,d));
    gleam=max(gleam,(1.-smoothstep(-.04,-.03,d))*(.22+.44*saturate(h.y)+.16*(s.x>0.)+.21*exp2(-65.*h.x)));
    q=float2(-q.y,q.x);
}
[unroll] for(int j=0;j<18;j++){
    float k=frac(j*.61803399);
    float w=smoothstep(.42*k+.23,1.20+.18*k,t);
    float ang=k*6.283185+2.9*(1.-w);
    float2 d=p-float2(cos(ang),sin(ang))*(.05+(.36+.48*frac(j*.321))*(1.-w));
    float sz=.0027+.003*frac(1.71*j);
    float2 nd=abs(d)/sz;
    dust+=exp2(-dot(nd,nd)*.3)*(1.-w*w);
}
float clover=smoothstep(.55,.84,t);
float bloom=exp2(-r*r*53.)*clover;
float rim=exp2(-165.*abs(r-.132-.27*smoothstep(1.21,1.86,t)))*smoothstep(1.19,1.33,t)*(1.-smoothstep(1.33,1.67,t));
color+=float3(.47,1.,.86)*(bloom*.39+dust*depart+rim);
opacity=max(opacity,saturate(dust*depart+rim+.35*bloom));
float3 enamel=lerp(float3(.012,.22,.151),float3(.29,.94,.50),gleam);
float3 badge=lerp(float3(1.,.87,.52),enamel,inset);
float bud=(1.-smoothstep(.009,.011,r))*smoothstep(1.12,1.36,t);
badge=lerp(badge,float3(1.,.89,.47),bud);
float mask=max(outline,bud)*clover;
Coverage=max(mask,opacity)*fade;
return lerp(color/max(.09,opacity),badge,mask);
""", True)
u.log('Anzu clover passage ready')
