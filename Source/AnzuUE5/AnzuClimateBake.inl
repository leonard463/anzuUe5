// Editor-only material post-process. It preserves all upstream photo textures,
// normal maps and per-instance overrides. Rebuilding a district master is safe.
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialExpressionCollectionParameter.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionTime.h"
#include "Materials/MaterialExpressionVertexColor.h"
#include "Materials/MaterialExpressionWorldPosition.h"

namespace AnzuClimateBake
{
    static const FString Library=TEXT("/Game/Anzu/Materials/");
    template <typename T>
    static T* Asset(const FString& Path)
    {
        const FString Name=FPackageName::GetLongPackageAssetName(Path);
        if (FPackageName::DoesPackageExist(Path))
            return LoadObject<T>(nullptr,*(Path+TEXT(".")+Name));
        auto* Pkg=CreatePackage(*Path);
        auto* Value=NewObject<T>(Pkg,*Name,RF_Public|RF_Standalone|RF_Transactional);
        FAssetRegistryModule::AssetCreated(Value);
        return Value;
    }

    static bool Store(UObject* Value)
    {
        Value->PostEditChange();
        Value->MarkPackageDirty();
        UPackage* Pkg=Value->GetOutermost();
        FSavePackageArgs Args;
        Args.TopLevelFlags=RF_Public|RF_Standalone;
        const auto Filename=FPackageName::LongPackageNameToFilename(Pkg->GetName(),FPackageName::GetAssetPackageExtension());
        return UPackage::SavePackage(Pkg,Value,*Filename,Args);
    }

    template <typename T>
    static T* Node(UMaterial* Material,int32 X,int32 Y)
    {
        T* Item=NewObject<T>(Material);
        Item->MaterialExpressionEditorX=X;
        Item->MaterialExpressionEditorY=Y;
        Material->GetExpressionCollection().AddExpression(Item);
        return Item;
    }

    struct FGraph
    {
        UMaterial* Material;
        UMaterialParameterCollection* Collection;
        UMaterialExpressionCustom* Layer;
        int32 Y=0;
        bool bPresent=false;
        FGraph(UMaterial* M,UMaterialParameterCollection* C,const FString& Label)
            :Material(M),Collection(C),Layer(nullptr)
        {
            for (auto& Expression:M->GetExpressions())
            {
                auto* Previous=Cast<UMaterialExpressionCustom>(Expression);
                if (Previous && Previous->Description==Label)
                {
                    Layer=Previous;
                    bPresent=true;
                    return;
                }
            }
            Layer=Node<UMaterialExpressionCustom>(M,-362,203);
            Layer->Description=Label;
            Layer->Inputs.Reset();
            Layer->OutputType=CMOT_Float3;
        }
        void From(FName Name,UMaterialExpression* Source,int32 Port=0)
        {
            auto& Pin=Layer->Inputs.AddDefaulted_GetRef();
            Pin.InputName=Name;
            Pin.Input.Connect(Port,Source);
        }
        // The collection may have been regenerated independently from a saved
        // master. Recover the GUIDs from our input names before deciding to skip.
        bool Relink(FName WetSource=NAME_None)
        {
            bool bChanged=false;
            for (auto& Pin:Layer->Inputs)
            {
                auto* Ref=Cast<UMaterialExpressionCollectionParameter>(Pin.Input.Expression);
                if (!Ref) continue;
                const FName Id=Pin.InputName==TEXT("Wetness")?WetSource:Pin.InputName;
                const FGuid Key=Collection->GetParameterId(Id);
                if (!Key.IsValid() || (Ref->Collection==Collection && Ref->ParameterId==Key && Ref->ParameterName==Id)) continue;
                Ref->Collection=Collection;
                Ref->ParameterName=Id;
                Ref->ParameterId=Key;
                bChanged=true;
            }
            return bChanged;
        }
        void Scalar(FName Name)
        {
            auto* Item=Node<UMaterialExpressionCollectionParameter>(Material,-756,Y);
            Y+=143;
            Item->Collection=Collection;
            Item->ParameterName=Name;
            Item->ParameterId=Collection->GetParameterId(Name);
            From(Name,Item);
        }
        void Inherit(FName Name,EMaterialProperty Key)
        {
            auto& Existing=*Material->GetExpressionInputForProperty(Key);
            if (Existing.Expression)
            {
                auto& Pin=Layer->Inputs.AddDefaulted_GetRef();
                Pin.InputName=Name;
                Pin.Input=Existing;
            }
            else if (Key==MP_Normal)
            {
                auto* Flat=Node<UMaterialExpressionConstant3Vector>(Material,-805,Y);
                Flat->Constant=FLinearColor(0,0,1);
                From(Name,Flat);
                Y+=142;
            }
            else
            {
                auto* Base=Node<UMaterialExpressionConstant>(Material,-807,Y);
                Base->R=.55f;
                From(Name,Base);
                Y+=142;
            }
        }
        void AddOutput(FName Name,ECustomMaterialOutputType Size)
        {
            auto& Out=Layer->AdditionalOutputs.AddDefaulted_GetRef();
            Out.OutputName=Name;
            Out.OutputType=Size;
        }
    };

