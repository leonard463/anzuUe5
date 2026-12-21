#include "AnzuHome.h"
#include "AnzuDistrict.h"
#include "AnzuRig.h"
#include "Components/PointLightComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace AnzuHome
{
    static FVector Rooms(double X,double Depth,double H)
    {
        return FVector(-7086.25+112.*X,-30900.-112.*Depth,-645.+100.*H);
    }

    static UProceduralMeshComponent* Surface(AAnzuDistrict& Map,const TCHAR* Path,FVector Origin,int32 Order)
    {
        auto* Part=NewObject<UProceduralMeshComponent>(&Map);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetGenerateOverlapEvents(false);
        Part->SetCanEverAffectNavigation(false);
        Part->SetCastShadow(false);
        Part->SetVisibleInRayTracing(false);
        Part->SetTranslucentSortPriority(Order);
        Part->SetWorldLocation(Origin);
        Part->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,Path));
        Part->RegisterComponent();
        return Part;
    }
}

struct FAnzuTub
{
    static constexpr int32 NX=89,NY=51;
    static constexpr float Cell=3.15f;
    const FVector Origin=AnzuHome::Rooms(-8.13,1.15,5.06);
    TWeakObjectPtr<UProceduralMeshComponent> Pool,Beads;
    TArray<FVector> Grid,Normals;
    TArray<FProcMeshTangent> Tangents;
    TArray<FVector2D> UV;
    TArray<float> Depth,Speed;
    TArray<int32> Active;
    TArray<uint8> Inside;
    FVector Contact=FVector::ZeroVector;
    bool bLastContact=false,bLastBath=false;
    float SprayAge=0.f,Flush=0.f;
    TArray<FVector> StreamPoints;
    TArray<FVector2D> StreamUV;
    float Carry=0.f,Motion=0.f,Displaced=0.f,DrainTime=0.f,Pending=0.f;
    struct FDrop
    {
        FVector P,V;
        double End,Radius;
    };
    TArray<FDrop> Drops;
    FRandomStream Random{79821};

    static double Profile(double X,double Y)
    {
        return FMath::Pow(FMath::Abs(X)/126.5,2.8)+FMath::Pow(FMath::Abs(Y)/70.7,2.8);
    }
    void Build(AAnzuDistrict& Map);
    void Disturb(FVector At,float Strength);
    void Flow(float Dt,float Level);
    void Drip(float Dt,FVector Feet,FVector Velocity,FVector Right,FAnzuRig& Rig,bool bShower,bool bInWater);
};

