#include "AnzuDrive.h"
#include "AnzuGameMode.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"

namespace AnzuRoad
{
    static FVector Flat(FVector V)
    {
        V.Z=0.;
        return V;
    }

    static void RoundJunction(TArray<FVector>& Track,int32 At,double Radius)
    {
        if (!Track.IsValidIndex(At-2) || !Track.IsValidIndex(At+2)) { return; }
        const FVector Anchor=Track[At];
        const FVector In=(Anchor-Track[At-2]).GetSafeNormal();
        const FVector Out=(Track[At+2]-Anchor).GetSafeNormal();
        const double Cos=In.Dot(Out);
        if (Cos>.73) { return; }
        const double Cut=FMath::Clamp(Radius*FMath::Sqrt((1.-Cos)/FMath::Max(.13,1.+Cos)),230.,1175.);
        int32 Start=At-1,End=At+1;
        while (Start>0 && FVector::Dist(Track[Start],Anchor)<Cut) { --Start; }
        while (End+1<Track.Num() && FVector::Dist(Track[End],Anchor)<Cut) { ++End; }
        if (!Start || End>=Track.Num()-1) { return; }
        const FVector A=Track[Start],B=Track[End];
        TArray<FVector> Curve;
        for (int32 I=1;I<14;++I)
        {
            const double T=double(I)/14.;
            Curve.Add(A*FMath::Square(1.-T)+Anchor*(2.*T*(1.-T))+B*T*T);
        }
        Track.RemoveAt(Start+1,End-Start-1,EAllowShrinking::No);
        Track.Insert(Curve,Start+1);
    }

    static double SideOffset(double Half)
    {
        return FMath::Clamp((Half-163.)*.84,0.,140.);
    }
}

