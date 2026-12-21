_SPECTRUM = """
struct AnzuWaterBands
{
    float3 sampleBand(float2 pointM, float2 direction, float2 scale, float2 phase)
    {
        float2 transverse = float2(-direction.y,direction.x);
        float2 coord = float2(dot(pointM,direction),dot(pointM,transverse))*scale + phase;
        float2 cell = floor(coord+(coord.x+coord.y)*0.366025404);
        float2 offset0 = coord-cell+(cell.x+cell.y)*0.211324865;
        float2 corner = offset0.x>offset0.y ? float2(1,0) : float2(0,1);
        float2 offset1 = offset0-corner+0.211324865;
        float2 offset2 = offset0-0.577350269;
        float3 xx = float3(offset0.x,offset1.x,offset2.x);
        float3 yy = float3(offset0.y,offset1.y,offset2.y);
        uint3 ix = uint3(int3(cell.x,cell.x+corner.x,cell.x+1.0));
        uint3 iy = uint3(int3(cell.y,cell.y+corner.y,cell.y+1.0));
        uint3 hashVal = ix*0x8da6b343u ^ iy*0xd8163841u;
        hashVal = (hashVal ^ (hashVal >> 16u))*0x7feb352du;
        hashVal = (hashVal ^ (hashVal >> 15u))*0x846ca68bu;
        hashVal ^= (hashVal >> 16u);
        float3 gx = float3(hashVal & 65535u)*(2.0/65535.0)-1.0;
        float3 gy = float3(hashVal >> 16u)*(2.0/65535.0)-1.0;
        float3 inv = rsqrt(max(gx*gx+gy*gy,0.0001));
        gx *= inv;
        gy *= inv;
        float3 influence = max(0.5-xx*xx-yy*yy,0.0);
        float3 cube = influence*influence*influence;
        float3 weight = cube*influence;
        float3 planes = gx*xx+gy*yy;
        float3 deriv = -8.0*cube*planes;
        float2 slope = scale*float2(dot(weight,gx)+dot(deriv,xx),dot(weight,gy)+dot(deriv,yy));
        return 88.0*float3(dot(weight,planes),direction*slope.x+transverse*slope.y);
    }
};
AnzuWaterBands spectrum;
"""

_SWELL = _SPECTRUM + """
float2 seaPoint = WSDemote(GetWorldPosition(Parameters)).xy * 0.01;
float3 swell = 0.31*spectrum.sampleBand(seaPoint,float2(0.81,0.586),float2(0.024,0.009),
                                        float2(-0.162,0.008)*AnzuClock);
swell += 0.126*spectrum.sampleBand(seaPoint,float2(0.917,-0.399),float2(0.046,0.022),
                                   float2(25.2,5.8)-float2(0.206,0.014)*AnzuClock);
"""

_DISPLACEMENT = _SWELL + """
float2 offshore = seaPoint-float2(96.0,0.0);
float2 edge = saturate((abs(offshore)-390.0)/380.0);
return float3(sign(offshore)*edge*edge*300000.0,swell.x*100.0);
"""

_OCEAN_SLOPE = _SWELL + """
float projected = 0.000013*AnzuViewDepth/max(0.13,abs(Parameters.CameraVector.z));
float2 warped = seaPoint + 2.4*swell.yz + float2(0.37,-0.26)*swell.x;
float3 wind = spectrum.sampleBand(warped,float2(0.684,0.729),float2(0.167,0.066),
                                  float2(-7.41,31.26)-float2(0.321,0.018)*AnzuClock);
float3 chop = spectrum.sampleBand(warped+wind.x*0.19,float2(0.948,0.318),float2(0.59,0.243),
                                  float2(33.16,-17.24)-float2(0.544,0.048)*AnzuClock);
float3 ripple = spectrum.sampleBand(seaPoint+chop.x*0.043,float2(0.34,0.94),float2(2.37,1.462),
                                    float2(-13.14,-26.28)-float2(1.148,-0.086)*AnzuClock);
float3 response = 1.0-smoothstep(float3(0.73,0.21,0.042),float3(2.41,0.77,0.21),projected.xxx);
float2 smallSlope = 0.078*response.x*wind.yz+0.029*response.y*chop.yz+0.0061*response.z*ripple.yz;
float2 surfaceSlope = swell.yz + smallSlope*(1.0+0.42*swell.x);
AnzuTurbulence = saturate(0.5+dot(float3(wind.x,chop.x,ripple.x)*response,float3(0.42,0.34,0.27)));
float3 gradient = float3(surfaceSlope,0.0);
return normalize(float3(-dot(gradient,Parameters.TangentToWorld[0]),
                        -dot(gradient,Parameters.TangentToWorld[1]),1.0));
"""