void FAnzuHome::Prepare(AAnzuDistrict& Map)
{
    Opal=UMaterialInstanceDynamic::Create(Map.MaterialAt(81),&Map);
    Amber=UMaterialInstanceDynamic::Create(Map.MaterialAt(125),&Map);
    WallSilk=UMaterialInstanceDynamic::Create(Map.MaterialAt(81),&Map);
    WallSilk->SetVectorParameterValue(TEXT("Tint"),FLinearColor(1.f,.794f,.554f));
    Tub=MakeShared<FAnzuTub>();
    Tub->Build(Map);
    // The pair on each face of the panelled dining partition shares the
    // shade centres with dining_wall() in YamateJoinery.
    for (double X:{-8.05,-3.57})
    for (double Sign:{-1.,1.})
    {
        auto* Light=NewObject<UPointLightComponent>(&Map);
        Light->SetMobility(EComponentMobility::Movable);
        Light->SetWorldLocation(AnzuHome::Rooms(X,6.2+Sign*.346,1.905));
        Light->SetLightColor(FLinearColor(1.f,.722f,.435f));
        Light->SetIntensityUnits(ELightUnits::Lumens);
        Light->SetIntensity(0.f);
        Light->SetAttenuationRadius(287.f);
        Light->SetSourceRadius(10.f);
        Light->SetCastShadows(true);
        Light->SetCastRaytracedShadows(ECastRayTracedShadow::Disabled);
        Light->SetVolumetricScatteringIntensity(.08f);
        Light->SetMaxDrawDistance(1370.f);
        Light->SetMaxDistanceFadeRange(290.f);
        Light->RegisterComponent();
        WallLights.Add(Light);
    }
    // Room-space pane centres measured on both faces of each paired sheet
    // in BGShell and BG008. The shower screen is not an exterior aperture.
    auto Pane=[this,&Map](double X,double Z,double H,double Width=1.54,double Height=1.94)
    {
        const FVector In=X==-15.?FVector::ForwardVector:X==11.?-FVector::ForwardVector:
            Z==0.?-FVector::RightVector:FVector::RightVector;
        auto* Sky=NewObject<URectLightComponent>(&Map);
        Sky->SetMobility(EComponentMobility::Movable);
        Sky->SetWorldLocationAndRotation(AnzuHome::Rooms(X,Z,H)+In*20.,(In-FVector(0,0,.21)).Rotation());
        Sky->SetSourceWidth(float(Width*95.));
        Sky->SetSourceHeight(float(Height*86.));
        Sky->SetIntensityUnits(ELightUnits::Lumens);
        Sky->SetIntensity(0.f);
        Sky->SetAttenuationRadius(float(265.+92.*Height));
        Sky->SetCastShadows(false);
        Sky->SetSpecularScale(.16f);
        Sky->SetVolumetricScatteringIntensity(.025f);
        Sky->SetMaxDrawDistance(1550.f);
        Sky->SetMaxDistanceFadeRange(375.f);
        Sky->RegisterComponent();
        Windows.Add(Sky);
    };
    for (double X:{-13.48,-11.2,-9.1,-6.95,-4.81,6.66,9.28}) Pane(X,0.,1.83);
    for (double X:{-8.96,-4.03,-1.65,1.65,6.66,9.28}) Pane(X,0.,6.15);
    Pane(-14.045,0.,5.865,1.05,1.03);
    for (double X:{-13.31,-11.31,-8.51,-6.29,-4.12,-1.23,1.34,3.49,5.86}) Pane(X,14.,1.83);
    for (double X:{-8.51,-6.29,-4.12,-1.23,1.34,3.49}) Pane(X,14.,6.15);
    Pane(-11.76,14.,6.43,.66,.69);
    Pane(-10.505,14.,6.18,1.224,1.867);
    for (double Z:{1.69,4.18,8.14,12.49}) Pane(-15.,Z,1.83);
    for (double Z:{7.35,10.25,12.615}) Pane(-15.,Z,6.15);
    for (double Z:{1.03,8.86,11.94}) Pane(11.,Z,1.83);
    for (double Z:{1.03,10.32,12.58}) Pane(11.,Z,6.15);
}

void FAnzuHome::Shade(AAnzuDistrict& Map,UStaticMeshComponent& Model,int32 Id)
{
    if (Id<104 || Id>121) { return; }
    for (int32 Slot=0;Slot<Model.GetNumMaterials();++Slot)
    {
        auto* M=Model.GetMaterial(Slot);
        if (M==Map.MaterialAt(81)) { Model.SetMaterial(Slot,Opal.Get()); }
        if (M!=Map.MaterialAt(125)) { continue; }
        if (Id==120) { Model.SetMaterial(Slot,WallSilk.Get()); }
        else if (Id==106 || Id==107) { Model.SetMaterial(Slot,Amber.Get()); }
    }
}

void FAnzuHome::Track(UPointLightComponent* Lamp)
{
    Lamps.Add({Lamp,Lamp->Intensity});
}