bool FAnzuDrive::Route()
{
    using namespace AnzuRoad;
    Path.Reset();
    Waypoint=0;
    LoopStart=LoopEnd=INDEX_NONE;
    const auto& V=Car();
    const FVector Start=Flat(V.Pose.GetLocation());
    FVector F=V.Pose.GetUnitAxis(EAxis::X).GetSafeNormal2D();
    FVector From=Start;
    Path.Add(Start+F*V.Axles[0].X);
    if (Start.X>1300. && Start.X<3400. && Start.Y> -8650. && Start.Y< -6610.)
    {
        const double Aisle=2240.-(Start.Y+7605.)*.046;
        if (FMath::Abs(Start.X-Aisle)>180. && FMath::Abs(F.X)>.65)
        {
            const double Side=F.X>0.?1.:-1.;
            const double Radius=FMath::Min(FMath::Abs(Start.X-Aisle)+65.,V.WheelBase()*1.64);
            for (int32 K=0;K<=8;++K)
            {
                const double A=K*UE_DOUBLE_PI/16.;
                Path.Add({Aisle-Side*Radius*(1.-FMath::Sin(A)),Start.Y+Radius*(1.-FMath::Cos(A)),0.});
            }
        }
        Path.Add({2195.,-6540.,0.});
        From=Path.Last();
        F=FVector::RightVector;
    }
    double Best=DBL_MAX;
    int32 Index=INDEX_NONE,Step=1,First=0;
    FVector Hit=FVector::ZeroVector;
    for (int32 J=0;J<Lanes.Num();++J)
    {
        const auto& P=Lanes[J].Points;
        for (int32 I=1;I<P.Num();++I)
        {
            const FVector Delta=(P[I]-P[I-1]).GetSafeNormal2D();
            const FVector Closest=FMath::ClosestPointOnSegment(From,P[I-1],P[I]);
            const FVector ToLane=Closest-From;
            const double Range=ToLane.Size();
            const double Approach=FMath::SmoothStep(388.,600.,Range);
            const double Ahead=FMath::Max(0.,F.Dot(ToLane.GetSafeNormal()));
            const double Cost=Range+(1.-Approach)*210.*(1.-FMath::Abs(F.Dot(Delta)))+
                Approach*685.*(1.-Ahead)+FMath::Max(0.,-ToLane.Dot(F))*.73;
            if (Cost<Best)
            {
                Best=Cost;
                Index=J;
                Hit=Closest;
                Step=Delta.Dot(F)>=0.?1:-1;
                First=Step==1?I:I-1;
            }
        }
    }
    if (Index==INDEX_NONE || Best>2800.) { return false; }
    const double Separation=FVector::Dist(From,Hit);
    if (Separation>340. && FVector::DotProduct(Hit-From,F)>Separation*.79)
    {
        Path.Add(From+F*FMath::Max(5.,Separation-239.));
    }
    FVector Last=Hit;
    double Skip=FMath::Clamp(Separation*.75,140.,459.);
    TArray<int32> Corners;
    double Travel=0.;
    TSet<int32> Directed;
    int32 CloseAfter=INDEX_NONE;
    for (int32 Count=0;Count<100;++Count)
    {
        const int32 Key=Index*2+int32(Step<0);
        if (CloseAfter!=INDEX_NONE && Count>CloseAfter) { break; }
        if (Count>0 && CloseAfter==INDEX_NONE)
        {
            if (Directed.Contains(Key)) { CloseAfter=Count+4; }
            else { Directed.Add(Key); }
        }
        const auto& Lane=Lanes[Index];
        const auto& P=Lane.Points;
        for (int32 I=First;P.IsValidIndex(I);I+=Step)
        {
            const FVector Edge=P[I]-Last;
            const double Span=Edge.Size();
            if (Span<.001) { continue; }
            const FVector Along=Edge/Span;
            const FVector Left(Along.Y,-Along.X,0.);
            const int32 N=FMath::Max(1,FMath::CeilToInt(Span/181.));
            for (int32 K=1;K<=N;++K)
            {
                Travel+=Span/N;
                if (Travel<Skip) { continue; }
                const FVector Axis=Last+Edge*(double(K)/N);
                const double SpanLeft=FMath::Min(FVector::Dist(Axis,P.Last()),FVector::Dist(Axis,P[0]));
                const FVector Q=Axis+Left*SideOffset(Lane.HalfWidth)*FMath::SmoothStep(170.,980.,SpanLeft);
                if (Path.IsEmpty() || FVector::DistSquared(Q,Path.Last())>FMath::Square(41.)) { Path.Add(Q); }
            }
            Last=P[I];
        }
        if (Travel>Skip+170.) { Corners.Add(Path.Num()-1); }
        const int32 End=Step>0?P.Num()-1:0;
        const FVector Incoming=(P[End]-P[End-Step]).GetSafeNormal2D();
        int32 Next=INDEX_NONE,NextStep=1;
        double Top=-2.;
        for (int32 J=0;J<Lanes.Num();++J)
        {
            if (Index==J) { continue; }
            const auto& Other=Lanes[J].Points;
            for (int32 Direction:{1,-1})
            {
                const int32 At=Direction>0?0:Other.Num()-1;
                if (FVector::DistSquared(Other[At],Last)>4.) { continue; }
                const FVector Out=(Other[At+Direction]-Other[At]).GetSafeNormal2D();
                const double Score=Incoming.Dot(Out)+.0006*Lanes[J].HalfWidth;
                if (Score>Top)
                {
                    Next=J;
                    Top=Score;
                    NextStep=Direction;
                }
            }
        }
        if (Next==INDEX_NONE) { break; }
        Index=Next;
        Step=NextStep;
        First=Step>0?1:Lanes[Index].Points.Num()-2;
    }
    for (int32 K=Corners.Num()-1;K>=0;--K)
    {
        RoundJunction(Path,Corners[K],FMath::Clamp(V.WheelBase()*2.17,467.,716.));
    }
    TMap<FIntPoint,int32> Seen;
    for (int32 I=1;I+40<Path.Num();++I)
    {
        const FIntPoint Key(FMath::RoundToInt32(Path[I].X),FMath::RoundToInt32(Path[I].Y));
        const int32* Other=Seen.Find(Key);
        if (Other && I-*Other>24)
        {
            int32 K=0;
            while (K<16 && Path[I+K].Equals(Path[*Other+K],.5)) { ++K; }
            if (K==16)
            {
                LoopStart=*Other+2;
                LoopEnd=I+2;
                break;
            }
        }
        Seen.Add(Key,I);
    }
    return Path.Num()>3;
}

