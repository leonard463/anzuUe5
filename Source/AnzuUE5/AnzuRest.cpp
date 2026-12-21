#include "AnzuRest.h"
#include "AnzuDistrict.h"
#include "AnzuRig.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SceneComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/World.h"

namespace AnzuRooms
{
    FVector World(double X,double H,double Z) { return FVector(Z,X,H)*100.; }
    FVector At(double X,double H,double Z) { return World(-309.-Z*1.12,H-6.45,X*1.12-70.8625); }
    FVector Garden(double X,double H,double Z) { return World(-343.8-X,H-6.45,31.6-Z-70.8625); }
    float Step(float T,float A,float B) { return FMath::SmoothStep(A,B,T); }

    void ChairCollision(USceneComponent* Seat,bool bSolid)
    {
        if (auto* Shape=Cast<UPrimitiveComponent>(Seat))
            Shape->SetCollisionEnabled(bSolid?ECollisionEnabled::QueryAndPhysics:ECollisionEnabled::NoCollision);
        for (USceneComponent* Part:Seat->GetAttachChildren())
        {
            if (auto* Shape=Cast<UPrimitiveComponent>(Part); Shape && !Shape->IsVisible())
            {
                Shape->SetCollisionEnabled(bSolid?ECollisionEnabled::QueryAndPhysics:ECollisionEnabled::NoCollision);
            }
        }
    }
}

void FAnzuRest::Initialize(AAnzuDistrict* District,USceneComponent* Body,bool bSeaside)
{
    Map=District;
    Figure=Body;
    bCape=bSeaside;
    Toy=District->Furnishing(TEXT("Toy"));
    Pages=District->Furnishing(TEXT("Book"));
    Lid=District->Furnishing(TEXT("BGLid"));
    if (Lid.IsValid()) { LidHome=Lid->GetComponentTransform(); }
}

void FAnzuRest::Save(const TSharedPtr<FJsonObject>& Object) const
{
    Object->SetBoolField(TEXT("towerOpen"),Map->TowerOpen());
}

void FAnzuRest::Load(const TSharedPtr<FJsonObject>& Object)
{
    if (Active()) { Finish(); }
    bool bOpened=false;
    Object->TryGetBoolField(TEXT("towerOpen"),bOpened);
    Map->SetTowerOpen(bOpened);
}