void FAnzuHome::Illuminate(float Dusk,float Sun,float Overcast,float Sunset,const FVector& SunDirection)
{
    Opal->SetScalarParameterValue(TEXT("Fill"),4.f+64.f*Dusk);
    Amber->SetScalarParameterValue(TEXT("Fill"),1.f+24.f*Dusk);
    WallSilk->SetScalarParameterValue(TEXT("Fill"),.03f+39.f*Dusk);
    for (const auto& Fixture:Lamps)
    {
        if (auto* Light=Fixture.Light.Get()) { Light->SetIntensity(Fixture.Reference*(1.f+.76f*Dusk)); }
    }
    for (const auto& Ref:WallLights)
    {
        if (auto* Light=Ref.Get())
        {
            Light->SetVisibility(Dusk>.005f);
            Light->SetIntensity(480.f*Dusk);
        }
    }
    for (const auto& Ref:Windows)
    {
        auto* Light=Ref.Get();
        if (!Light) { continue; }
        const float Direct=FMath::Max(0.f,float(FVector::DotProduct(Light->GetForwardVector(),SunDirection)));
        const float Area=Light->SourceWidth*Light->SourceHeight/24400.f;
        const float Transmitted=Sun*((1.f-.43f*Overcast)*(2250.f+1450.f*Direct));
        const float Power=Area*(Transmitted+Dusk*(1.f-.5f*Overcast)*26.f);
        const FLinearColor Day=FMath::Lerp(FLinearColor(.79f,.884f,1.f),FLinearColor(1.f,.682f,.431f),Sunset*Direct);
        Light->SetLightColor(FMath::Lerp(Day,FLinearColor(.44f,.62f,1.f),Dusk));
        Light->SetIntensity(Power);
        Light->SetVisibility(Power>.4f);
    }
}


void FAnzuTub::Build(AAnzuDistrict& Map)
{
    Pool=AnzuHome::Surface(Map,TEXT("/Game/Anzu/Materials/M_AnzuBathWater.M_AnzuBathWater"),Origin,1);
    TArray<int32> Faces;
    Depth.SetNumZeroed(NX*NY);
    Speed.SetNumZeroed(NX*NY);
    for (int32 J=0;J<NY;++J)
    for (int32 I=0;I<NX;++I)
    {
        const double X=Cell*(I-NX/2),Y=Cell*(J-NY/2);
        const double D=Profile(X,Y);
        Grid.Emplace(X,Y,0.);
        UV.Emplace(X,Y);
        Normals.Add(FVector::UpVector);
        Tangents.Emplace(1.,0.,0.);
        Inside.Add(D<1.);
        const int32 K=J*NX+I;
        if (Inside[K]) { Active.Add(K); }
        // Overlap the inner wall slightly so even a trough meets porcelain.
        if (I>0 && J>0 && Profile(X-Cell*.5,Y-Cell*.5)<1.142)
        {
            Faces.Append({K-NX-1,K-1,K-NX,K-NX,K-1,K});
        }
    }
    Pool->CreateMeshSection(0,Grid,Faces,Normals,UV,{},Tangents,false);
    Pool->SetBoundsScale(1.06f);
    auto* Mist=AnzuHome::Surface(Map,TEXT("/Game/Anzu/Materials/M_AnzuBathMist.M_AnzuBathMist"),Origin,2);
    TArray<FVector> Points,Up;
    TArray<FVector2D> Coords;
    TArray<FProcMeshTangent> Axes;
    Faces.Reset();
    auto Sheet=[&](FVector C,FVector U,FVector V)
    {
        const int32 K=Points.Num();
        Points.Append({C-U-V,C+U-V,C+U+V,C-U+V});
        Faces.Append({K,K+2,K+1,K,K+3,K+2});
        Coords.Append({FVector2D(0,0),FVector2D(1,0),FVector2D(1,1),FVector2D(0,1)});
        for (int32 I=0;I<4;++I)
        {
            Up.Add(FVector::CrossProduct(U,V).GetSafeNormal());
            Axes.Emplace(U.GetSafeNormal(),false);
        }
    };
    for (double Side:{-1.,0.,1.})
    {
        Sheet(FVector(0,Side*31.,34.),FVector(130.,9.*Side,0),FVector(2.,5.*Side,36.));
        Sheet(FVector(54.*Side,0,34.),FVector(-11.*Side,73.,0),FVector(7.*Side,0.,36.));
    }
    for (double Z:{6.,17.,29.,42.})
    {
        Sheet(FVector(0,0,Z),FVector(130.,0.,3.),FVector(0.,73.,-3.));
    }
    Mist->CreateMeshSection(0,Points,Faces,Up,Coords,{},Axes,false);
    Beads=AnzuHome::Surface(Map,TEXT("/Game/Anzu/Materials/M_AnzuClothDrop.M_AnzuClothDrop"),Origin,3);
}