    static bool Rain(UMaterialParameterCollection* Sky)
    {
        UMaterial* Mat=Asset<UMaterial>(Library+TEXT("M_YamateRain"));
        if (!Mat) return false;
        FGraph Graph(Mat,Sky,TEXT("Yamate | backlit rain"));
        auto* Fx=Graph.Layer;
        if (!Graph.bPresent)
        {
            Mat->SetShadingModel(MSM_Unlit);
            Mat->BlendMode=BLEND_Translucent;
            Mat->TwoSided=true;
            Mat->bDisableDepthTest=false;
            Mat->bOutputTranslucentVelocity=false;
            Graph.Scalar(TEXT("Rain"));
            Graph.Scalar(TEXT("Daylight"));
            Graph.From(TEXT("SpanUV"),Node<UMaterialExpressionTextureCoordinate>(Mat,-808,328));
            Graph.From(TEXT("Visibility"),Node<UMaterialExpressionVertexColor>(Mat,-804,498),4);
            Graph.AddOutput(TEXT("DropOpacity"),CMOT_Float1);
            Fx->RebuildOutputs();
            Mat->GetExpressionInputForProperty(MP_EmissiveColor)->Connect(0,Fx);
            Mat->GetExpressionInputForProperty(MP_Opacity)->Connect(1,Fx);
        }
        Graph.Relink();
        Fx->Code=TEXT(R"RAIN(
float edge=1.-abs(2.*SpanUV.x-1.);
float ends=saturate(SpanUV.y*10.)*saturate(3.1*(1.-SpanUV.y));
DropOpacity=Rain*Visibility*ends*saturate(1.86*edge)*.93;
return float3(.68,.827,1.)*(1.78+1270.*Daylight);
)RAIN");
        return Store(Mat);
    }