FAnzuRest::FSpot FAnzuRest::FindSpot(FName Key,FVector P) const
{
    using namespace AnzuRooms;
    const FVector Forward=FVector::ForwardVector,Right=FVector::RightVector;
    const bool bUse=Key==TEXT("F"),bLie=Key==TEXT("Y"),bSpace=Key==TEXT("Space") || Key==TEXT("SpaceBar");
    auto Gap=[P](FVector Target){ return FVector::Dist2D(P,Target); };
    auto SeatPoint=[](FVector Target,FVector Facing,bool bLay)
    {
        return FSpot{bLay?FName(TEXT("lie")):FName(TEXT("sit")),Target,Facing,NAME_None,false,bLay?TEXT("躺下"):TEXT("坐下")};
    };
    if (Key==TEXT("P")) { return {TEXT("push"),P,Forward,NAME_None,false,TEXT("俯卧撑")}; }
    if (!bUse)
    {
        const FVector Center=bCape?World(0,6.48,160):World(-33.08,0,0);
        const double Radius=bCape?256.:3457.;
        const bool bDeck=bCape?(P.Z>1900 && !(P.Y>155 && FMath::Abs(P.X-16000)<93)):FMath::Abs(P.Z)<25;
        if (bDeck && FMath::Abs(Gap(Center)-Radius)<92)
        {
            const FVector Radial=(P-Center).GetSafeNormal2D();
            return {TEXT("sit"),Center+Radial*Radius+FVector(0,0,bCape?1449.:110.9),-Radial,NAME_None,true,TEXT("坐上栏杆")};
        }
    }
    if (bSpace) { return {}; }
    if (bCape)
    {
        if (bUse && Gap(World(0,0,30))<215) { return {TEXT("doll"),P,Forward,NAME_None,false,TEXT("放上娃娃")}; }
        return {};
    }
    FSpot Outside;
    double Rank=151.;
    for (const FTransform& Frame:Map->ParkSeats)
    {
        const FVector C=Frame.GetLocation();
        const FVector Out=Frame.GetUnitAxis(EAxis::X),Along=Frame.GetUnitAxis(EAxis::Y);
        const FVector Offset=P-C;
        if (FMath::Abs(Offset.Z+44.)>68. || Offset.Dot(Out)<-62.) { continue; }
        const double U=FMath::Clamp(Offset.Dot(Along),-58.,58.);
        const double D=Gap(C+U*Along);
        if (D>=Rank) { continue; }
        Rank=D;
        Outside=SeatPoint(C+(bLie?0.:U)*Along,Out,bLie);
        Outside.LongSeat=true;
        Outside.Lip=33.f;
        Outside.Detour=139.-(bLie?0.:FMath::Abs(U));
    }
    if (Rank<151.) { return Outside; }
    for (int32 I=0;I<=8;I+=2)
    {
        const double A=(-6.79+I*4.15)/31.;
        const FVector B=World(-33.08+31.*FMath::Cos(A),.446,31.*FMath::Sin(A));
        const FVector Face=(P-B).GetSafeNormal2D();
        if (Gap(B)<176. && FMath::Abs(P.Z)<54.) { return SeatPoint(B+Face*70.,Face,bLie); }
    }
    if (P.Y< -29700.)
    {
        // Resolve the closest cushion on this side of the room boundary. Positions below
        // are measured in Rooms space, where depth grows towards the rear garden.
        const double X=(P.X+7086.25)/112.,Z=(-30900.-P.Y)/112.;
        FSpot Best;
        double Score=137.;
        auto Cushion=[&](FVector C,FVector Face,double HalfRun,FName ChairId=NAME_None)
        {
            const FVector Along=FVector::CrossProduct(FVector::UpVector,Face);
            const double Run=HalfRun>70. ? HalfRun-9. : HalfRun;
            const double U=FMath::Clamp((P-C).Dot(Along),-Run,Run);
            const double Dist=Gap(C+U*Along);
            if (Dist>=Score || (P-C).Dot(Face)<(ChairId.IsNone()?-95.:-132.)) return;
            Score=Dist;
            const bool Small=HalfRun<70.;
            Best=SeatPoint(C+(bLie?0.:U)*Along,Face,bLie);
            Best.Chair=ChairId;
            Best.Compact=Small && bLie;
            Best.LongSeat=!Small;
            Best.Lip=HalfRun>90. ? 36.f : (Small ? 28.f : 30.f);
            const double Arm=HalfRun>90. ? 142. : (Small ? HalfRun+31. : 93.);
            Best.Detour=Arm+24.-(bLie?0.:FMath::Abs(U));
            Best.Label=Small?TEXT("入座"):TEXT("坐下");
        };
        if (FMath::Abs(P.Z+213)<94)
        {
            auto Bedside=[&](FVector Center,FVector Head)
            {
                const FVector Out=FVector::CrossProduct(FVector::UpVector,Head);
                const double Along=(P-Center).Dot(Head),Across=(P-Center).Dot(Out);
                const double D=FVector2D(FMath::Max(0.,FMath::Abs(Along)-105.),FMath::Max(0.,FMath::Abs(Across)-82.)).Size();
                if (D>89. || D>=Score || Along>113.) return;
                Score=D;
                Best=SeatPoint(Center,Across>=0.?Out:-Out,true);
                Best.Pillow=Head;
                Best.Lip=87.f;
            };
            if (Z>8.51 && Z<13.9 && X> -2.9 && X<4.7)
            {
                Bedside(At(-.7,5.033,9.74),Right);
                Bedside(At(1.7,5.033,9.74),Right);
            }
            if (Z>8.51 && X>=-9.45 && X< -2.9) Bedside(FVector(-8034,-32122,-143),-Right);
            if (Z>8.51 && X< -9.45) Bedside(FVector(-8284,-32180,-141.5),Forward);
            if (Z>8.51 && X>4.7) Bedside(FVector(-6037,-32180,-141.5),Forward);
            const FVector Toilet=LidHome.GetLocation()+FVector(28.,0.,-1.3);
            if (Z>.103 && Z<3.078 && X> -14.898 && X< -12.462 && Gap(Toilet)<146.)
                return {TEXT("wc"),Toilet,Forward,NAME_None,false,TEXT("开盖坐下")};
            // Stay on the open side of the glass divider, also when approaching from the mat.
            if (bUse && X> -6.45 && X< -5.19 && Z>.59 && Z<3.16)
                return {TEXT("shower"),At(-5.838,4.346,1.776),-Right,NAME_None,false,TEXT("淋浴")};
            // Tub rim X [-9.393,-6.867], Z [.392,1.908]. Water at 5.060 m.
            if (X> -10.42 && X< -6.61 && Z>.16 && Z<3.05 && Gap(At(-8.13,4.32,1.15))<213.)
                return {TEXT("bath"),At(-7.58,5.077,1.15),-Forward,NAME_None,false,TEXT("泡澡")};
            if (Z>8.51 && X< -9.45) Cushion(At(-13.527,4.847,13.21),Right,27.);
            if (Z>8.51 && X> -9.45 && X< -2.9) Cushion(At(-6.284,4.854,12.23),-Right,0.);
            if (Z<6.39 && X> -5 && X<6.)
            {
                Cushion(At(4.51,4.893,2.319),-Forward,0.);
                Cushion(At(-2.571,4.893,3.064),Forward,0.);
                const FVector Study=At(-.051,4.8625,3.064);
                if (X>-.65 && !bLie && Gap(Study)<157.)
                {
                    if (bUse && bReader)
                    {
                        FSpot S=SeatPoint(Study,-Forward,false);
                        S.Type=TEXT("study");
                        S.Chair=TEXT("Seat Study");
                        S.Label=TEXT("坐下学习");
                        S.Lip=23.f;
                        S.Detour=72.;
                        return S;
                    }
                    Cushion(Study,-Forward,0.,TEXT("Seat Study"));
                }
            }
        }
        if (FMath::Abs(P.Z+645)<94)
        {

            // Stand on the kitchen side of the counter. Never trigger across
            // the service wall or through the dining room doorway.
            if (bUse && !bReader && X> -14.04 && X< -12.22 && Z>2.13 && Z<4.84 &&
                Gap(At(-13.624,0.,3.47))<161.)
                return {TEXT("crepe"),At(-13.621,.022,3.47),-Forward,NAME_None,false,TEXT("制作可丽饼")};
            if (bUse && X>7.72 && X<10.32 && Z>.12 && Z<1.92)
                return {TEXT("mirror"),At(9.02,.033,1.021),Forward,NAME_None,false,TEXT("照镜子")};
            if (X> -9.72 && X< -1.8 && Z>6.3 && Z<14.)
            {
                for (int32 Row=0;Row<4;++Row)
                    for (int32 Side:{-1,1})
                        Cushion(At(-4.237-.989*Row,.597,10.01+Side*1.076),Right*Side,0.,
                            FName(*FString::Printf(TEXT("Seat %d %d"),Row,Side)));
                // Two independent end chairs replace the intersecting pair by the hearth.
                for (int Side:{-1,1}) Cushion(At(-8.212,.599,10.01+Side*.425),Forward,0.);
            }
            for (int Side:{-1,1})
            {
                if (X>6. && Z>8.16 && Z<14.) Cushion(At(8.43,.5125,10.725+Side*1.086),Right*Side,0.);
                if (X> -1.8 && Z>8.16 && Z<14.) Cushion(At(3.32,.539,10.91+Side*1.328),Right*Side,94.);
                if (X> -9.72 && X< -1.8 && Z>0 && Z<6.1) Cushion(At(-5.624,.539,3.107+Side*1.328),Right*Side,94.);
            }
            for (double D:{19.34,26.91,36.82,41.616}) Cushion(Garden(-15.99,.107,D),-Right,76.);
            const FTransform& Bench=Map->MeadowBench();
            Cushion(Bench.GetLocation(),Bench.GetUnitAxis(EAxis::X),73.);
        }
        return Best;
    }
    if (bUse)
    {
        if (FMath::Abs(P.Y+1680)<460 && P.X< -7083 && P.X> -8100)
        {
            return {TEXT("pray"),P,-Forward,NAME_None,false,TEXT("祈祷")};
        }
        if (Gap(World(-27.6,-.8,-33))<470)
        {
            return {TEXT("read"),P,Forward,NAME_None,false,TEXT("读绘本")};
        }
        if (P.X< -800 && P.X> -5000 && FMath::Abs(P.Y+1680)<1600)
        {
            return {TEXT("grass"),P,Forward,NAME_None,false,TEXT("坐下阅读")};
        }
        return {};
    }
    const FVector Pool=World(-16.8,-.866,4.4);
    const FVector N=(P-Pool).GetSafeNormal2D();
    if (FMath::Abs(Gap(Pool)-1179)<153 && N.Y<.3 && !(N.X<-.9 && FMath::Abs(P.Y+1680)<260))
    {
        return SeatPoint(Pool+N*1179.+FVector(0,0,74.35),-N,bLie);
    }
    FSpot Choir;
    double PewDistance=113.;
    for (int32 I=0;I<10;++I)
    {
        for (int32 Side:{-1,1})
        {
            FVector Pew=World(-16.8+Side*2.64,1.846,-60.39-I*1.36);
            Pew.Y+=FMath::Clamp(P.Y-Pew.Y,-108.,108.);
            const double D=Gap(Pew)+(P.X>Pew.X?29.:0.);
            if (D<PewDistance)
            {
                PewDistance=D;
                if (bLie) Pew.Y=Side*264.-1680.;
                Choir=SeatPoint(Pew,-Forward,bLie);
                Choir.LongSeat=true;
            }
        }
    }
    return Choir;
}