bool FAnzuDrive::Navigate(FAnzuDriverInput& Input)
{
    using namespace AnzuRoad;
    const auto& V=Car();
    const FVector Centre=Flat(V.Pose.GetLocation());
    const FVector Forward=V.Pose.GetUnitAxis(EAxis::X).GetSafeNormal2D();
    const FVector Side(-Forward.Y,Forward.X,0.);
    const FVector Rear=Centre+Forward*V.Axles[0].X;
    if (!Path.IsValidIndex(Waypoint+2) && !Route()) { return false; }
    while (Path.IsValidIndex(Waypoint+1))
    {
        const FVector Offset=Path[Waypoint+1]-Rear;
        const FVector Section=Path[Waypoint+1]-Path[Waypoint];
        if (Offset.Dot(Section)>0. && Offset.SizeSquared()>FMath::Square(65.)) { break; }
        ++Waypoint;
        if (Waypoint==LoopEnd) { Waypoint=LoopStart; break; }
    }
    if (!Path.IsValidIndex(Waypoint+1)) { return Route(); }
    const double Look=FMath::Clamp(221.+Speed*.328,210.,692.);
    int32 Lead=Waypoint;
    FVector Goal=FMath::ClosestPointOnSegment(Rear,Path[Lead],Path[Lead+1]);
    double Remaining=Look;
    while (Path.IsValidIndex(Lead+1))
    {
        const FVector Segment=Path[++Lead]-Goal;
        const double Length=Segment.Size();
        if (Length>Remaining)
        {
            Goal+=Segment*(Remaining/Length);
            break;
        }
        Goal=Path[Lead];
        Remaining-=Length;
    }
    const FVector Delta=Goal-Rear;
    const FVector Next=Path[FMath::Min(Lead+4,Path.Num()-1)]-Goal;
    const double Ahead=FMath::Max(.01,Delta.GetSafeNormal2D().Dot(Forward));
    const double Bend=1.-FMath::Min(Ahead,Next.GetSafeNormal2D().Dot(Delta.GetSafeNormal2D()));
    double Target=FMath::Clamp(1075.-FMath::Sqrt(FMath::Max(0.,Bend))*1180.,261.,1040.);
    if (Delta.Size()>Look+180.) { Target=FMath::Min(Target,352.); }
    FVector Guide=Rear;
    double AheadLength=0.;
    for (int32 J=Waypoint+1;J+1<Path.Num() && AheadLength<1420.;++J)
    {
        const FVector U=Path[J]-Guide,T=Path[J+1]-Path[J];
        const double Change=1.-FMath::Clamp(U.GetSafeNormal().Dot(T.GetSafeNormal()),-1.,1.);
        AheadLength+=U.Size();
        if (Change>.0003 && U.Size()>22.)
        {
            const double Radius=(U.Size()+T.Size())*.5/FMath::Sqrt(2.*Change);
            const double Limit=FMath::Sqrt(425.*Radius+792.*FMath::Max(0.,AheadLength-218.));
            Target=FMath::Min(Target,FMath::Max(272.,Limit));
        }
        Guide=Path[J];
    }
#if !UE_BUILD_SHIPPING
    int32 Trace=INDEX_NONE;
    if (FParse::Value(FCommandLine::Get(),TEXT("DriveTrace="),Trace) && Trace==Selected)
    {
        UE_LOG(LogTemp,Display,TEXT("TRACE %d %.2f %.2f %.1f %.1f L%.2f aim %.2f %.2f"),Waypoint,
            Centre.X*.01,Centre.Y*.01,V.Pose.Rotator().Yaw,Speed,Lock,Goal.X*.01,Goal.Y*.01);
    }
#endif
    const double Arc=FMath::Atan2(2.*V.WheelBase()*Delta.Dot(Side),FMath::Max(1.,Delta.SizeSquared()));
    const double Wheel=V.Kind==EAnzuVehicle::Formula?.591:V.Kind==EAnzuVehicle::Sports?.659:.606;
    Input.Turn=FMath::Clamp(Arc/Wheel,-1.,1.);
    Input.Throttle=FMath::Clamp((Target-Speed)/212.,0.,.67);
    Input.bBrake=Speed>Target+59.;
    return true;
}