    static bool TimeGate(UMaterialParameterCollection* Sky)
    {
        UMaterial* Mat=Asset<UMaterial>(Library+TEXT("M_YamateTimeGate"));
        if (!Mat) return false;
        FGraph Graph(Mat,Sky,TEXT("Yamate | four leaves"));
        auto* Fx=Graph.Layer;
        if (!Graph.bPresent)
        {
            Mat->SetShadingModel(MSM_Unlit);
            Mat->BlendMode=BLEND_Translucent;
            Mat->TwoSided=true;
            Mat->bDisableDepthTest=false;
            Graph.Scalar(TEXT("Daylight"));
            Graph.Scalar(TEXT("Rain"));
            Graph.From(TEXT("GateUV"),Node<UMaterialExpressionTextureCoordinate>(Mat,-816,326));
            Graph.From(TEXT("Fade"),Node<UMaterialExpressionVertexColor>(Mat,-810,507),4);
            auto* Timer=Node<UMaterialExpressionScalarParameter>(Mat,-841,692);
            Timer->ParameterName=TEXT("Seconds");
            Graph.From(TEXT("Age"),Timer);
            auto* Dial=Node<UMaterialExpressionScalarParameter>(Mat,-815,839);
            Dial->ParameterName=TEXT("Dial");
            Graph.From(TEXT("DialHour"),Dial);
            Graph.AddOutput(TEXT("GateAlpha"),CMOT_Float1);
            Fx->RebuildOutputs();
            Mat->GetExpressionInputForProperty(MP_EmissiveColor)->Connect(0,Fx);
            Mat->GetExpressionInputForProperty(MP_Opacity)->Connect(1,Fx);
        }
        Graph.Relink();
        Fx->Code=TEXT(R"GATE(
float power=3.42+Daylight*3610.*(1.-.77*Rain);
float3 opal=float3(.37,1.,.668), gold=float3(1.,.784,.277);
float layer=floor(GateUV.x*.5);
float2 q=(GateUV-float2(2.*layer,0.)-.5)*2.48;
float r=length(q)+.0001;
float angle=atan2(q.y,q.x);
if(layer>1.5)
{
    float rays=pow(saturate(1.-min(abs(q.x),abs(q.y))*16.),3.)*saturate(1.-r);
    float seed=exp(-8.*r);
    GateAlpha=Fade*saturate(1.68*rays+2.*seed);
    return lerp(gold,float3(.91,1.,.94),seed)*power*(2.8+2.3*seed);
}
float cycle=smoothstep(2.87,3.16,Age)*(1.-smoothstep(4.39,4.716,Age));
float turn=Age*1.44+5.*smoothstep(3.08,4.42,Age);
float wave=sin(3.*angle+turn)*.015+cos(7.*angle-turn*.77)*.006;
float rimDistance=abs(r-.907-wave);
float coil=abs(r-.944+.014*cos(5.*angle+turn));
float edge=exp(-rimDistance*95.)+.61*exp(-coil*190.);
float fog=exp(-rimDistance*13.);
float dial=abs(frac(angle*3.8197186+.25+turn*.031)-.5);
float ticks=(1.-smoothstep(.029,.074,dial))*smoothstep(.948,.96,r)*(1.-smoothstep(1.,1.01,r));
float hand=cos(angle-1.5707963+.2617994*DialHour);
float pointer=smoothstep(.9992,.99993,hand)*smoothstep(.61,.79,r)*(1.-smoothstep(1.,1.04,r));
float3 beams=gold*(ticks+pointer*2.+.55*edge)+opal*(edge+fog*.51);
if(layer>.5)
{
    GateAlpha=Fade*saturate(.68*edge+.456*fog+.547*ticks+.1*(1.-r));
    return power*beams*1.42;
}
// Four rotating heart-shaped leaf blades and their midribs.
float a=angle+.7853982-.28*turn;
float s=abs(sin(2.*a));
float leaf=.146+.578*pow(s,.54)-.148*pow(s,24.);
float cut=r-leaf;
float inside=1.-smoothstep(-.021,.021,cut);
float ink=exp(-abs(cut)*104.)+exp(-abs(cut)*22.)*.57;
float vein=pow(s,120.)*inside*saturate(r*4.)*.63;
float spiral=.5+.5*cos(7.*angle-6.3*r-turn*2.07+2.*sin(a*2.));
float field=saturate(1.-smoothstep(.432,.934,r));
float3 color=lerp(float3(.013,.226,.198),float3(.04,.527,.318),spiral*.61+inside*.39);
color+=opal*(ink+.44*vein)+gold*vein+beams+float3(.84,1.,.86)*cycle*field*.85;
GateAlpha=Fade*saturate(field*(.495+.461*cycle)+inside*.28+ink*.97+edge+.69*fog+.846*ticks+pointer);
return power*color;
)GATE");
        return Store(Mat);
    }