FString FAnzuRest::Hint(FVector Feet,const FString& KeyText) const
{
    if (bRising) { return {}; }
    if (Action==TEXT("shower")) return KeyText+TEXT("  关水离开");
    if (Action==TEXT("study")) return KeyText+TEXT("  放下笔起身");
    if (Action==TEXT("crepe")) return KeyText+(HomeAge>=10.65f?TEXT("  可丽饼已装盘，离开"):TEXT("  结束烹饪"));
    if (Active()) { return KeyText+TEXT("  结束互动"); }
    const auto Visit=FindSpot(TEXT("F"),Feet);
    if (Visit.Type==TEXT("study") || Visit.Type==TEXT("crepe")) return KeyText+TEXT("  ")+Visit.Label;
    const FSpot Near=FindSpot(TEXT("Y"),Feet);
    if (Near.Compact || Near.LongSeat)
        return KeyText+(Near.Compact?TEXT(" / B  坐下   Y  靠躺"):TEXT(" / B  坐下   Y  躺下"));
    if (!Visit.Type.IsNone()) { return KeyText+TEXT("  ")+Visit.Label; }
    const auto Spot=FindSpot(TEXT("B"),Feet);
    if (Spot.Type.IsNone()) { return {}; }
    if (Spot.bRail) { return TEXT("空格  坐上栏杆"); }
    return FindSpot(TEXT("Y"),Feet).Type==TEXT("lie")?TEXT("B  坐下   Y  躺下"):TEXT("B  坐下");
}

