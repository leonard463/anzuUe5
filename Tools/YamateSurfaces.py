from pathlib import Path
import unreal as u

base = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
scans = ['asphalt_04','asphalt_02','bark_willow_02','painted_plaster_wall','rough_plaster_03',
         'red_brick_03','concrete_wall_007','worn_plaster_wall','aerial_grass_rock','weathered_brown_planks']

def import_scans(lib, tools):
    tasks = []
    for name in scans:
        for suffix, compression in [('Diffuse','DEFAULT'),('nor_dx','NORMALMAP'),('arm','MASKS')]:
            key = name+'_'+suffix
            task = u.AssetImportTask()
            for k,v in dict(filename=str(base/'Art/Surfaces'/(key+'.jpg')), destination_name='T_'+key,
                            destination_path='/Game/Anzu/Textures', automated=True, async_=False,
                            save=False, replace_existing=True, replace_existing_settings=True).items():
                task.set_editor_property(k,v)
            tasks.append((task,compression))
    tools.import_asset_tasks([t for t,_ in tasks])
    for t,compression in tasks:
        tex = next(o for o in t.get_objects() if isinstance(o,u.Texture2D))
        tex.set_editor_property('compression_settings',getattr(u.TextureCompressionSettings,'TC_'+compression))
        tex.set_editor_property('srgb',compression=='DEFAULT')
        tex.set_editor_property('virtual_texture_streaming',False)
        tex.set_editor_property('flip_green_channel',False)
        if not lib.save_loaded_asset(tex,False):
            raise RuntimeError(tex.get_name())