void FAnzuDrive::Deflect(double Dt)
{
    const auto& V=Car();
    const FVector Forward=V.Pose.GetUnitAxis(EAxis::X).GetSafeNormal2D();
    const FVector Side(-Forward.Y,Forward.X,0.);
    const FVector Velocity=Forward*Speed+Side*Lateral;
    const FVector N=ContactNormal.IsNearlyZero()?-Velocity.GetSafeNormal():ContactNormal;
    const double HitSpeed=FMath::Max(0.,-Velocity.Dot(N));
    if (HitSpeed<.1)
    {
        YawImpulse=0.;
        Lateral*=FMath::Exp(-12.*Dt);
        return;
    }
    const double Restitution=(V.IsCar()?.225:.16)*FMath::SmoothStep(30.,490.,HitSpeed);
    const double Kick=FMath::Min(410.,Restitution*HitSpeed);
    FVector Tangent=Velocity+N*HitSpeed;
    Tangent*=FMath::Max(.65,1.-HitSpeed*.14/FMath::Max(120.,Tangent.Size()));
    const FVector After=Tangent+N*Kick;
    Speed=After.Dot(Forward);
    Lateral=After.Dot(Side);
    const double Torque=FVector::CrossProduct(ContactArm,N).Z;
    const double Inertia=(V.Size.X*V.Size.X+V.Size.Y*V.Size.Y)/12.;
    const double Spin=FMath::Clamp(Torque*HitSpeed*.097/Inertia,-.84,.84);
    YawImpulse=FMath::Clamp(YawImpulse*.36+Spin,-1.05,1.05);
    if (Kick>2.) { Rebound=FMath::Clamp(.082+Kick*.00043,.09,.24); }
}