void FAnzuTub::Disturb(FVector At,float Strength)
{
    // A zero-mean impulse depresses the contact patch and pushes up its rim.
    for (int32 K:Active)
    {
        const float Q=float(FVector::DistSquared2D(At,Grid[K]))/135.f;
        if (Q<8.f) { Speed[K]+=Strength*(Q-1.f)*FMath::Exp(-Q); }
    }
    Motion=3.8f;
}

void FAnzuTub::Flow(float Dt,float Level)
{
    if (Motion<=0.f && FMath::Abs(Displaced-Level)<.001f) { return; }
    constexpr float Step=1.f/60.f;
    Carry+=FMath::Min(Dt,.1f);
    if (Carry<Step) { return; }
    // Five-point wave equation in centimetres. No flux through curved walls.
    while (Carry>=Step)
    {
        Carry-=Step;
        Displaced=FMath::Lerp(Displaced,Level,.068f);
        for (int32 K:Active)
        {
            const float H=Depth[K];
            auto Delta=[&](int32 L) { return Inside[L]?Depth[L]-H:0.f; };
            const float Lap=Delta(K-1)+Delta(K+1)+Delta(K-NX)+Delta(K+NX);
            Speed[K]=.968f*(Speed[K]+.279f*Lap-.0015f*H);
        }
        for (int32 K:Active)
        {
            Depth[K]=FMath::Clamp(Depth[K]+Speed[K],-1.18f,1.18f);
        }
        Motion-=Step;
    }
    const bool bSettled=Motion<=0.f && FMath::Abs(Displaced-Level)<.001f;
    for (int32 K=0;K<Grid.Num();++K)
    {
        if (bSettled) { Depth[K]=Speed[K]=0.f; }
        Grid[K].Z=Depth[K]+Displaced;
        if (!Inside[K]) { continue; }
        const double DX=(Depth[K+1]-Depth[K-1])/(2.f*Cell);
        const double DY=(Depth[K+NX]-Depth[K-NX])/(2.f*Cell);
        Normals[K]=FVector(-DX,-DY,1.).GetSafeNormal();
        Tangents[K]=FProcMeshTangent(FVector(1.,0.,DX).GetSafeNormal(),false);
    }
    Pool->UpdateMeshSection(0,Grid,Normals,UV,{},Tangents);
}

float FAnzuHome::WaterDepthAt(const FVector& Contact) const
{
    if (!Tub || !Tub->Pool.IsValid()) return 0.f;
    const FVector Local=Contact-Tub->Origin;
    if (Local.Z<=-64. || Local.Z>=Tub->Displaced || FAnzuTub::Profile(Local.X,Local.Y)>=1.) return 0.f;
    return Tub->Displaced-float(Local.Z);
}