    enum EFinish { Street, Soil, Wood, Stone, Auto, Fabric, Hair, Skin };
    static FString Film(EFinish Finish,bool Tangent)
    {
        FString Code=TEXT(R"WET(
float3 original=Pigment.rgb;
float matte=saturate(Grain.r);
WetNormal=Relief.xyz;
WetRoughness=matte;
[branch] if(Wetness<.002) return original;
float3 n=normalize(Parameters.TangentToWorld[2]);
float3 p=WSDemote(GetWorldPosition(Parameters))*.01;
float3 tint=original;
)WET");
        if (Finish==Hair || Finish==Fabric || Finish==Skin)
        {
            Code+=TEXT(R"WET(
float2 uv=Fibres*184.;
float2 q=frac(uv)-.5;
float bead=(1.-smoothstep(.058,.175,length(q*float2(1.28,.83))))*step(.812,frac(52.982*frac(dot(floor(uv),float2(.06711,.00584)))));
float streak=.5+.5*sin(uv.x*3.7+sin(.254*uv.y)+.3*sin(uv.y*1.42));
float soak=Wetness*saturate(.773+.21*n.z+.125*streak+.42*bead);
)WET");
            if (Finish==Fabric)
                Code+=TEXT("tint*=lerp(float3(1,1,1),float3(.53,.594,.642),soak); WetRoughness=lerp(matte,min(matte,.335-.18*bead),soak);\n");
            else if (Finish==Hair)
                Code+=TEXT("tint*=1.-soak*(.27+.152*streak); WetRoughness=lerp(matte,min(matte,.198+.102*streak-.066*bead),soak);\n");
            else
                Code+=TEXT("tint*=1.-soak*.108; WetRoughness=lerp(matte,min(matte,.335-.183*bead),soak*.78);\n");
            Code+=TEXT("return tint;");
            return Code;
        }
        Code+=TEXT(R"WET(
float flat=smoothstep(.83,.984,n.z);
float awning=(abs(p.y+16.80)<7.32 && p.x< -54.36 && p.x> -81.49 && p.z<9.)
          || (abs(p.y+316.84)<8. && abs(p.x+73.1)<14.71 && p.z<.5);
float amount=Wetness*(1.-awning);
float2 a=p.xy+float2(.661,-.386)*p.z;
float2 b=a*.467;
float2 g=floor(b);
float2 f=frac(b); f=f*f*(3.-2.*f);
float4 h=frac(52.982*frac(dot(g,float2(.06711,.00584))+float4(0.,.06711,.00584,.07295)));
float noise=lerp(lerp(h.x,h.y,f.x),lerp(h.z,h.w,f.x),f.y);
float var=.67*noise+.143*sin(dot(a,float2(5.362,1.64))+.67*sin(8.02*a.y))+.089*cos(a.x*12.63-a.y*8.67);
float pond=smoothstep(.243,.577,var+.35*amount-.16)*flat*amount;
float soak=amount*saturate(.38+.6*flat+.17*var);
float2 wave=0.;
)WET");
        if (Finish==Street || Finish==Stone)
        {
            Code+=TEXT(R"WET(
[branch] if(pond*Rain>.024 && Parameters.SvPosition.w<2400.)
{
    float2 coord=a*3.65;
    float2 id=floor(coord);
    float hash=frac(52.982*frac(dot(id,float2(.06711,.00584))));
    float2 delta=frac(coord)-(.384+frac(hash*float2(5.19,7.132))*.232);
    float r=length(delta);
    float t=frac(Seconds*1.81+hash*7.41);
    float dist=r-t*.388;
    float circle=sin(114.*dist)*saturate(1.-abs(dist)*16.)*saturate(1.-t);
    wave=delta/max(r,.001)*circle*.097*Rain*pond;
}
float3 bump=float3(wave.x,wave.y,0.);
)WET");
            if (Tangent)
                Code+=TEXT("WetNormal=normalize(lerp(Relief.xyz,float3(0,0,1),.83*pond)+mul(bump,transpose(Parameters.TangentToWorld)));\n");
            else
                Code+=TEXT("WetNormal=normalize(lerp(Relief.xyz,n,.83*pond)+bump);\n");
            Code+=TEXT("tint*=lerp(float3(1,1,1),float3(.443,.504,.566),soak); WetRoughness=lerp(lerp(matte,min(matte,.354),soak),.105,pond);\n");
        }
        else if (Finish==Soil)
            Code+=TEXT("tint*=1.-.367*soak; WetRoughness=lerp(matte,min(matte,.503),soak);\n");
        else if (Finish==Auto)
            Code+=TEXT("tint*=1.-.18*soak; WetRoughness=lerp(matte,min(matte,.11),soak);\n");
        else
            Code+=TEXT("tint*=lerp(float3(1,1,1),float3(.56,.61,.66),soak); WetRoughness=lerp(matte,min(matte,.287),soak);\n");
        Code+=TEXT("return tint;");
        return Code;
    }