bool FAnzuDrive::Advance(const AAnzuWalker& Walker,double Delta,double Angle,double Dt)
{
    auto& V=Car();
    auto* World=Walker.GetWorld();
    const FVector Start=V.Pose.GetLocation();
    const double Yaw=V.Pose.Rotator().Yaw;
    const FVector Forward=FRotator(0.,Yaw+Angle,0.).Vector();
    const double Pivot=V.Kind==EAnzuVehicle::Chair?0.:V.Axles[0].X;
    const FVector Side(-Forward.Y,Forward.X,0.);
    const FVector Step=FRotator(0.,Yaw+Angle*.5,0.).Vector()*Delta+(FRotator(0.,Yaw,0.).Vector()-Forward)*Pivot+Side*(Lateral*Dt);
    ContactArm=ContactNormal=FVector::ZeroVector;
    FCollisionQueryParams Q(SCENE_QUERY_STAT(AnzuDrive),false,&Walker);
    Q.AddIgnoredComponent(V.Shell.Get());
    const bool bChair=V.Kind==EAnzuVehicle::Chair;
    const double AxleGap=V.WheelBase();
    const double Track=V.IsCar()?FMath::Abs(V.Axles[0].Y)+FMath::Abs(V.Axles[1].Y):V.Size.Y*.48;
    double Nose=0.,Tail=0.,Right=0.,Left=0.;
    double WheelHeight[4]={};
    const auto Obstacle=[&](const TCHAR* Cause,const FHitResult& Impact)
    {
        ContactNormal=Impact.ImpactNormal.GetSafeNormal2D();
        if (Impact.bBlockingHit && !Impact.bStartPenetrating) { ContactArm=AnzuRoad::Flat(Impact.ImpactPoint-Start); }
#if !UE_BUILD_SHIPPING
        if (!bObstructed && (FParse::Param(FCommandLine::Get(),TEXT("DriveSurvey")) || FParse::Param(FCommandLine::Get(),TEXT("DriveOmaru"))))
        {
            UE_LOG(LogTemp,Display,TEXT("STOP %d %s %s at %s hit %s normal %s"),Selected,Cause,
                *GetNameSafe(Impact.GetComponent()),*Start.ToString(),*Impact.ImpactPoint.ToString(),*Impact.Normal.ToString());
        }
#endif
        return false;
    };
    auto Probe=[&](FVector Contact,double& Ground)
    {
        FHitResult Hit;
        FVector P=Start+Step+Contact;
        P.Z+=V.Pose.GetUnitAxis(EAxis::X).Z*Contact.Dot(Forward)+V.Pose.GetUnitAxis(EAxis::Y).Z*Contact.Dot(Side);
        const auto Surface=[&](FVector At,FHitResult& Out)
        {
            return World->LineTraceSingleByChannel(Out,At+FVector(0,0,49.),At-FVector(0,0,85.),ECC_Visibility,Q);
        };
        if (!Surface(P,Hit)) { return Obstacle(TEXT("edge"),Hit); }
        if (Hit.ImpactNormal.Z<.54)
        {
            FHitResult A,B;
            const FVector Across=Hit.ImpactNormal.GetSafeNormal2D()*4.;
            if (!Surface(P+Across,A) || !Surface(P-Across,B) || A.ImpactNormal.Z<.54 || B.ImpactNormal.Z<.54 ||
                FMath::Abs(A.ImpactPoint.Z-B.ImpactPoint.Z)>18.5)
            {
                return Obstacle(TEXT("surface"),Hit);
            }
            Ground=(A.ImpactPoint.Z+B.ImpactPoint.Z)*.5;
            return true;
        }
        Ground=Hit.ImpactPoint.Z;
        return true;
    };
    if (V.IsCar() && V.Axles.Num()==4)
    {
        for (int32 Index=0;Index<4;++Index)
        {
            const auto& Axle=V.Axles[Index];
            const FVector Offset=Forward*Axle.X+Side*Axle.Y;
            double& Height=WheelHeight[Index];
            if (!Probe(Offset,Height)) { return false; }
            if (Axle.X>0.) { Nose+=Height*.5; } else { Tail+=Height*.5; }
            if (Axle.Y>0.) { Right+=Height*.5; } else { Left+=Height*.5; }
        }
    }
    else if (!Probe(Forward*V.Axles[1].X,Nose) || !Probe(Forward*V.Axles[0].X,Tail) ||
        !Probe(Side*Track*.5,Right) || !Probe(-Side*Track*.5,Left)) { return false; }
    const double Mid=FMath::Lerp(Tail,Nose,-V.Axles[0].X/AxleGap);
    const double Height=(V.IsCar()?Mid:(Right+Left)*.225+.55*Mid)+.56;
    if (FMath::Abs(Height-Start.Z)>FMath::Abs(Delta)*.51+14. ||
        FMath::Abs(Nose-Tail)>AxleGap*.51 || FMath::Abs(Right-Left)>Track*.56) { return Obstacle(TEXT("height"),FHitResult()); }
    const double Blend=1.-FMath::Exp(-Dt*28.-Step.Size()*.013);
    const FRotator Attitude(FMath::Lerp(V.Pose.Rotator().Pitch,FMath::RadiansToDegrees(FMath::Atan2(Nose-Tail,AxleGap)),Blend),
        Yaw+Angle,FMath::Lerp(V.Pose.Rotator().Roll,FMath::RadiansToDegrees(FMath::Atan2(Left-Right,Track)),Blend));
    FVector End(Start.X+Step.X,Start.Y+Step.Y,Height);
    const FQuat Rotation=Attitude.Quaternion();
    const auto* Body=V.Shell.Get();
    const FVector Offset=Rotation.RotateVector(Body->GetRelativeLocation());
    const auto Shape=FCollisionShape::MakeBox(Body->GetUnscaledBoxExtent()-FVector(2.,1.,2.));
    FHitResult Hit;
    if (World->SweepSingleByChannel(Hit,Start+Offset,End+Offset,Rotation,ECC_Pawn,Shape,Q))
    {
        const FVector Local=Rotation.UnrotateVector(Hit.ImpactPoint-End);
        const bool Road=Hit.ImpactNormal.Z>.76 && Local.Z<V.Clearance()+14.;
        if (Road)
        {
            const double Rise=FMath::Clamp(Local.Z-V.Clearance()+1.,.0,10.);
            const FVector Lift(0.,0.,Rise+6.);
            FHitResult Above;
            if (World->SweepSingleByChannel(Above,Start+Offset+Lift,End+Offset+Lift,Rotation,ECC_Pawn,Shape,Q))
            {
                return Obstacle(TEXT("clearance"),Above);
            }
            End.Z+=Rise;
        }
        else
        {
            if (!Hit.bStartPenetrating || Hit.Normal.Dot(Step)<=0.) { return Obstacle(TEXT("sweep"),Hit); }
            if (World->OverlapBlockingTestByChannel(End+Offset,Rotation,ECC_Pawn,Shape,Q)) { return Obstacle(TEXT("overlap"),Hit); }
        }
    }
    V.Pose=FTransform(Rotation,End);
    if (V.IsCar() && V.Axles.Num()==4)
    {
        for (int32 I=0;I<4;++I)
        {
            const auto& A=V.Axles[I];
            const double Rest=End.Z+Rotation.RotateVector(FVector(A.X,A.Y,0.)).Z;
            V.Suspension[I]=FMath::Clamp(WheelHeight[I]+.56-Rest,-6.,5.);
        }
    }
    V.Distance+=Delta;
    if (V.Kind==EAnzuVehicle::Bicycle && Delta>0.)
    {
        V.Pedal=FMath::Fmod(V.Pedal+Pedaling*Delta/FMath::Max(76.+30.*Standing(),FMath::Abs(Speed)/11.9),UE_DOUBLE_TWO_PI);
    }
    if (bChair && FMath::Abs(Delta)<.01) { V.Distance+=Angle*.09; }
    return true;
}