bool FAnzuRest::Use(FName Key,FVector Feet,float Heading)
{
    if (bRising) { return true; }
    if (Active())
    {
        if (Key==TEXT("P") && Action!=TEXT("push")) { Next=TEXT("P"); }
        if ((Key==TEXT("Y") && Action==TEXT("sit")) || (Key==TEXT("B") && Action==TEXT("lie"))) { Next=Key; }
        if (Key==TEXT("F") && Action==TEXT("sit") && Feet.X< -7083 && FMath::Abs(Feet.Y+1680)<460.) { Next=Key; }
        Leave();
        return true;
    }
    const FSpot Spot=FindSpot(Key,Feet);
    if (Spot.Type.IsNone()) { return false; }
    if (Spot.Type==TEXT("doll"))
    {
        DollAge=0;
        DollLife=10;
        bTopple=FMath::FRand()<.5f;
        DollTick(0,false);
        return true;
    }
    bCompact=Spot.Compact;
    bMattress=!Spot.Pillow.IsZero();
    bSeatMotion=!Spot.bRail && (Spot.Type==TEXT("sit") || Spot.Type==TEXT("study") || Spot.Type==TEXT("lie"));
    bAround=false;
    Lip=Spot.Lip;
    PathTime=ApproachTime=0;
    Action=Spot.Type;
    Age=Phase=ToyReach=HomeAge=0.f;
    NextToy=4.f;
    bWineChecked=false;
    EndDrink();

    ToyAge=-1;
    bPrayed=bRising=false;
    bRail=Spot.bRail;
    Start=Feet;
    Initial=FRotator(0,Heading,0).Quaternion();
    Duration=Action==TEXT("wc")?2.34f:Action==TEXT("lie")?1.72f:Action==TEXT("sit")?.89f:.92f;
    Place=Spot.Surface-FVector(0,0,Action==TEXT("lie") && !bCompact?72.:74.);
    Edge=Place;
    Seat=(-Spot.Face).Rotation().Quaternion();
    Bed=Seat*FQuat(FVector::UpVector,UE_HALF_PI);
    if (bMattress)
    {
        Bed=Spot.Pillow.Rotation().Quaternion();
        Place+=Spot.Pillow*19.;
        const bool bBetweenBeds=Spot.Surface.X> -7300. && Spot.Surface.X< -6800. &&
            Spot.Face.X*(-7030.-Spot.Surface.X)>0.;
        Edge+=Spot.Face*66.5-Spot.Pillow*(bBetweenBeds?38.:7.);
    }
    else if (bCompact) Bed=Seat;
    else if (Action==TEXT("lie") && Spot.LongSeat)
    {
        Edge+=Spot.Face*(Lip-22.);
        if (Lip>30.f) Place+=Spot.Face*3.5;
    }
    else if (Action==TEXT("lie"))
    {
        Edge+=Spot.Face*4.;
    }
    if (Working()) PrepareHome();
    if (Action==TEXT("study")) Duration=.89f;
    if (Action==TEXT("crepe"))
    {
        Place=Spot.Surface;
        Duration=FMath::Clamp(float(FVector::Dist2D(Start,Place)/176.),.48f,1.02f);
    }
    if (Action==TEXT("bath") || Action==TEXT("shower")) { Place=Spot.Surface; }
    if (Action==TEXT("mirror"))
    {
        Place=Spot.Surface;
        MirrorBlend=MirrorAngle=MirrorGoal=0.f;
        Duration=.72f;
    }
    if (!Spot.Chair.IsNone())
    {
        Edge+=Spot.Face*7.5;
        Chair=Map->Furnishing(Spot.Chair);
        if (Chair.IsValid())
        {
            ChairHome=Chair->GetComponentTransform();
            AnzuRooms::ChairCollision(Chair.Get(),false);
        }
    }
    if (bSeatMotion)
    {
        if (Action==TEXT("sit") || Action==TEXT("study") || bCompact) Edge+=Spot.Face*FMath::Max(0.f,Lip-23.f);
        SurfaceZ=Spot.Surface.Z;
        FloorZ=Start.Z-2.15;
        const float FloorGuess=bMattress?71.f:(!Spot.Chair.IsNone() || Spot.Compact?57.f:48.f);
        FVector Probe=Edge+Spot.Face*48.;
        Probe.Z=SurfaceZ+19.-FloorGuess;
        FHitResult FloorHit;
        if (Figure->GetWorld()->LineTraceSingleByChannel(FloorHit,Probe,Probe-FVector(0,0,42.),ECC_Visibility,
            FCollisionQueryParams(SCENE_QUERY_STAT(AnzuSeatFloor),false,Figure->GetOwner())) && FloorHit.ImpactNormal.Z>.71)
            FloorZ=FloorHit.ImpactPoint.Z;
        if (Spot.Chair==TEXT("Seat Study")) FloorZ=AnzuRooms::At(0.,4.347,0.).Z;
        const FVector Face=Spot.Face,Across=Seat.GetRightVector();
        double Side=(Start-Edge).Dot(Across)>=0.?1.:-1.;
        if (Chair.IsValid() && Spot.Chair!=TEXT("Seat Study") && FMath::Abs((Start-Edge).Dot(Across))<17.)
        {
            if (Place.X> -7616) Side=Across.X;
            if (Place.X< -7840) Side=-Across.X;
        }
        const double Back=(Start-Edge).Dot(Face);
        Clearance=Chair.IsValid()?(Spot.Chair==TEXT("Seat Study")?45.f:66.f):0.f;
        Landing=Edge+Face*(48.-Clearance);
        Landing.Z=Start.Z;
        if (bMattress && (Start-Spot.Surface).Dot(Spot.Pillow)<-104. && FMath::Abs((Start-Spot.Surface).Dot(Face))<112.)
        {
            Corner=Spot.Surface+Face*116.-Spot.Pillow*155.;
            Corner.Z=Start.Z;
            Bypass=FMath::Lerp(Corner,Landing,.55);
            bAround=true;
        }
        else if (!bMattress && Spot.Detour>0 && (Chair.IsValid() || Back<26.))
        {
            const FVector Route=Across*(Side*Spot.Detour);
            Corner=Start+Route-Across*(Start-Edge).Dot(Across);
            Bypass=Landing+Route;
            bAround=Back<30.;
        }
        const double Run=bAround?FVector::Dist(Start,Corner)+FVector::Dist(Corner,Bypass)+FVector::Dist(Bypass,Landing):FVector::Dist(Start,Landing);
        ApproachTime=FMath::Clamp(float(Run/162.),.25f,1.65f);
    }
    return true;
}