    static int32 Run()
    {
        auto* Sky=Asset<UMaterialParameterCollection>(Library+TEXT("MPC_YamateSky"));
        if (!Sky) return 2;
        bool bNew=false;
        for (const FName Id : {FName("SurfaceWet"),FName("AvatarWet"),FName("Rain"),FName("Daylight"),FName("LampPower"),FName("WorldHour")})
        {
            if (Sky->GetScalarParameterByName(Id)) continue;
            auto& Entry=Sky->ScalarParameters.AddDefaulted_GetRef();
            Entry.Id=FGuid(0x59616d61,0x7465436c,0x6f756473,FCrc::StrCrc32(*Id.ToString()));
            Entry.ParameterName=Id;
            Entry.DefaultValue=Id==TEXT("Daylight")?1.f:Id==TEXT("WorldHour")?14.6f:0.f;
            bNew=true;
        }
        if ((bNew && !Store(Sky)) || !Rain(Sky) || !TimeGate(Sky)) return 3;
        int32 Count=0;
        auto Coat=[&](const TCHAR* Name,EFinish Finish)
        {
            const FString Path=(FString(Name).StartsWith(TEXT("M_Bluff_"))?FString(TEXT("/Game/Anzu/Architecture/")):Library)+Name;
            if (!FPackageName::DoesPackageExist(Path)) return true;
            auto* M=LoadObject<UMaterial>(nullptr,*(Path+TEXT(".")+Name));
            if (!M || !M->GetExpressionInputForProperty(MP_BaseColor)->Expression) return true;
            FGraph Graph(M,Sky,TEXT("Yamate | rain film"));
            auto* Fx=Graph.Layer;
            const FString Hlsl=Film(Finish,M->bTangentSpaceNormal);
            ++Count;
            if (Graph.bPresent && !Graph.Relink(Finish>=Fabric?TEXT("AvatarWet"):TEXT("SurfaceWet")) && Fx->Code==Hlsl) return true;
            if (!Graph.bPresent)
            {
                Graph.Inherit(TEXT("Pigment"),MP_BaseColor);
                Graph.Inherit(TEXT("Grain"),MP_Roughness);
                Graph.Inherit(TEXT("Relief"),MP_Normal);
                Graph.Scalar(Finish>=Fabric?TEXT("AvatarWet"):TEXT("SurfaceWet"));
                Fx->Inputs.Last().InputName=TEXT("Wetness");
                if (Finish>=Fabric)
                    Graph.From(TEXT("Fibres"),Node<UMaterialExpressionTextureCoordinate>(M,-816,Graph.Y));
                if (Finish==Street || Finish==Stone)
                {
                    Graph.Scalar(TEXT("Rain"));
                    Graph.From(TEXT("Seconds"),Node<UMaterialExpressionTime>(M,-808,Graph.Y));
                }
                Graph.AddOutput(TEXT("WetRoughness"),CMOT_Float1);
                Graph.AddOutput(TEXT("WetNormal"),CMOT_Float3);
                Fx->RebuildOutputs();
                M->GetExpressionInputForProperty(MP_BaseColor)->Connect(0,Fx);
                M->GetExpressionInputForProperty(MP_Roughness)->Connect(1,Fx);
                M->GetExpressionInputForProperty(MP_Normal)->Connect(2,Fx);
            }
            Fx->Code=Hlsl;
            UE_LOG(LogTemp,Display,TEXT("Yamate rain surface %s"),Name);
            return Store(M);
        };
        for (auto* Id:{TEXT("M_YamateAsphalt"),TEXT("M_YamateLinePaint"),TEXT("M_YamatePavers"),TEXT("M_YamatePromenade"),
                  TEXT("M_Bluff_Pavers"),TEXT("M_Bluff_Granite"),TEXT("M_SquareStone"),TEXT("M_WetLimestone"),TEXT("M_PoolLining"),
                  TEXT("M_YamateCutStone"),TEXT("M_YamateSillStone"),TEXT("M_Bluff_Drain"),TEXT("M_Bluff_Sandstone")})
            if (!Coat(Id,Street)) return 4;
        for (auto* Id:{TEXT("M_Bluff_Humus"),TEXT("M_Bluff_Garden"),TEXT("M_YamateGravel"),TEXT("M_YamateVerge"),TEXT("M_TreeLawn"),
                  TEXT("M_Bluff_PeaStone"),TEXT("M_MeadowTrail"),TEXT("M_YamateLeaf"),TEXT("M_YamateBole")})
            if (!Coat(Id,Soil)) return 4;
        for (auto* Id:{TEXT("M_YamateDeck"),TEXT("M_YamateIronwork"),TEXT("M_YamateJoinery"),TEXT("M_YamateGardenCedar"),
                  TEXT("M_YamateBrickBond"),TEXT("M_Bluff_Timber"),TEXT("M_Bluff_Plaster"),TEXT("M_Bluff_Roof"),
                  TEXT("M_Bluff_Anodized"),TEXT("M_YamateBlueTile"),TEXT("M_YamateFlashing"),TEXT("M_YamateShutteredConcrete")})
            if (!Coat(Id,Wood)) return 4;
        // Office garments are instances of the twill, poplin and nylon
        // parents below. Only masters own a material graph.
        for (auto* Id:{TEXT("M_Solid_a_Jersey"),TEXT("M_Solid_a_Poplin"),TEXT("M_Solid_a_Twill"),TEXT("M_Solid_V_Satin"),
                  TEXT("M_Solid_V_Poplin"),TEXT("M_Solid_V_Twill"),TEXT("M_Solid_V_Jersey"),TEXT("M_Solid_V_Satin_Oxide"),
                  TEXT("M_Nylon_a_Jersey_12"),TEXT("M_Nylon_a_Jersey_25")})
            if (!Coat(Id,Fabric)) return 5;
        if (!Coat(TEXT("M_AnriHair"),Hair) || !Coat(TEXT("M_Bluff_Clearcoat"),Auto) ||
            !Coat(TEXT("M_Cut_a_460_Character"),Hair) || !Coat(TEXT("M_Solid_a_Character"),Skin)) return 6;
        UE_LOG(LogTemp,Display,TEXT("Yamate water response ready, masters=%d"),Count);
        return Count>=32?0:7;
    }
}