def dress(graph, master, attach):
    field = """
float3 p=WSDemote(GetWorldPosition(Parameters))*.01;
float3 n=normalize(Parameters.TangentToWorld[2]);
float3 w=pow(abs(n),8.);
w/=max(.001,w.x+w.y+w.z);
float2 m=abs(n.z)>.707?p.xy:float2(dot(p.xy,float2(.973,1.019)),-p.z);
float4 dry=Texture2DSample(Patina,PatinaSampler,m/float2(8.72,6.52));
float4 broad=Texture2DSample(Patina,PatinaSampler,(m.yx+.41*m)*.039);
float shadow=saturate(dry.a*.87+.42*broad.b-.22);
MetalOut=0.;
SpecOut=.38;
float rain=shadow*(1.-abs(n.z));
"""
    relief="""
float2 a=p.yz*float2(1.,-1.)/period;
float2 b=p.xz*float2(1.,-1.)/period;
float2 c=p.xy/period;
float3 pigment=Texture2DSample(ColorMap,ColorMapSampler,a).rgb*w.x+
               Texture2DSample(ColorMap,ColorMapSampler,b).rgb*w.y+
               Texture2DSample(ColorMap,ColorMapSampler,c).rgb*w.z;
float2 ax=Texture2DSample(SlopeMap,SlopeMapSampler,a).rg*2.-1.;
float2 ay=Texture2DSample(SlopeMap,SlopeMapSampler,b).rg*2.-1.;
float2 az=Texture2DSample(SlopeMap,SlopeMapSampler,c).rg*2.-1.;
float3 slope=float3(0.,ax.x,-ax.y)*w.x+float3(ay.x,0.,-ay.y)*w.y+float3(az,0.)*w.z;
float2 mask=Texture2DSample(ArmMap,ArmMapSampler,a).rg*w.x+
            Texture2DSample(ArmMap,ArmMapSampler,b).rg*w.y+
            Texture2DSample(ArmMap,ArmMapSampler,c).rg*w.z;
float3 tone=pigment*paint*Tint.rgb;
float variation=1.+.36*(broad.b-.5)+.13*(dry.b-.5);
"""
    seal="""
FinishNormal=normalize(n+gain*(slope-n*dot(n,slope)));
OcclusionOut=clamp(mask.r,.43,1.);
RoughOut=clamp(.83*mask.g+.13+.16*(dry.b-.5)-.047*rain,.27,.96);
return clamp(tone*variation*(1.-rain*float3(.29,.275,.24)),.003,.825);
"""
    plaster="""
float2 run=float2(m.x*.278,m.y*.173)+.12*broad.ba;
float3 under=Texture2DSample(Weather,WeatherSampler,run).rgb;
float2 old=Texture2DSample(OldNormal,OldNormalSampler,run).rg*2.-1.;
float2 salt=Texture2DSample(OldMask,OldMaskSampler,run).rg;
float runoff=Texture2DSample(Patina,PatinaSampler,float2(m.x*.64,m.y*.094)).a;
float damage=smoothstep(.28,.84,rain+(.6-under.g)*.46+.29*(1.-salt.x)+.27*runoff)*.69;
tone*=1.-.23*runoff*rain-.14*dry.a;
tone=lerp(tone,tone*(under*float3(3.34,3.44,3.23)+.16),damage);
slope+=float3(old.x*w.y,old.x*w.x,-old.y)*damage;
mask=lerp(mask,salt,damage);
"""
    seepage="""
float2 cell=Layout-float2(32.,0.);
float4 localWear=Texture2DSample(Runoff,RunoffSampler,saturate(cell));
localWear*=step(32.,Layout.x)*step(Layout.x,33.)*(1.-abs(n.z));
float chips=localWear.b;
float trail=saturate(localWear.r*(.43+chips+.51*runoff));
float baseMoss=saturate(localWear.g*(.32+.96*chips));
float flake=smoothstep(.24,.54,trail*.34+.44*chips+.31*baseMoss+.18*dry.a-.24*under.g);
tone*=1.-trail*float3(.483,.472,.421)-baseMoss*float3(.32,.261,.326);
tone=lerp(tone,tone*float3(.62,.59,.491)+under*float3(.496,.46,.408),flake*.84);
slope+=float3(old.x*w.y,old.x*w.x,-old.y)*(.22*chips+.5*flake);
mask.r*=1.-.4*localWear.a;
mask.y+=.15*flake-.18*trail;
"""
    tarmac="""
float2 local=p.xy/float2(6.78,5.07)+broad.ba*.057;
float3 chip=Texture2DSample(Weather,WeatherSampler,local).rgb;
float2 aggregate=Texture2DSample(OldNormal,OldNormalSampler,local).rg*2.-1.;
float2 worn=Texture2DSample(OldMask,OldMaskSampler,local).rg;
float patch=smoothstep(.26,.78,broad.b*.63+dry.b*.46);
float4 splits=Texture2DSample(Patina,PatinaSampler,p.xy/16.384+.004*broad.ab);
float tar=splits.r*smoothstep(.1,.74,broad.b);
tone=lerp(tone,chip*float3(.76,.79,.86),.19+patch*.68);
tone*=1.-.47*splits.g-.36*tar;
mask=lerp(mask,worn,.63);
mask.y-=.21*tar;
slope.xy+=aggregate*(.32+.6*patch);
float2 road=p.xy;
float hub=abs(road.y+59.4);
float along=abs(road.x+17.86);
float onStreet=1.-smoothstep(3.28,3.46,hub);
float trackDist=abs(hub-1.78);
float wheel=exp(-pow(abs((trackDist-.665+dry.g*.19)*4.55),2.));
float grit=smoothstep(2.41,3.45,hub);
float4 seam=Texture2DSample(Patina,PatinaSampler,road.yx*float2(.168,.081));
float scar=abs(hub-2.25+(.5-broad.a)*.038+(.5-seam.b)*.037);
float edge=1.-smoothstep(.0,.031,scar);
float repair=smoothstep(2.243,2.275,hub+.041*(.5-seam.b))*smoothstep(1.94,2.03,along)*(1.-smoothstep(18.,20.,along));
float gritTint=saturate(pigment.g*1.9);
float dust=grit*smoothstep(.25,.65,gritTint*dry.a+dry.b*.73);
tone=lerp(tone,tone*(1.-.174*wheel-.247*repair-.424*edge)+float3(.066,.048,.027)*dust,onStreet);
mask.y-=onStreet*(.14*wheel+.11*repair);
tone*=.86+.26*seam.b;
slope.xy+=onStreet*edge*float2(0.,sign(hub-2.25)*.42);

"""
    wood="""
float2 section=float2(m.x*.65,-p.z*.53);
float3 knots=Texture2DSample(Weather,WeatherSampler,section).rgb;
float2 splinter=Texture2DSample(OldNormal,OldNormalSampler,section).rg*2.-1.;
float2 polish=Texture2DSample(OldMask,OldMaskSampler,section).rg;
tone*=.85+knots.g*2.2;
slope+=float3(splinter.x*w.y,splinter.x*w.x,-splinter.y)*.18;
mask=lerp(mask,polish,.36);
float moss=smoothstep(.46,.81,broad.b*.32+dry.b*.55+.17-.15*n.x);
tone=lerp(tone,float3(.068,.082,.021),moss*.44);
"""
    paint="""
float chips=smoothstep(.17,.34,pigment.g+.14*(dry.b-.5));
tone=lerp(float3(.081,.078,.074),float3(.63,.607,.55),chips*.62+.38)*(.87+.47*pigment.r);
"""
    mineral="""
float2 course=float2(dot(p.xy,float2(1.,1.)),-p.z);
float4 chip=Texture2DSample(Patina,PatinaSampler,course/float2(2.13,1.33));
float ash=smoothstep(.22,.77,.66*chip.b+.46*dry.a);
tone*=.78+.38*chip.b;
tone=lerp(tone,float3(.082,.077,.059),ash*rain*.37);
"""
    shell="""
float2 at=float2(m.x*.66,-p.z*.39);
float3 fibre=Texture2DSample(Weather,WeatherSampler,at).rgb;
float sanding=clamp((fibre.r-.164)*1.55,-.25,.278);
float age=clamp(1.-.23*rain-.23*dry.a+sanding,.46,1.32);
tone=paint*age*(.84+.67*pigment.g);
mask.y=.56+.19*dry.a;
"""
    stoneSteps="""
float2 curb=p.xy-float2(0.,-33.08);
float angle=atan2(curb.x,curb.y);
float radius=length(curb);
float2 uv=float2(angle*25.7,radius*2.23);
float seam=min(frac(uv.x),1.-frac(uv.x));
float radial=1.-smoothstep(.001,.007+fwidth(uv.x),seam);
float onStep=step(26.,radius)*step(radius,36.)*step(-.356,angle)*step(angle,.955);
tone=lerp(tone,float3(.47,.435,.391)*Tint.rgb,.37);
tone*=1.-onStep*(radial*.43+.132*dry.b+.121*broad.a);
mask.r*=1.-radial*onStep*.32;
"""
    rail="""
float4 spot=Texture2DSample(Patina,PatinaSampler,m*float2(1.674,.873));
float dust=saturate(spot.b*.64+.32*dry.a+.34*spot.a);
float rust=smoothstep(.825,.947,dust+.244*spot.r+.092*rain);
float bloom=saturate(n.z)*smoothstep(.32,.82,dry.b+spot.a*.26);
tone=paint*(.684+.274*pigment+.35*dry.b+.21*spot.b-.17*spot.g);
tone=lerp(tone,float3(.169,.073,.026),rust*.81);
tone=lerp(tone,float3(.351,.272,.216),bloom*.121);
mask.g=.196+.25*spot.a+.343*rust+.176*bloom;
MetalOut=.138+.22*rust;
SpecOut=.51;
"""
    ceramic="""
float4 film=Texture2DSample(Patina,PatinaSampler,m*float2(1.17,.65));
float randScale=step(.452,broad.a+dry.b*.22);
float moss=smoothstep(.44,.765,film.b*.69+dry.a*.46+.187*randScale);
float3 fired=paint*(.503+.436*pigment+dry.a*.317+film.b*.17+.066*randScale);
tone=lerp(fired,lerp(fired*.593,float3(.12,.123,.056),.38),.58*moss);
tone*=1.-.33*film.r-.3*film.g;
mask.g=.292+.188*film.b+.28*moss;
SpecOut=.42;
"""
    weave="""
float2 uvLoom=m*float2(441.,569.);
float2 thread=.5+.5*cos(6.283*uvLoom);
float2 detail=1.-smoothstep(.19,.497,fwidth(uvLoom));
float2 foldField=float2((p.x+p.y)*3.19,-p.z*.19);
float gathering=sin(6.283*(foldField.x+.085*dry.b+.012*sin(foldField.y*4.)));
float fold=.5+.5*gathering;
tone=paint*(.74+.17*dry.a+.074*fold+.044*dot(thread,detail))*(.68+.45*pow(fold,1.4));
slope=float3(.204*w.y*gathering,.204*w.x*gathering,0.);
mask.r=.68+.3*fold;
mask.g=.856;
SpecOut=.204;
"""
    for label,slots,scan,meters,color,strength,extra,second in [
        ('Lacquer',[73],6,1.21,(.705,.724,.656),.187,rail,None),
        ('Ironwork',[70],6,1.33,(.042,.058,.059),.225,rail,None),
        ('RoofRidge',[82],4,1.65,(.049,.058,.078),.227,ceramic,None),
        ('Kiln',[85],4,1.41,(.183,.082,.044),.27,ceramic,None),
        ('BlueTile',[89],4,1.35,(.049,.116,.139),.26,ceramic,None),
        ('Earthenware',[113],6,1.18,(.398,.141,.079),.34,ceramic,None),
        ('Muslin',[74],3,1.26,(.466,.419,.342),.72,weave,None),
        ('Linen',[76],3,1.28,(.695,.621,.519),.55,weave,None),
        ('Promenade',[1],4,2.74,(1.2,1.24,1.34),.31,stoneSteps,None),
        ('Sandstone',[108,158],0,1.38,(1.38,1.24,1.03),.36,mineral,None),
        ('OchreRender',[92],3,2.91,(1.42,.928,.457),.82,plaster,7),
        ('MistRender',[97],3,3.14,(.85,1.004,1.12),.66,plaster,7),
        ('ApricotRender',[102],3,2.92,(1.27,1.02,.85),.75,plaster,7),
        ('GardenCedar',[69,146],9,1.67,(.251,.102,.041),.42,shell,9),
        ('Joinery',[64],9,1.42,(.033,.135,.119),.33,shell,9),
        ('Flashing',[72],6,1.84,(.117,.077,.051),.32,mineral,None),
        ('SillStone',[80],4,2.32,(.924,1.04,1.12),.31,mineral,None),
        ('YamateRender',[65],3,2.94,(1.27,1.17,.94),.58,plaster,7),
        ('Limewash',[87],3,2.47,(1.243,1.266,1.17),.67,plaster,7),
        ('CeladonRender',[83],3,2.78,(.771,1.036,.842),.72,plaster,7),
        ('ChapelRender',[48],3,3.45,(1.44,1.54,1.52),.48,plaster,7),
        ('BrickBond',[86,171],5,1.42,(1.09,.85,.77),.68,'',None),
        ('ShutteredConcrete',[79],6,3.64,(1.1,1.16,1.29),.68,mineral,None),
        ('CutStone',[77,163],4,3.76,(1.01,1.21,1.52),.24,'tone=lerp(tone,float3(.326,.303,.263)*Tint.rgb,.39);',None),
        ('Asphalt',[105],0,3.1,(.32,.34,.4),.69,tarmac,1),
        ('LinePaint',[106],0,1.68,(1.,1.,1.),.4,paint,None),
        ('Bole',[28,166,176],2,2.15,(.52,.58,.62),.94,wood,9),
        ('Verge',[25,103,104],8,5.6,(1.,1.,1.),.42,'tone=lerp(float3(.039,.069,.014),float3(.123,.172,.044),smoothstep(.035,.235,pigment.g))*(.82+.37*broad.b);',None),
        ('Deck',[0],0,1.8,(1.12,1.1,1.02),.49,'tone=lerp(tone,float3(.36,.34,.31)*Tint.rgb,.32);',None),
        ('Gravel',[7],0,1.06,(1.22,1.04,.88),.66,'tone=lerp(tone,float3(.315,.209,.141)*Tint.rgb,.36);',None),
        ('Pavers',[107],6,2.95,(.98,.965,.93),.32,mineral,None)]:
        name=scans[scan]
        layers=dict(Tint='@VertexColor',ColorMap=name+'_Diffuse',SlopeMap=name+'_nor_dx',
                    ArmMap=name+'_arm',Patina='YamateWear')
        if second is not None:
            sub=scans[second]
            layers.update(Weather=sub+'_Diffuse',OldNormal=sub+'_nor_dx',OldMask=sub+'_arm')
        if extra==plaster and (base/'Art/Surfaces/YamateRunoff.png').exists() and label!='ChapelRender':
            layers.update(Layout='@TextureCoordinate',Runoff='YamateRunoff')
            extra+=seepage
        settings=f"float period={meters};float3 paint=float3{color};float gain={strength};\n"
        code=field+settings+relief+extra+seal
        parent=master('M_Yamate'+label,lambda mat:graph(mat,code,layers))
        for i in slots:
            attach(i,parent)
    window=field+"""
float island=floor((Pane.x-31.75)*.5);
float2 uv=float2(Pane.x-32.-2.*island,1.-Pane.y);
float phase=frac(sin(island*2.372+13.73+Seed*.82)*178.43);
float2 rim=min(uv,1.-uv);
float3 rightEdge=normalize(float3(-n.y,n.x,.0001));
float2 ray=-float2(dot(Eye,rightEdge),Eye.z)/max(.16,abs(dot(Eye,n)));
float2 pos=(uv-.5)*float2(1.57,1.43)+float2(0.,.27);
float2 edge=(float2(1.72,1.42)-sign(ray)*pos)/max(.0002,abs(ray));
float depth=min(3.43,min(edge.x,edge.y));
float2 hit=pos+ray*depth;
float wall=step(edge.x,edge.y)*step(depth,3.428);
float3 tint=lerp(float3(.022,.027,.026),float3(.058,.049,.043),phase);
float3 room=tint*(.38+.37*wall+.22*smoothstep(-1.4,1.2,hit.y));
float2 layer=pos+ray*.235;
float pleat=.5+.5*sin(layer.x*57.+layer.y*.6+phase*5.);
float shade=smoothstep(.46,.472,layer.y+.45*phase);
float gather=smoothstep(.56,.612,abs(layer.x)+.026*pleat+.26*(phase-.5));
float3 linen=lerp(float3(.062,.073,.069),float3(.147,.115,.088),phase);
room=lerp(room,linen*(.56+.44*pleat),gather*.74);
room=lerp(room,float3(.077,.069,.058)*(.56+.44*smoothstep(.11,.19,frac(layer.y*24.))),shade*.79);
float dusty=.024+.102*dry.a+.057*broad.b;
float3 result=tint*float3(.65,.77,.89);
if(Pane.x>31.91){
    float frame=smoothstep(0.,.055,min(rim.x,rim.y));
    result=room*(.316+.575*frame);
    dusty+=.17*(1.-frame);
}
float2 warp=Texture2DSample(Patina,PatinaSampler,m*.36).ba-.5;
FinishNormal=normalize(n+float3(warp.x*w.y,warp.x*w.x,warp.y)*.021);
RoughOut=clamp(dusty,.072,.335);
SpecOut=.69;
MetalOut=.219;
OcclusionOut=.94;
return result*(.76+.54*dry.b);
"""
    master_glass=master('M_YamateCasement',lambda mat:graph(mat,window,dict(Patina='YamateWear',Pane='@TextureCoordinate',Eye='@CameraVectorWS',Seed='@PerInstanceRandom')))
    attach(68,master_glass)
    attach(88,master_glass)
    botanical="""
float3 N=normalize(Parameters.TangentToWorld[2]);
float3 T=normalize(Parameters.TangentToWorld[0]);
float3 B=normalize(Parameters.TangentToWorld[1]);
float flower=step(3.5,UV.x)*step(UV.x,5.1);
float organ=step(-.1,UV.x)*step(UV.x,5.1);
float u=UV.x-4.*flower-.5;
float v=saturate(UV.y);
float ridge=exp(-abs(u)*169.);
float r=sin(65.*v-abs(u)*36.-9.*u*u);
float veins=pow(saturate(r),9.)*(1.-abs(u)*1.7);
float2 p=WSDemote(GetWorldPosition(Parameters)).xy*.031;
float4 noise=Texture2DSample(Grain,GrainSampler,p);
float fold=sin((u+noise.g*.011)*35.);
float2 warp=(noise.rg-.5)*.325+float2((1.-flower)*sign(u)*ridge*.19+flower*fold*.092,(veins*.064-.025)*(1.-flower));
FinishNormal=normalize(N+T*warp.x+B*warp.y);
float3 color=Tint.rgb*(.69+.38*noise.b+.22*noise.a);
float blade=saturate((color.g-color.r)*21.);
color=lerp(color,color*float3(.545,.612,.475),blade);
color*=.61+.396*smoothstep(.025,.895,v)+.081*abs(u);
color+=blade*float3(.028,.036,.007)*(.51*veins+ridge);
color*=1.+.077*flower*fold;
SpecOut=.295+.065*blade;
RoughOut=.59-.185*blade+.22*noise.r;
MetalOut=0.;
OcclusionOut=.73+.27*v;
Through=color*(.208+.354*flower);
return clamp(color,.002,.85);
"""
    master('M_YamateLeaf',lambda mat:graph(mat,botanical,dict(Tint='@VertexColor',UV='@TextureCoordinate',Grain='HonedAggregate')))
    u.log('Anzu Yamate scanned materials ready')