bool FAnzuDrive::Recover(const AAnzuWalker& Walker)
{
    if (Phase!=EAnzuDriveState::Run || !Active()) { return false; }
    auto& V=Car();
    const FTransform Spawn=V.Pose;
    const FVector Origin=Spawn.GetLocation();
    const FVector Heading=Spawn.GetUnitAxis(EAxis::X).GetSafeNormal2D();
    struct FSpot { FVector Point,Forward; double Cost; };
    TArray<FSpot> Options;
    const FVector Flat=AnzuRoad::Flat(Origin);
    for (const auto& Lane:Lanes)
    {
        const auto& P=Lane.Points;
        if (Lane.HalfWidth<V.Size.Y*.5+12.) { continue; }
        const double Offset=FMath::Min(AnzuRoad::SideOffset(Lane.HalfWidth),Lane.HalfWidth-V.Size.Y*.5-16.);
        for (int32 J=1;J<P.Num();++J)
        {
            const FVector Axis=(P[J]-P[J-1]).GetSafeNormal2D();
            if (Axis.IsNearlyZero()) { continue; }
            const FVector Forward=Heading.Dot(Axis)<0.?-Axis:Axis;
            const FVector Foot=FMath::ClosestPointOnSegment(Flat,P[J-1],P[J]);
            const FVector Side=FVector(Forward.Y,-Forward.X,0.);
            for (double Distance:{0.,350.,-350.,700.,-700.})
            {
                const FVector Position=Foot+Forward*Distance;
                if (Distance!=0. && (Axis.Dot(Position-P[J-1])<0. || Axis.Dot(Position-P[J])>0.)) { continue; }
                const FVector Spot=Position+Side*Offset;
                Options.Add({Spot,Forward,FVector::DistSquared(Spot,Flat)});
            }
        }
    }
    Options.Sort([](const FSpot& A,const FSpot& B){ return A.Cost<B.Cost; });
    FCollisionQueryParams Query(SCENE_QUERY_STAT(AnzuRoadReturn),false,&Walker);
    Query.AddIgnoredComponent(V.Shell.Get());
    auto* World=Walker.GetWorld();
    for (const auto& Spot:Options)
    {
        FHitResult Floor;
        const FVector Probe=Spot.Point+FVector(0.,0.,Origin.Z);
        if (!World->LineTraceSingleByChannel(Floor,Probe+FVector(0,0,650.),Probe-FVector(0,0,850.),ECC_Visibility,Query) ||
            Floor.ImpactNormal.Z<.89) { continue; }
        const FQuat Rotation=FRotationMatrix::MakeFromZX(Floor.ImpactNormal,Spot.Forward).ToQuat();
        const FVector Centre=Floor.ImpactPoint+FVector(0.,0.,.56);
        const auto* Shell=V.Shell.Get();
        const FVector Padding(14.,10.,-1.);
        if (World->OverlapBlockingTestByChannel(Centre+Rotation.RotateVector(Shell->GetRelativeLocation()),Rotation,
            ECC_Pawn,FCollisionShape::MakeBox(Shell->GetUnscaledBoxExtent()+Padding),Query)) { continue; }
        V.Pose=FTransform(Rotation,Centre);
        Lateral=0.;
        FVector Exit;
        if (!Advance(Walker,0.,0.,.25) || !GetExit(Walker,Exit)) { continue; }
        Speed=Lock=Gaze=Pitch=Tilt=Nitro=Sprint=Pedaling=Opening=BlockedTime=Lateral=YawImpulse=Rebound=0.;
        bStopping=bObstructed=bAuto=false;
        if (View==EAnzuView::Passenger) { View=EAnzuView::Chase; }
        Waypoint=0;
        Path.Reset();
        V.Place(0.,0.,0.);
        return true;
    }
    V.Pose=Spawn;
    return false;
}