void FAnzuRest::TurnAtMirror()
{
    if (Action==TEXT("mirror") && !bRising && MirrorGoal-MirrorAngle<1.f) MirrorGoal+=90.f;
}

void FAnzuRest::Leave()
{
    if (!Active() || bRising) { return; }
    if (Action==TEXT("bath") || Action==TEXT("read") || Action==TEXT("pray")) { Finish(); return; }
    bRising=true;

    if (Action==TEXT("grass") || Action==TEXT("push")) { Phase=.92f; }
}

void FAnzuRest::EndForTravel()
{
    if (Active())
    {
        Next = NAME_None;
        Finish();
    }
}

void FAnzuRest::SuspendProps(bool bSuspend)
{
    if (Working()) ShowHome(!bSuspend);
    if (Toy.IsValid() && ToyAge>=0.f) Toy->SetVisibility(!bSuspend,true);
    if (Pages.IsValid() && (Action==TEXT("read") || Action==TEXT("grass"))) Pages->SetVisibility(!bSuspend,true);
}

void FAnzuRest::Finish()
{
    if (Working()) EndHome();
    EndDrink();
    if (Chair.IsValid())
    {
        Chair->SetWorldTransform(ChairHome);
        AnzuRooms::ChairCollision(Chair.Get(),true);
        Chair.Reset();
    }
    if (Action==TEXT("wc")) { Lid->SetWorldTransform(LidHome); }
    if (Pages.IsValid()) { Pages->SetVisibility(false,true); }
    if (!HasDoll()) { Toy->SetVisibility(false,true); }
    Figure->SetWorldLocationAndRotation(Start,Initial);
    CameraOffset=FVector::ZeroVector;
    const FName Queue=Next;
    Action=Next=NAME_None;

    bRising=false;
    if (!Queue.IsNone()) { Use(Queue,Start,Initial.Rotator().Yaw); }
}