void FAnzuHome::Water(float Dt,FVector Feet,FVector Velocity,FVector CameraRight,bool bBath,bool bShower,FAnzuRig& Rig,float& Fabric)
{
    auto& T=*Tub;
    if (!T.Pool.IsValid() || Dt<=0.f) { return; }
    FVector Local=Feet-T.Origin;
    if (!bShower && T.Flush<=0.f && !bBath && !T.bLastBath && !T.bLastContact && T.DrainTime<=0.f && T.Motion<=0.f &&
        T.Drops.IsEmpty() && Local.SizeSquared()>FMath::Square(535.)) { return; }
    const bool bTouch=bBath || (Local.Z<.25 && Local.Z> -64. && T.Profile(Local.X,Local.Y)<1.);
    if (bBath) { Local=FVector(46.,0.,-54.); }
    if (T.bLastContact && (!bTouch || bBath!=T.bLastBath)) { T.Disturb(T.Contact,1.85f); }
    if (bTouch)
    {
        if (!T.bLastContact || bBath!=T.bLastBath) { T.Disturb(Local,3.4f); }
        else if (FVector::DistSquared2D(Local,T.Contact)>36.) { T.Disturb(Local,.72f); }
        if (!T.bLastContact || bBath!=T.bLastBath || FVector::DistSquared2D(Local,T.Contact)>36.) { T.Contact=Local; }
        const float Wet=bBath?1.f:FMath::Clamp(float(-Local.Z/60.),0.f,.86f);
        Fabric=FMath::Max(Fabric,Wet);
        T.DrainTime=FMath::Max(T.DrainTime,11.f*Wet);
    }
    T.Flow(Dt,bBath?1.14f:bTouch?.36f:0.f);
    T.bLastContact=bTouch;
    T.bLastBath=bBath;
    if (bShower) { Fabric=1.f; T.DrainTime=11.f; }
    if (bTouch && T.DrainTime>0.f && !bShower && T.Drops.IsEmpty() && T.Flush<=0.f) { return; }
    if (bShower || T.Flush>0.f || T.DrainTime>0.f || !T.Drops.IsEmpty())
    {
        T.Drip(FMath::Min(Dt,.1f),Feet,Velocity,CameraRight,Rig,bShower,bTouch);
    }
}