_IMPULSE = """
float2 basinDelta = WSDemote(GetWorldPosition(Parameters)).xy*.01-float2(4.4,-16.8);
float2 localUV = clamp(.5 + basinDelta/7.36,.006,.994);
float cycle = frac(AnzuClock*.375)*64.;
float2 cell = float2(fmod(floor(cycle),8.),floor(cycle*.125));
float nextFrame = fmod(floor(cycle)+1.,64.);
float2 cellB = float2(fmod(nextFrame,8.),floor(nextFrame*.125));
float4 impactData = lerp(Texture2DSampleLevel(Bake,BakeSampler,(cell+localUV)*.125,0),
                         Texture2DSampleLevel(Bake,BakeSampler,(cellB+localUV)*.125,0),frac(cycle));
float poolWeight = 1.-smoothstep(3.50,3.66,length(basinDelta));
"""

_BASIN_SLOPE = _IMPULSE + """
float3 waterPoint = WSDemote(GetWorldPosition(Parameters)) * 0.01;
float2 largeSlope = (impactData.rg-.5)*.82*poolWeight;
float2 wavePoint = waterPoint.xy*4.6;
float waveTime = AnzuClock*.81;
float2 weight = float2(.017,.012);
float2 softness = float2(24.,12.);
float flow = 0.;
float3 jetSlope = 0.;
AnzuFoam = impactData.b*poolWeight;
"""
_MICRO_SLOPE = """
float nearFactor = max(0.001,AnzuViewDepth*0.01);
float2 attenuate = 1.0 - smoothstep(softness*0.33,softness,nearFactor.xx);
float3 phaseSlow = float3(dot(wavePoint,float2(1.63,1.39)),
                          dot(wavePoint,float2(-1.3,3.91)),
                          dot(wavePoint,float2(4.51,-2.74)))
                   - waveTime*float3(4.58,6.21,7.17);
float3 slowLayer = sin(phaseSlow + 0.41*sin(phaseSlow.yzx*0.58));
float3 phaseFine = float3(dot(wavePoint,float2(11.2,-6.3)),
                          dot(wavePoint,float2(-17.5,-8.63)),
                          dot(wavePoint,float2(5.12,27.24)))
                   - waveTime*float3(11.15,13.66,16.24);
float3 fineLayer = sin(phaseFine + slowLayer.zxy*0.73);
float2 longWave = float2(slowLayer.x + 0.36*slowLayer.z,slowLayer.y - 0.5*slowLayer.x);
float2 shortWave = float2(fineLayer.x - 0.51*fineLayer.y,fineLayer.z + 0.37*fineLayer.x);
float2 surfaceSlope = largeSlope + longWave*attenuate.x*weight.x + shortWave*attenuate.y*weight.y;
float3 gradient = lerp(float3(surfaceSlope,0.0),jetSlope,flow);
AnzuTurbulence = saturate(0.51+0.23*slowLayer.x+0.17*slowLayer.z
                          +0.16*fineLayer.y*attenuate.y+0.13*fineLayer.z*attenuate.y);
return normalize(float3(-dot(gradient,Parameters.TangentToWorld[0]),
                        -dot(gradient,Parameters.TangentToWorld[1]),1.0));
"""