bool FAnzuDrive::GetExit(const AAnzuWalker& Walker,FVector& Foot) const
{
    const auto& V=Car();
    auto* World=Walker.GetWorld();
    FCollisionQueryParams Q(SCENE_QUERY_STAT(AnzuParking),false,&Walker);
    Q.AddIgnoredComponent(V.Shell.Get());
    const auto Body=FCollisionShape::MakeCapsule(21.f,72.f);
    for (double Sign:{1.,-1.})
    {
        for (double LocalX:{V.Seat.X,V.Seat.X-42.,V.Seat.X+53.,-V.Size.X*.389,V.Size.X*.392})
        {
            for (double Gap:{V.Kind==EAnzuVehicle::Bicycle?22.:56.,33.,81.})
            {
                const FVector Anchor=V.Pose.TransformPosition({LocalX,Sign*V.Size.Y*.5,0.});
                FVector P=V.Pose.TransformPosition({LocalX,Sign*(V.Size.Y*.5+Gap),0.});
                FHitResult Hit;
                if (!World->LineTraceSingleByChannel(Hit,P+FVector(0,0,43.),P-FVector(0,0,67.),ECC_Visibility,Q) ||
                    Hit.ImpactNormal.Z<.74 || FMath::Abs(Hit.ImpactPoint.Z-P.Z)>38.) { continue; }
                P.Z=Hit.ImpactPoint.Z+2.;
                if (World->LineTraceTestByChannel(Anchor+FVector(0,0,52.),P+FVector(0,0,52.),ECC_Pawn,Q)) { continue; }
                if (!World->OverlapBlockingTestByChannel(P+FVector(0,0,74.),FQuat::Identity,ECC_Pawn,Body,Q))
                {
                    Foot=P;
                    return true;
                }
            }
        }
    }
    return false;
}