void FAnzuRest::DollTick(float Dt,bool bPhoto)
{
    if (bPhotoLast && !bPhoto) { PhotoEnded(); }
    bPhotoLast=bPhoto;
    if (!HasDoll()) { return; }
    DollAge+=Dt;
    if (!bPhoto) { DollLife-=Dt; }
    if (DollLife<=0)
    {
        DollAge=-1;
        Toy->SetVisibility(false,true);
        return;
    }
    const double T=bTopple?FMath::Clamp(double(DollAge)-2.,0.,.96):0.;
    const double Bounce=FMath::Sin(UE_PI*FMath::Max(0.,(T-.72)/.24));
    const double Height=FMath::Max(16.,271.6-491.*T*T)+6.9*Bounce;
    const FVector P(3000.-127.*T,29.*T,Height);
    const FRotator Rot(-90.*FMath::Min(1.,T/.72)+7.*Bounce,-19.*T,0);
    Toy->SetWorldTransform(FTransform(Rot,P,FVector(1.51)));
    Toy->SetVisibility(true,true);
}

void FAnzuRest::SeatPath(FVector& Root,FQuat& Q)
{
    using namespace AnzuRooms;
    const float Walk=Step(Phase,0,.29f);
    const float Lower=Step(Phase,.292f,.867f);
    const bool bStretch=Action==TEXT("lie") && !bCompact;
    const float Turn=bStretch?Step(Phase,1.098f,1.603f):0.f;
    const float Tuck=bStretch?Step(Phase,1.06f,1.67f):0.f;
    const FVector Back=Seat.GetForwardVector();
    const double Pull=Clearance*Step(Phase,bAround?.11f:0.f,bAround?.206f:.125f);
    // Keep legroom under the apron until the occupant gets up.
    const double Slide=Pull*(1.-.72*Step(Phase,.80f,bCompact?1.13f:.89f));
    if (Chair.IsValid()) Chair->SetWorldLocation(ChairHome.GetLocation()+Back*Slide);
    if (bAround)
    {
        const double A=FVector::Dist(Start,Corner),B=FVector::Dist(Corner,Bypass),C=FVector::Dist(Bypass,Landing);
        const double Distance=(A+B+C)*Walk;
        if (Distance<A) Root=FMath::Lerp(Start,Corner,Distance/A);
        else if (Distance<A+B) Root=FMath::Lerp(Corner,Bypass,(Distance-A)/B);
        else Root=FMath::Lerp(Bypass,Landing,(Distance-A-B)/C);
    }
    else Root=FMath::Lerp(Start,Landing,Walk);
    Q=FQuat::Slerp(Initial,Seat,Step(Phase,.09f,.34f));
    Root=FMath::Lerp(Root,Edge+Back*Slide,Lower);
    if (bStretch)
    {
        Root=FMath::Lerp(Root,Place,Tuck);
        Q=FQuat::Slerp(Q,Bed,Turn);
    }
}