_OPTICS = """
float3 worldMetres = WSDemote(GetWorldPosition(Parameters))*0.01;
float3 viewMetres = WSDemote(GetWorldCameraOrigin(Parameters))*0.01-worldMetres;
float distanceM = max(0.001,length(viewMetres));
float3 eyeDir = viewMetres/distanceM;
float3 worldN = normalize(mul(float3(AnzuSlope),(float3x3)Parameters.TangentToWorld));
float ndv = saturate(abs(dot(worldN,eyeDir)));
float grazed = 1.0-ndv;
float reflectance = 0.0204 + 0.9796*grazed*grazed*grazed*grazed*grazed;
float pathCorrection = clamp(distanceM/max(0.001,AnzuViewDepth*0.01),1.0,2.4);
float pathM = min(30.0,max(0.0,(AnzuBedDepth-AnzuViewDepth)*0.01)*pathCorrection);
float verticalM = pathM*max(0.1,abs(eyeDir.z));
float softJoin = smoothstep(0.0,0.036,pathM);
float2 xy = worldMetres.xy;
float3 drift = sin(float3(dot(xy,float2(1.5,3.7)),dot(xy,float2(-5.3,2.3)),dot(xy,float2(2.0,-1.7)))
                   + AnzuClock*float3(-1.73,1.24,0.86));
float eddies = saturate(0.52+0.2*drift.x+0.17*drift.y+0.11*drift.z+0.38*(AnzuChurn-0.5));
"""

_OCEAN_OPTICS = _SPECTRUM + """
float3 transmitted = exp(-float3(1.17,0.87,0.65)*pathM);
float3 nearColor = float3(0.019,0.131,0.126);
float3 deepColor = float3(0.006,0.033,0.062);
float3 body = lerp(deepColor,nearColor,transmitted);
float opacity = 0.996-0.57*dot(transmitted,float3(0.20,0.63,0.17));
float foam = 0.0;
if (verticalM < 1.44 && distanceM < 276.0)
{
    float3 wash = spectrum.sampleBand(xy,float2(0.76,0.65),float2(0.36,0.22),
                                      float2(9.47,-33.73)-float2(0.36,0.031)*AnzuClock);
    float3 lace = spectrum.sampleBand(xy+0.14*wash.yz,float2(-0.43,0.903),float2(2.52,1.57),
                                      float2(-5.21,11.48)-float2(0.42,0.057)*AnzuClock);
    float runup = 0.22+0.88*smoothstep(-0.27,0.71,wash.x);
    float edgeMask = 1.0-smoothstep(0.012,runup,verticalM);
    float density = 0.59*wash.x+0.34*lace.x+0.58*(AnzuChurn-0.36);
    foam = 0.69*edgeMask*smoothstep(-0.14,0.48,density)*softJoin*(1.0-smoothstep(85.0,276.0,distanceM));
}
float glossWidth = 0.113+0.063*AnzuChurn+0.065*smoothstep(60.0,390.0,distanceM);
float distortion = 0.078;
float edgeLight = 0.0;
"""

_BASIN_OPTICS = """
float3 attenuation = exp(-float3(1.46,.67,.47)*min(pathM,1.35));
float3 body = lerp(float3(.014,.085,.103),float3(.10,.254,.243),attenuation);
float opacity = .084+.66*(1.-dot(attenuation,float3(.21,.67,.12)));
float2 shift = .014*drift.xy + worldN.xy*.038;
float4 motes=Texture2DSample(Spume,SpumeSampler,xy*.296+shift+AnzuClock*float2(.036,-.043));
float4 scales=Texture2DSample(Spume,SpumeSampler,xy*.095-shift*.3+AnzuClock*float2(-.011,.016));
float flutter = (motes.a-.5)*.92+(scales.a-.5)*.68;
float foam = smoothstep(.079,.88,AnzuBubble*(.60+eddies*.57+flutter))*.89;
float glossWidth = .043+.068*AnzuChurn;
float distortion = .135;
float edgeLight = 0.;
"""
_FINISH = """
AnzuAlpha = softJoin*saturate(lerp(opacity,0.972,reflectance)+foam*0.56);
AnzuRough = lerp(glossWidth,0.41,foam);
AnzuSpec = lerp(0.255+edgeLight,0.19,foam);
AnzuRefract = 1.0 + distortion*(1.0-reflectance)*(1.0-foam)*softJoin*(1.0-opacity);
return lerp(body,float3(0.69,0.81,0.84),foam);
"""