bool FAnzuDrive::DoorPath(const AAnzuWalker& Walker)
{
    const auto& V=Car();
    const FVector Start=V.Pose.InverseTransformPosition(Outside);
    const double EntrySide=V.HasDoor()?1.:(Start.Y<0.?-1.:1.);
    const double EntryX=V.HasDoor()?V.Latch.X-21.:V.Seat.X;
    if (Start.Y*EntrySide>0. && FMath::Abs(Start.X-EntryX)<46. && FMath::Abs(FMath::Abs(Start.Y)-V.Size.Y*.5-52.)<34.) { return false; }
    FVector Destination;
    if (!GetExit(Walker,Destination)) { return false; }
    FVector D=V.Pose.InverseTransformPosition(Destination);
    if (V.HasDoor() && D.Y<0.) { return false; }
    D.X=EntryX;
    D.Y=EntrySide*FMath::Abs(D.Y);
    Destination=V.Pose.TransformPosition(D);
    const auto* World=Walker.GetWorld();
    const auto Clearance=FCollisionShape::MakeCapsule(17.f,67.f);
    FCollisionQueryParams Q(SCENE_QUERY_STAT(AnzuApproach),false,&Walker);
    const double Rear=Start.X+V.Seat.X<0.?-1.:1.;
    Path.Reset();
    Waypoint=0;
    for (const double Sign:{Rear,-Rear})
    {
        TArray<FVector> Guide;
        const double Side=V.Size.Y*.5+38.;
        if (Start.Y*EntrySide<0.)
        {
            const double X=Sign*(V.Size.X*.5+43.);
            if (Sign*Start.X<V.Size.X*.5+21.)
            {
                Guide.Add(V.Pose.TransformPosition({X,-Side,0.}));
            }
            Guide.Add(V.Pose.TransformPosition({X,Side,0.}));
        }
        Guide.Add(Destination);
        FVector Previous=Outside;
        Path.Reset();
        bool bClear=true;
        for (const FVector Target:Guide)
        {
            const FVector Begin=Previous;
            const int32 Count=FMath::Max(1,FMath::CeilToInt(FVector::Dist(Begin,Target)/28.));
            for (int32 J=1;J<=Count;++J)
            {
                const FVector Point=FMath::Lerp(Begin,Target,double(J)/Count);
                FHitResult Ground;
                if (!World->LineTraceSingleByChannel(Ground,Point+FVector(0,0,39.),Point-FVector(0,0,62.),ECC_Visibility,Q) ||
                    Ground.ImpactNormal.Z<.71 || FMath::Abs(Ground.ImpactPoint.Z-Previous.Z)>22.)
                {
                    bClear=false;
                    break;
                }
                const FVector Next=Ground.ImpactPoint+FVector(0,0,1.5);
                const FVector Up(0.,0.,78.);
                if (World->SweepTestByChannel(Previous+Up,Next+Up,FQuat::Identity,ECC_Pawn,Clearance,Q))
                {
                    bClear=false;
                    break;
                }
                Path.Add(Next);
                Previous=Next;
            }
            if (!bClear) { break; }
        }
        if (bClear && !Path.IsEmpty()) { return true; }
    }
    Path.Reset();
    if (V.HasDoor() && Start.Y<0. && GetExit(Walker,Destination))
    {
        Outside=Destination;
        OutsideHeading=V.Pose.Rotator().Yaw+90.f;
    }
    return false;
}

double FAnzuDrive::DoorSpace(const AAnzuWalker& Walker) const
{
    const auto& V=Car();
    if (!V.HasDoor()) { return 0.; }
    FCollisionQueryParams Q(SCENE_QUERY_STAT(AnzuDoorSpace),false,&Walker);
    Q.AddIgnoredComponent(V.Shell.Get());
    const double Width=FMath::Clamp(V.Hinge.X-V.Seat.X+36.,82.,135.);
    double Limit=0.;
    for (int32 I=1;I<=12;++I)
    {
        const double Angle=I*.091;
        const FQuat QDoor=V.Pose.GetRotation()*FQuat(FVector::UpVector,-Angle);
        const FVector Mid=V.Pose.TransformPosition(V.Hinge)-QDoor.GetForwardVector()*Width*.5;
        if (Walker.GetWorld()->OverlapBlockingTestByChannel(Mid,QDoor,ECC_Pawn,FCollisionShape::MakeBox(FVector(Width*.5,5.,32.)),Q)) { break; }
        Limit=Angle;
    }
    return Limit;
}