void FAnzuRest::Approach(float& Heading)
{
    using namespace AnzuRooms;
    FVector Root=Start;
    FQuat Q=Initial;
    if (Action==TEXT("bath")) { Root=Place; Q=FQuat::Identity; }
    else if (Action==TEXT("crepe"))
    {
        const float T=Step(Phase,0.f,Duration);
        Root=FMath::Lerp(Start,Place,T);
        Q=FQuat::Slerp(Initial,Seat,Step(Phase,0.f,Duration*.84f));
        const float Shift=Step(HomeAge,6.8f,7.98f)*(1.f-Step(HomeAge,10.61f,11.62f));
        Root.Y-=29.*Shift*T;
    }
    else if (Action==TEXT("mirror"))
    {
        const float T=Step(Phase,0.f,Duration);
        Root=FMath::Lerp(Start,Place,T);
        Q=FQuat::Slerp(Initial,FRotator(0.,180.+MirrorAngle,0.).Quaternion(),T);
    }
    else if (Action==TEXT("shower"))
    {
        const float U=Step(Phase,0.f,.65f);
        Root=FMath::Lerp(Start,Place,U);
        Q=FQuat::Slerp(Initial,Seat,U);
    }
    else if (Action==TEXT("pray")) { Q=FQuat::Identity; }
    else if (Action==TEXT("wc"))
    {
        const float Open=Step(Phase,.67f,1.24f);
        const float Grip=Step(Phase,.39f,.67f)*(1-Step(Phase,1.24f,1.48f));
        const FVector LidEdge=LidHome.GetLocation()+FVector(84.-25.984*Open*Grip,0.,-44.5);
        Root=FMath::Lerp(FMath::Lerp(Start,LidEdge,Step(Phase,0,.55f)),Place,Step(Phase,1.65f,2.29f));
        Q=FQuat::Slerp(Initial,FQuat::Identity,Step(Phase,0,.48f));
        Q=FQuat::Slerp(Q,Seat,Step(Phase,1.41f,1.84f));
        Lid->SetWorldRotation(LidHome.GetRotation()*FQuat(FVector::RightVector,FMath::DegreesToRadians(91.*Open)));
    }
    else if (bSeatMotion) SeatPath(Root,Q);
    else if (bRail)
    {
        const double U=Step(Phase,.083f,.86f);
        Root=FMath::Lerp(Start,Edge,U)+FVector(0,0,31.*FMath::Sin(UE_PI*U));
        Q=FQuat::Slerp(Initial,Seat,Step(Phase,0,.523f));
    }
    Heading=Q.Rotator().Yaw;
    Figure->SetWorldLocationAndRotation(Root,Q);
}

void FAnzuRest::Book(bool bAnri)
{
    const bool bSit=Action==TEXT("grass");
    USceneComponent* Reading=bAnri && Textbook.IsValid()?Textbook.Get():Map->Furnishing(TEXT("Book"));
    if (Reading!=Pages.Get())
    {
        if (Pages.IsValid()) { Pages->SetVisibility(false,true); }
        Pages=Reading;
    }
    if (!Pages.IsValid()) { return; }
    Pages->SetVisibility(!bRising,true);
    const FTransform InHand(FRotator(bSit?44.:-12.,0,0),bSit?FVector(-34.9,0,38):FVector(-30,0,111.6),FVector(bSit?.78:1.));
    Pages->SetWorldTransform(InHand*Figure->GetComponentTransform());
}