void FAnzuTub::Drip(float Dt,FVector Feet,FVector Velocity,FVector Right,FAnzuRig& Rig,bool bShower,bool bInWater)
{
    if (!Beads.IsValid()) { return; }
    if (bInWater)
    {
        Drops.Reset();
        Pending=0.f;
        Flush=SprayAge=0.f;
        Beads->SetVisibility(false);
        return;
    }
    if (!bShower)
    {
        DrainTime=FMath::Max(0.f,DrainTime-Dt);
        const float Wet=DrainTime/11.f;
        Pending+=Dt*Wet*(3.f+19.f*Wet);
        while (Pending>=1.f)
        {
            Pending-=1.f;
            const int32 Cuff=Random.FRand()<.35f?(Random.FRand()<.5f?216:237):0;
            const FVector P=Rig.WaterBead(Random.FRand()*2.f*UE_PI,Cuff);
            FHitResult Hit;
            const auto* World=Beads->GetWorld();
            const bool bGround=World->LineTraceSingleByObjectType(Hit,P,P-FVector(0,0,225.),
                FCollisionObjectQueryParams(ECC_WorldStatic));
            const double Floor=bGround?Hit.ImpactPoint.Z:Feet.Z;
            if (P.Z<Floor+3.) { continue; }
            const FVector V=Velocity*.47+FVector(Random.FRandRange(-11.f,11.f),Random.FRandRange(-11.f,11.f),-19.);
            Drops.Add({P,V,Floor,Random.FRandRange(.19f,.37f)});
        }
    }
    constexpr int32 Capacity=224;
    const bool bMake=StreamPoints.IsEmpty();
    if (bMake) { StreamPoints.SetNumZeroed(4*Capacity); }
    int32 Count=0;
    const auto Streak=[&](FVector P,FVector Span,double Width)
    {
        if (Count>=Capacity) { return; }
        const FVector O=P-Origin;
        const FVector Side=Right*Width;
        const int32 K=4*Count++;
        StreamPoints[K]=O-Side;
        StreamPoints[K+1]=O+Side;
        StreamPoints[K+2]=O+Span+Side*.77;
        StreamPoints[K+3]=O+Span-Side*.77;
    };
    for (int32 I=Drops.Num()-1;I>=0;--I)
    {
        auto& D=Drops[I];
        D.V.Z-=980.*Dt;
        D.P+=D.V*Dt;
        if (D.P.Z<=D.End)
        {
            Drops.RemoveAtSwap(I,1,EAllowShrinking::No);
            continue;
        }
        Streak(D.P,-D.V*.007+FVector(0.,0.,.44),D.Radius);
    }

    if (bShower || Flush>0.f)
    {
        const FVector Nozzle=AnzuHome::Rooms(-5.838,1.776,6.321);
        const FVector Head=Rig.JointWorld(128).GetLocation()+FVector(0,0,10.);
        const FVector Shoulder=Rig.JointWorld(127).GetLocation();
        const double Floor=AnzuHome::Rooms(-5.838,1.776,4.346).Z;
        SprayAge+=Dt;
        Flush=bShower?.52f:FMath::Max(0.f,Flush-Dt);
        // Each perforation carries successive segments of a ballistic jet.
        // The last segments fall away after the tap closes.
        for (int32 Jet=0;Jet<43;++Jet)
        {
            const double A=2.39996323*Jet;
            const double R=FMath::Sqrt((Jet+.52)/43.);
            const FVector Axis(FMath::Cos(A),FMath::Sin(A),0.);
            const FVector Start=Nozzle+Axis*(R*14.8);
            const double Spread=R*(43.+4.*FMath::Sin(7.*SprayAge+A));
            auto Position=[&](double T)
            {
                return Start+Axis*(T*Spread)-FVector(0,0,233.*T+490.*T*T);
            };
            const double ImpactR=FVector::Dist2D(Position(.146),Head);
            const double ShoulderR=FVector::Dist2D(Position(.223),Shoulder);
            const double Stop=ImpactR<18.?Head.Z+FMath::Sqrt(324.-ImpactR*ImpactR):
                ShoulderR<22.?Shoulder.Z-2.:Floor;
            for (int32 N=0;N<4;++N)
            {
                const double T=FMath::Fmod(SprayAge+.173*Jet+N*.114,.456);
                if (T>SprayAge || (!bShower && T<.52-Flush)) { continue; }
                const FVector P=Position(T);
                if (P.Z<Stop) { continue; }
                const double Length=FMath::Min(P.Z-Stop,T<.15?23.:9.);
                Streak(P-FVector(0,0,Length),FVector(0,0,Length),.145+.071*R);
            }
            if (Stop==Floor && SprayAge>.455 && Flush>.06 && Jet%2==0)
            {
                const double S=FMath::Fmod(SprayAge*6.5+Jet*.177,1.);
                FVector Bounce=Position(.45)+Axis*S*6.;
                Bounce.Z=Floor+.34+11.*S*(1.-S);
                Streak(Bounce,FVector(0,0,.86),.18);
            }
        }
        if (Flush<=0.f) { SprayAge=0.f; }
    }
    Beads->SetVisibility(Count>0);
    for (int32 K=4*Count;K<StreamPoints.Num();++K) { StreamPoints[K]=FVector::ZeroVector; }
    if (bMake)
    {
        TArray<int32> Tris;
        for (int32 K=0;K<StreamPoints.Num();K+=4)
        {
            Tris.Append({K,K+1,K+2,K,K+2,K+3});
            StreamUV.Append({FVector2D(0,0),FVector2D(1,0),FVector2D(1,1),FVector2D(0,1)});
        }
        Beads->CreateMeshSection(0,StreamPoints,Tris,{},StreamUV,{}, {},false);
    }
    else { Beads->UpdateMeshSection(0,StreamPoints,{},StreamUV,{},{}); }
}