def create_water(u, edit, mat, mode):
    ocean = mode == 'Yamate/Pacific'
    for key, value in {
        'two_sided': True,
        'blend_mode': u.BlendMode.BLEND_TRANSLUCENT,
        'translucency_lighting_mode': u.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING,
        'screen_space_reflections': True,
        'compute_fog_per_pixel': True,
        'tangent_space_normal': True,
        'refraction_method': u.RefractionMode.RM_PIXEL_NORMAL_OFFSET
    }.items():
        mat.set_editor_property(key, value)
    edit.set_base_material_usage(mat, u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES, True)

    def node(cls, x, y):
        return edit.create_material_expression(mat, cls, x, y)

    def custom(title, x, y, source, inputs, outputs=()):
        expr = node(u.MaterialExpressionCustom, x, y)
        expr.set_editor_property('description', title)
        expr.set_editor_property('output_type', u.CustomMaterialOutputType.CMOT_FLOAT3)
        for pin, src, output in inputs:
            edit.add_custom_input(expr, pin)
            if not edit.connect_material_expressions(src, output, expr, pin):
                raise RuntimeError(f'{title} could not connect {pin}')
        for pin in outputs:
            edit.add_custom_output(expr, pin, u.CustomMaterialOutputType.CMOT_FLOAT1)
        expr.set_editor_property('code', source)
        return expr

    def assign(expr, pin, prop):
        if not edit.connect_material_property(expr, pin, prop):
            raise RuntimeError(f'{mode} could not connect {prop}')

    clock = node(u.MaterialExpressionTime, -1310, 125)
    eye = node(u.MaterialExpressionPixelDepth, -1310, 370)
    bed = node(u.MaterialExpressionSceneDepth, -850, 610)
    common = [('AnzuClock', clock, ''), ('AnzuViewDepth', eye, '')]
    wave_inputs = common.copy()
    if not ocean:
        atlas = node(u.MaterialExpressionTextureObject, -1310, -200)
        atlas.set_editor_property('texture',u.EditorAssetLibrary.load_asset('/Game/Anzu/Textures/T_BasinImpulse'))
        atlas.set_editor_property('sampler_type',u.MaterialSamplerType.SAMPLERTYPE_MASKS)
        wave_inputs.append(('Bake',atlas,''))
    slope = custom('Surface ripples', -880, 40,
                   _OCEAN_SLOPE if ocean else _BASIN_SLOPE + _MICRO_SLOPE,
                   wave_inputs, ('AnzuTurbulence',) if ocean else ('AnzuTurbulence','AnzuFoam'))
    bubbles=[]
    if not ocean:
        spume = node(u.MaterialExpressionTextureObject, -870, 915)
        spume.set_editor_property('texture',u.EditorAssetLibrary.load_asset('/Game/Anzu/Textures/T_HonedAggregate'))
        spume.set_editor_property('sampler_type',u.MaterialSamplerType.SAMPLERTYPE_MASKS)
        bubbles=[('AnzuBubble',slope,'AnzuFoam'),('Spume',spume,'')]
    optics = custom('Water column', -435, 310,
                    _OPTICS + (_OCEAN_OPTICS if ocean else _BASIN_OPTICS) + _FINISH,
                    common + [('AnzuBedDepth', bed, ''), ('AnzuSlope', slope, ''),
                              ('AnzuChurn', slope, 'AnzuTurbulence')] + bubbles,
                    ('AnzuAlpha', 'AnzuRough', 'AnzuSpec', 'AnzuRefract'))
    prop = u.MaterialProperty
    assign(slope, '', prop.MP_NORMAL)
    assign(optics, '', prop.MP_BASE_COLOR)
    assign(optics, 'AnzuAlpha', prop.MP_OPACITY)
    assign(optics, 'AnzuRough', prop.MP_ROUGHNESS)
    assign(optics, 'AnzuSpec', prop.MP_SPECULAR)
    assign(optics, 'AnzuRefract', prop.MP_REFRACTION)
    if ocean:
        offset = custom('Offshore swell', -435, 885, _DISPLACEMENT, [('AnzuClock', clock, '')])
        assign(offset, '', prop.MP_WORLD_POSITION_OFFSET)
    return mat