bool FAnzuRest::Tick(float Dt,bool bPhoto,bool bUniform,bool bNoShoes,FAnzuRig& Rig,float& Heading)
{
    DollTick(Dt,bPhoto);
    if (!Active()) { return false; }
    Age+=Dt;
    if (bRising && ToyReach>0)
    {
        ToyReach=FMath::Max(0.f,ToyReach-Dt*1.9f);
        if (ToyReach==0) { ToyAge=-1; Toy->SetVisibility(false,true); }
    }
    else
    {
        if (bSeatMotion)
        {
            const float SlideTime=Chair.IsValid()?.43f:0.f;
            const float PivotTime=Action==TEXT("lie") && !bCompact?.45f:0.f;
            const float Delay=ApproachTime-.29f;
            const float ExitSpeed=Chair.IsValid()?1.27f:1.15f;
            PathTime=FMath::Clamp(PathTime+(bRising?-ExitSpeed*Dt:Dt),0.f,Duration+Delay+SlideTime+PivotTime);
            const float T=PathTime-Delay;
            if (PathTime<ApproachTime) Phase=.29f*PathTime/ApproachTime;
            else if (T<.8f) Phase=T;
            else if (T<.89f+SlideTime) Phase=.8f+.09f*(T-.8f)/(.09f+SlideTime);
            else Phase=.89f+(T-.89f-SlideTime)*(Duration-.89f)/(.83f+PivotTime);
            if (PathTime>=Duration+Delay+SlideTime+PivotTime) Phase=Duration;
        }
        else Phase=FMath::Clamp(Phase+(bRising?-Dt:Dt),0.f,Duration);
        if (bRising && Phase<=0)
        {
            Heading=Initial.Rotator().Yaw;
            Finish();
            if (!Active()) { return false; }
        }
    }
    if (Action==TEXT("pray") && Age>=2 && !bPrayed) { bPrayed=true; bNightRequest=true; }

    if (Action==TEXT("sit") && !bRising && !Rig.bAnri)
    {
        if (Age>=NextToy)
        {
            NextToy+=4.f;
            if ((!bRail || Age>4.78f) && FMath::FRand()<.5f) { ToyAge=0.f; NextToy=MAX_flt; }
        }
        if (ToyAge>=0)
        {
            ToyAge+=Dt;
            ToyReach=FMath::Max(0.f,FMath::Min3(1.47f,ToyAge,9.6f-ToyAge));
            if (ToyAge>=9.6f) { ToyAge=-1; Toy->SetVisibility(false,true); }
        }
    }
    const bool bOfficeSit=Action==TEXT("sit") && !bRail && !bRising && Rig.bAnri && !bUniform;
    if (bOfficeSit && !bWineChecked && Phase>=Duration && Age>=NextToy)
    {
        bWineChecked=true;
        if (FMath::FRand()<.5f)
        {
            PrepareWine();
            WineAge=0.f;
        }
    }
    if (WineAge>=0.f)
    {
        const float Previous=WineAge;
        WineAge+=Dt;
        bToast=bOfficeSit && Previous<1.64f && WineAge>=1.64f;
        Blush=AnzuRooms::Step(WineAge,3.65f,5.2f)*(1.f-AnzuRooms::Step(WineAge,8.12f,9.6f));
        if (!bOfficeSit || WineAge>=9.6f) EndDrink();
    }
    if (Action==TEXT("mirror"))
    {
        // Holding the initial front view reveals one short routine. E keeps
        // its usual quarter-turn, even if pressed part way through.
        if (!bRising && Phase>=Duration && MirrorGoal==0.f)
            HomeAge=FMath::Min(HomeAge+Dt,15.f);
        const bool bPerform=MirrorGoal==0.f && !bRising && HomeAge>1.4f && HomeAge<14.38f;
        MirrorBlend=FMath::FInterpConstantTo(MirrorBlend,bPerform?1.f:0.f,Dt,bPerform?3.6f:5.6f);
        if (MirrorBlend<.01f) MirrorAngle=FMath::FInterpConstantTo(MirrorAngle,MirrorGoal,Dt,174.f);
    }
    if (Working() && !bRising && Phase>=Duration) HomeAge+=Dt;
    Approach(Heading);
    if (Action==TEXT("read") || Action==TEXT("grass")) { Book(Rig.bAnri); }
    FName Name=Action==TEXT("mirror")?FName(TEXT("idle")):Action;
    if (Action==TEXT("bath") || Action==TEXT("wc") || bCompact) { Name=TEXT("sit"); }
    if (Action==TEXT("study")) Name=TEXT("sit");
    if (Action==TEXT("crepe") || Action==TEXT("shower")) Name=TEXT("idle");
    if (Action==TEXT("sit") && bRail && !Rig.bAnri && Age<4.78f) { Name=TEXT("hug"); }
    bBare=bNoShoes;
    Rig.Furniture=this;
    Rig.Pose(Name,Dt,bUniform,bNoShoes);
    Rig.Furniture=nullptr;
    CameraOffset=Figure->GetComponentLocation()-Start;
    if (Action==TEXT("lie") && !bCompact) { CameraOffset.Z-=20.*AnzuRooms::Step(Phase,.921f,1.708f); }
    return true;
}
bool FAnzuRest::BesideFixture(FVector Feet) const
{
    if (bCape || Feet.Y> -29700) return false;
    const auto Fixture=FindSpot(TEXT("F"),Feet);
    if (Fixture.Type==TEXT("mirror") || Fixture.Type==TEXT("crepe") || Fixture.Type==TEXT("study")) return true;
    if (Fixture.Type==TEXT("wc")) return FVector::Dist2D(Fixture.Surface,Feet)<133;
    if (Fixture.Type==TEXT("shower")) return true;
    if (Fixture.Type==TEXT("bath")) return FVector::Dist2D(Fixture.Surface,Feet)<137;
    return false;
}
