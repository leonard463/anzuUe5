#include "AnzuGameMode.h"
#if !UE_BUILD_SHIPPING
#include "AnzuDrive.h"
#include "AnzuDistrict.h"
#include "AnzuRig.h"
#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "UnrealClient.h"

void AAnzuWalker::DriveReview(int32 Step)
{
    if (!Map || !Map->Fleet || Map->Fleet->Cars.IsEmpty())
    {
        UE_LOG(LogTemp,Error,TEXT("DRIVE no vehicles"));
        FPlatformMisc::RequestExit(false);
        return;
    }
    auto& Test=*Map->Fleet;
    const TCHAR* Cases[]={TEXT("AnzuAlice"),TEXT("SF26"),TEXT("AnzuDisc"),TEXT("Chair"),TEXT("Supra"),
        TEXT("GTB"),TEXT("RB22"),TEXT("AnriOffice"),TEXT("AnriSchool"),TEXT("AnzuSchool"),TEXT("AnriDisc")};
    if (Step==1)
    {
        SetHour(14.);
        Figure->SetVisibility(false);
        bHiddenUI=true;
        View->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
        View->SetWorldLocationAndRotation(FVector(-2080,-5150,223),FRotator(-28,-139,0));
        UE_LOG(LogTemp,Display,TEXT("DRIVE review %d actors %d hedges"),Test.Cars.Num(),Test.CameraHedges.Num());
    }
    if (Step<42) { return; }
    if (Step==42 && FParse::Param(FCommandLine::Get(),TEXT("AnzuClothActions"))) { Rig->ReviewDrape(); }
    const auto CheckHands=[&](const FAnzuVehicle& V,const FString& Key,bool bReport)
    {
        bool bGood=Test.View==EAnzuView::Cockpit && Figure->IsVisible();
        for (int32 Hand:{216,237})
        {
            const FVector P=V.Frame->GetComponentTransform().TransformPosition(V.Handle(Hand==216?-1.:1.,Test.Lock));
            const FVector Knuckle=Rig->JointWorld(Hand+7).GetLocation();
            const FVector Eye=View->GetComponentTransform().InverseTransformPosition(Knuckle);
            const double Horizontal=FMath::Max(.001,Eye.X*FMath::Tan(FMath::DegreesToRadians(double(View->FieldOfView)*.5)));
            const FVector2D FramePoint(Eye.Y/Horizontal,Eye.Z*16./(Horizontal*9.));
            if (bReport)
            {
                UE_LOG(LogTemp,Display,TEXT("DRIVE %s lock=%.3f hand=%d knuckle=%.2f projection=%.3f,%.3f"),
                    *Key,Test.Lock,Hand,FVector::Dist(P,Knuckle),FramePoint.X,FramePoint.Y);
            }
            int32 Vertices=0;
            const FVector Palm=Figure->GetComponentTransform().InverseTransformPosition(P);
            for (int32 Piece=0;Piece<Figure->GetNumSections() && Vertices<18;++Piece)
            {
                if (!Figure->IsMeshSectionVisible(Piece)) { continue; }
                if (const auto* Mesh=Figure->GetProcMeshSection(Piece))
                {
                    for (const uint32 Row:Mesh->ProcIndexBuffer)
                    {
                        if (FVector::DistSquared(Palm,Mesh->ProcVertexBuffer[Row].Position)<16. && ++Vertices>=18) { break; }
                    }
                }
            }
            if (Vertices<18 || Eye.X<1. || FMath::Max(FMath::Abs(FramePoint.X),FMath::Abs(FramePoint.Y))>=.976 || FVector::Dist(P,Knuckle)>5.1)
            {
                bGood=false;
                UE_LOG(LogTemp,Error,TEXT("DRIVE %s hand %d outside grip or camera lock=%.3f anri=%d uniform=%d"),
                    *Key,Hand,Test.Lock,int32(bAnri),int32(bUniform));
            }
        }
        return bGood;
    };
    if (FParse::Param(FCommandLine::Get(),TEXT("DriveDynamics")))
    {
        const TCHAR* Types[]={TEXT("Kei"),TEXT("Hybrid"),TEXT("Grand"),TEXT("Touring"),TEXT("Supra"),
            TEXT("GTB"),TEXT("RB22"),TEXT("SF26"),TEXT("Bike"),TEXT("Chair")};
        const int32 Variant=Step-42;
        if (Variant>=int32(UE_ARRAY_COUNT(Types)))
        {
            UE_LOG(LogTemp,Display,TEXT("DYNAMICS complete"));
            FPlatformMisc::RequestExit(false);
            return;
        }
        const FString Model=Types[Variant];
        const int32 Slot=Test.Cars.IndexOfByPredicate([&](const FAnzuVehicle& V){return V.Model==Model;});
        if (Slot==INDEX_NONE)
        {
            UE_LOG(LogTemp,Error,TEXT("DRIVE missing %s"),*Model);
            return;
        }
        auto& Item=Test.Cars[Slot];
        const auto Spawn=Item.Pose;
        const FTransform Grid(FRotator(0.,0.,0.),FVector(-7800.,-29000.,-791.44));
        Item.Pose=Grid;
        Item.Place(0.,0.,0.);
        const auto Stage=[&]()
        {
            Test.Speed=Test.Lock=Test.Tilt=Test.Nitro=Test.Lateral=Test.YawImpulse=Test.Rebound=0.;
            Test.bAuto=Test.bStopping=Test.bObstructed=Test.bCooling=false;
            Test.View=EAnzuView::Chase;
            Test.Energy=1.;
            Item.Pose=Grid;
            Item.Distance=Item.Pedal=0.;
            Item.Place(0.,0.,0.);
        };
        SetActorLocation(Grid.TransformPosition({Item.Seat.X,-Item.Size.Y*.5-57.,74.}),false,nullptr,ETeleportType::TeleportPhysics);
        bool OK=Test.Board(*this) && Test.Selected==Slot;
        const bool Walk=Test.Phase==EAnzuDriveState::Approach;
        double Door=0.;
        if (OK)
        {
            for (int32 J=0;J<124 && Test.Phase!=EAnzuDriveState::Run;++J)
            {
                Test.Update(*this,FAnzuDriverInput(),.0667f);
                Door=FMath::Max(Door,Test.Opening);
            }
            OK=Test.Phase==EAnzuDriveState::Run && (!Item.HasDoor() || (Door>.67 && Walk && Grid.InverseTransformPosition(Test.Outside).Y>0.));
        }
        if (!OK)
        {
            UE_LOG(LogTemp,Error,TEXT("DRIVE %s left approach %d door %.3f"),*Model,int32(Walk),Door);
            if (Test.Active()) { Test.Finish(*this); }
            Item.Pose=Spawn;
            Item.Place(0.,0.,0.);
            return;
        }
        auto Control=[&](int32 Ticks,double Throttle,double Turn=0.,bool Brake=false,bool Boost=false)
        {
            for (int32 I=0;I<Ticks;++I)
            {
                FAnzuDriverInput Keys;
                Keys.Throttle=Throttle;
                Keys.Turn=Turn;
                Keys.bBrake=Brake;
                Keys.bBoost=Boost;
                Test.StepPhysics(*this,Keys,.02);
            }
        };
        Stage();
        Control(100,1.);
        const double Kph=Test.Speed*.036;
        OK=OK && !Test.bObstructed && Kph>5.;
        const double Stop=Item.Distance;
        Control(90,0.,0.,true);
        const double Braking=Item.Distance-Stop;
        OK=OK && FMath::Abs(Test.Speed)<.5 && !Test.bObstructed;
        Control(32,-1.);
        OK=OK && Test.Speed<0.;
        Stage();
        Control(32,1.,1.);
        const double Bend=Item.Pose.Rotator().Yaw;
        OK=OK && Bend>1.;
        Stage();
        Control(32,1.,-1.);
        OK=OK && Item.Pose.Rotator().Yaw< -1.;
        Stage();
        if (Item.IsCar())
        {
            const bool bRoute=Test.Route();
            FAnzuDriverInput Start,ViewKey,Manual;
            Start.bAuto=true;
            ViewKey.bView=true;
            Manual.Turn=-.23;
            Test.StepPhysics(*this,Start,.03);
            OK=OK && bRoute && Test.bAuto;
            Test.StepPhysics(*this,ViewKey,.03);
            OK=OK && Test.View==EAnzuView::Cockpit;
            ViewKey=FAnzuDriverInput();
            ViewKey.bView=true;
            Test.StepPhysics(*this,ViewKey,.03);
            OK=OK && Test.View==EAnzuView::Passenger;
            Test.StepPhysics(*this,Manual,.03);
            OK=OK && !Test.bAuto && Test.View==EAnzuView::Chase;
        }
        double Jet=0.;
        if (Item.Kind==EAnzuVehicle::Chair)
        {
            Control(50,1.,0.,false,true);
            Jet=Test.Speed*.036;
            const double Used=Test.Energy;
            OK=OK && Test.BoostEffect()>.95 && Jet>Kph && Used<.8;
            Control(85,0.,0.,true);
            OK=OK && Test.Energy>Used && Test.BoostEffect()<.01;
        }
        if (Item.IsCar() || Item.Kind==EAnzuVehicle::Chair)
        {
            Stage();
            TArray<int16> Signal;
            Signal.SetNumUninitialized(FAnzuDrive::AudioRate);
            const auto Measure=[&](double Load,double& Tone)
            {
                Tone=Test.RenderAudio(MakeArrayView(Signal),Load);
                double EnergySum=0.;
                int32 Peak=0;
                for (int16 Sample:Signal)
                {
                    EnergySum+=FMath::Square(double(Sample));
                    Peak=FMath::Max(Peak,FMath::Abs(int32(Sample)));
                }
                return EnergySum>Signal.Num()*250000. && Peak<15000;
            };
            double IdleRPM=0.,FastRPM=0.;
            const bool bStartSound=Measure(0.,IdleRPM);
            Test.Speed=Item.Kind==EAnzuVehicle::Chair?2300.:1550.;
            Test.Nitro=Item.Kind==EAnzuVehicle::Chair?1.:0.;
            const bool bFastSound=Measure(1.,FastRPM);
            OK=OK && bStartSound && bFastSound && FastRPM>IdleRPM*1.4;
            UE_LOG(LogTemp,Display,TEXT("SIGNAL %s procedural idle %.0f to %.0f rpm"),*Model,IdleRPM,FastRPM);
        }
        Stage();
        if (Item.IsCar())
        {
            const auto Block=[&](FVector P,FVector Extent,FRotator Slope)
            {
                auto* Box=NewObject<UBoxComponent>(Map);
                Box->InitBoxExtent(Extent);
                Box->SetCollisionProfileName(TEXT("BlockAll"));
                Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
                Box->SetWorldLocationAndRotation(P-Slope.RotateVector(FVector(0,0,Extent.Z)),Slope);
                Box->SetGenerateOverlapEvents(false);
                Box->RegisterComponent();
                return Box;
            };
            const FVector Deck(0.,0.,12000.);
            const FRotator Grade(-15.,0.,0.);
            auto* Hill=Block(Deck-Grade.Vector()*960.,{960.,1900.,40.},Grade);
            auto* Road=Block(Deck+FVector(1900.,0.,0.),{1900.,1900.,40.},FRotator::ZeroRotator);
            Item.Pose=FTransform(Grade,Deck-Grade.Vector()*1030.);
            Test.Speed=1760.;
            Control(60,0.);
            const double Glide=Test.Speed;
            const bool SlopeOK=Glide>1600. && !Test.bObstructed && Item.Pose.GetLocation().X>960.;
            Hill->DestroyComponent();
            auto Impact=[&](double Heading)
            {
                Stage();
                auto* Wall=Block(Deck+FVector(1610.,0.,226.),{22.,1800.,120.},FRotator(0.,Heading,0.));
                Item.Pose=FTransform(FRotator::ZeroRotator,Deck+FVector(830.,0.,.56));
                Test.Speed=1640.;
                for (int32 J=0;J<48 && !Test.bObstructed;++J) { Control(1,0.); }
                const double Before=Item.Pose.GetLocation().X;
                const double SpeedAfter=Test.Speed;
                Control(6,0.);
                const double Travel=Item.Pose.GetLocation().X-Before;
                Wall->DestroyComponent();
                const bool Contact=Heading==0.?SpeedAfter< -55. && Travel< -6.:SpeedAfter>470. && Travel>15.;
                UE_LOG(LogTemp,Display,TEXT("IMPACT %s angle=%.0f after=%.1f travel=%.1f contact=%d"),*Model,Heading,SpeedAfter,Travel,int32(Contact));
                return Contact;
            };
            const bool Bounce=Impact(0.),Scrape=Impact(59.);
            Road->DestroyComponent();
            OK=OK && SlopeOK && Bounce && Scrape;
            UE_LOG(LogTemp,Display,TEXT("HILL %s coast=%.2f ok=%d"),*Model,Glide,int32(SlopeOK));
            Stage();
            const bool bFormulaTest=Item.Kind==EAnzuVehicle::Formula;
            if ((bFormulaTest || Model==TEXT("Touring")) && FParse::Param(FCommandLine::Get(),TEXT("DriveOmaru")))
            {
                auto SetRoad=[&](double X,double Y,double DirectionDeg,double Speed)
                {
                    Stage();
                    FHitResult Top;
                    const FVector Origin(X,Y,-221.);
                    FCollisionQueryParams Q(SCENE_QUERY_STAT(AnzuPostStart),false,this);
                    Q.AddIgnoredComponent(Item.Shell.Get());
                    const bool Surface=GetWorld()->LineTraceSingleByChannel(Top,Origin,Origin-FVector(0.,0.,750.),ECC_Visibility,Q);
                    if (!Surface) { return false; }
                    const auto F=FRotator(0.,DirectionDeg,0.).Vector();
                    Item.Pose=FTransform(FRotationMatrix::MakeFromZX(Top.ImpactNormal,F).ToQuat(),Top.ImpactPoint+FVector(0.,0.,.56));
                    Item.Place(0.,0.,0.);
                    Test.Speed=Speed;
                    return true;
                };
                auto Trial=[&](const TCHAR* Path,bool Success)
                {
                    const auto At=Item.Pose.GetLocation();
                    UE_LOG(LogTemp,Display,TEXT("OMARU %s %s ok=%d xy=%.2f,%.2f z=%.1f speed=%.2fkmh yaw=%.2f"),
                        *Model,Path,int32(Success),At.X*.01,At.Y*.01,At.Z,Test.Speed*.036,Item.Pose.Rotator().Yaw);
                    if (!Success) { UE_LOG(LogTemp,Error,TEXT("DRIVE %s blocked near post office on %s"),*Model,Path); }
                    OK&=Success;
                };
                const auto Cruise=[&](double Target,double Turn=0.)
                {
                    const double Gas=FMath::Clamp((Target-Test.Speed)*.018,.0,.95);
                    Control(1,Gas,Turn);
                    return !Test.bObstructed && Test.Rebound<=0. && Test.Speed>Target*.61;
                };
                for (double Dir:{-1.,1.})
                {
                    const double Speed=Dir<0.?1320.:875.;
                    bool Clear=SetRoad(-1786.25,Dir<0.?-25450.:-29088.,90.*Dir,Speed);
                    for (int32 N=0;N<285 && Clear;++N)
                    {
                        if (Dir*(Item.Pose.GetLocation().Y-(Dir<0.?-29012.:-25440.))>=0.) { break; }
                        Clear=Cruise(Speed);
                    }
                    Trial(Dir<0.?TEXT("downhill"):TEXT("uphill"),Clear && Item.Distance>3350.);
                    Clear=SetRoad(-1786.25-Dir*1820.,-29000.,Dir>0.?0.:180.,950.);
                    for (int32 N=0;N<190 && Clear && Item.Distance<3380.;++N) { Clear=Cruise(950.); }
                    Trial(Dir<0.?TEXT("west"):TEXT("east"),Clear && Item.Distance>3320.);
                    const double Radius=671.,Pace=457.;
                    Clear=SetRoad(-1786.25-Dir*1620.,-29000.,Dir>0.?0.:180.,Pace);
                    const double Lead=Pace/(bFormulaTest?11.2:4.9);
                    const double Steering=FMath::Atan(Item.WheelBase()/Radius)*
                        (1.+FMath::Square(Pace/(bFormulaTest?3340.:2150.)))/(bFormulaTest?.591:.606);
                    for (int32 N=0;N<450 && Clear && Item.Pose.GetLocation().Y< -27745.;++N)
                    {
                        const FVector P=Item.Pose.GetLocation();
                        const double CurrentHeading=Item.Pose.Rotator().Yaw;
                        const FVector Rear=P+Item.Pose.GetUnitAxis(EAxis::X)*Item.Axles[0].X;
                        const double Left=FMath::FindDeltaAngleDegrees(CurrentHeading,90.);
                        double Turn=0.;
                        if (Dir*(Rear.X+1786.25)>-Radius-Lead || FMath::Abs(Left)<82.)
                        {
                            Turn=FMath::Abs(Left)>FMath::RadiansToDegrees(Lead/Radius)?Dir*Steering:0.;
                        }
                        Clear=Cruise(Pace,Turn);
                    }
                    const FVector End=Item.Pose.GetLocation();
                    Trial(Dir>0.?TEXT("turn-east"):TEXT("turn-west"),Clear && End.Y>=-27745. && FMath::Abs(End.X+1786.25)<93.);
                }
                bool Clear=SetRoad(-1787.,-28044.2,180.,218.);
                for (int32 N=0;N<246 && Clear && Item.Pose.GetLocation().X> -2448.;++N) { Clear=Cruise(218.); }
                Trial(TEXT("bay-in"),Clear && Item.Pose.GetLocation().X<=-2448.);
                Control(16,0.,0.,true);
                for (int32 N=0;N<295 && Clear && Item.Pose.GetLocation().X< -1789.;++N)
                {
                    Control(1,Test.Speed< -211.?0.:-.69);
                    Clear=!Test.bObstructed && Test.Rebound<=0.;
                }
                Trial(TEXT("bay-out"),Clear && Item.Pose.GetLocation().X>=-1789.);
                Stage();
            }
        }
        const bool WasAnri=bAnri,WasUniform=bUniform;
        Test.View=EAnzuView::Cockpit;
        int32 Checked=0;
        for (int32 Costume=0;Costume<4;++Costume)
        {
            bAnri=Costume>=2;
            bUniform=Costume%2==1;
            Rig->SetAnri(bAnri);
            for (double Turn:{-1.,0.,1.})
            {
                Test.Lock=0.;
                FAnzuDriverInput WheelInput;
                WheelInput.Turn=Turn;
                for (int32 I=0;I<8;++I) { Test.StepPhysics(*this,WheelInput,.12); }
                Item.Place(Test.Lock,0.,0.);
                Test.Driver(*this,1.,.033);
                Test.Camera(*this,WheelInput,1.,.033);
                if (CheckHands(Item,Model,false)) { Checked+=2; }
                Stage();
                Test.View=EAnzuView::Cockpit;
            }
        }
        if (Item.Kind==EAnzuVehicle::Bicycle)
        {
            double MinKnee=999.,MaxKnee=0.,MaxError=0.;
            Test.View=EAnzuView::Chase;
            Test.Speed=610.;
            for (int32 J=0;J<48;++J)
            {
                Item.Pedal=J*UE_DOUBLE_TWO_PI/24.;
                bAnri=J>=24;
                bUniform=!bAnri;
                Rig->SetAnri(bAnri);
                Item.Place(0.,0.,0.);
                Test.Driver(*this,1.,.033);
                for (int32 K:{5,9})
                {
                    const double Side=K==5?-1.:1.;
                    const auto Local=[&](int32 Id){return Grid.InverseTransformPosition(Rig->JointWorld(Id).GetLocation());};
                    const auto Knee=Local(K+1),Foot=Local(K+2),Pedal=Item.PedalPoint(Side);
                    MinKnee=FMath::Min(MinKnee,Knee.Y*Side);
                    MaxKnee=FMath::Max(MaxKnee,Knee.Y*Side);
                    MaxError=FMath::Max(MaxError,FVector::Dist(Foot,Pedal+FVector(-7.5,0.,9.47+7.5*Side*(.105*FMath::Sin(Item.Pedal)-.12*FMath::Cos(Item.Pedal)))));
                    if (J%6==0 && K==9)
                    {
                        UE_LOG(LogTemp,Display,TEXT("PEDAL %d hip=%s knee=%s ankle=%s toe=%s axle=%s"),J,*Local(K).ToString(),*Knee.ToString(),*Foot.ToString(),*Local(K+3).ToString(),*Pedal.ToString());
                    }
                }
            }
            UE_LOG(LogTemp,Display,TEXT("PEDAL knees %.2f to %.2f ankle error %.2fcm"),MinKnee,MaxKnee,MaxError);
            OK=OK && MinKnee>7. && MaxKnee<14. && MaxError<1.;
        }
        bAnri=WasAnri;
        bUniform=WasUniform;
        Rig->SetAnri(bAnri);
        OK=OK && Checked==24;
        Stage();
        Item.Pose=Spawn;
        Test.Speed=821.;
        Test.Lock=.28;
        Test.bAuto=Item.IsCar();
        Test.bObstructed=true;
        FAnzuDriverInput Recover;
        Recover.bRecover=true;
        Test.StepPhysics(*this,Recover,.02);
        const bool Reset=!Test.bAuto && !Test.bObstructed && Test.Speed==0. && Test.Lock==0. && FVector::Dist2D(Spawn.GetLocation(),Item.Pose.GetLocation())>100.;
        UE_LOG(LogTemp,Display,TEXT("RECOVER %s ok=%d distance=%.2fm"),*Model,int32(Reset),.01*FVector::Dist2D(Spawn.GetLocation(),Item.Pose.GetLocation()));
        OK=OK && Reset;
        Stage();
        FAnzuDriverInput Leave;
        Leave.bExit=true;
        Test.Update(*this,Leave,.05f);
        for (int32 I=0;I<78 && Test.Active();++I) { Test.Update(*this,FAnzuDriverInput(),.05f); }
        OK=OK && !Test.Active();
        if (Test.Active()) { Test.Finish(*this); }
        Item.Pose=Spawn;
        Item.Place(0.,0.,0.);
        UE_LOG(LogTemp,Display,TEXT("DYNAMICS %s ok=%d 2s=%.2fkmh stop=%.2fm bend=%.2fdeg boost=%.2fkmh hands=%d"),*Model,int32(OK),Kph,Braking*.01,Bend,Jet,Checked);
        if (!OK) { UE_LOG(LogTemp,Error,TEXT("DRIVE %s dynamic check failed"),*Model); }
        return;
    }
    if (FParse::Param(FCommandLine::Get(),TEXT("DriveSurvey")))
    {
        const int32 Slot=Step-42;
        if (!Test.Cars.IsValidIndex(Slot))
        {
            UE_LOG(LogTemp,Display,TEXT("SURVEY complete"));
            FPlatformMisc::RequestExit(false);
            return;
        }
        auto& Item=Test.Cars[Slot];
        const FTransform Spawn=Item.Pose;
        const FVector Origin=Spawn.GetLocation();
        GetCharacterMovement()->DisableMovement();
        GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Test.Selected=Slot;
        Test.Phase=EAnzuDriveState::Run;
        Test.bObstructed=Test.bAuto=Test.bStopping=Test.bCooling=false;
        Test.Speed=Test.Lock=Test.Nitro=Test.Tilt=Test.Lateral=Test.YawImpulse=Test.Rebound=0.;
        Test.Energy=1.;
        FVector Free=FVector::ZeroVector;
        const bool bFree=Test.GetExit(*this,Free);
        SetActorLocation(Free+FVector(0.,0.,73.5),false,nullptr,ETeleportType::TeleportPhysics);
        const int32 Found=bFree?Test.Find(*this):INDEX_NONE;
        const double Door=Test.DoorSpace(*this);
        const bool Reverse=Test.Advance(*this,-8.,0.,.02);
        Item.Pose=Spawn;
        Item.Distance=0.;
        const bool Forward=Test.Advance(*this,8.,0.,.02);
        Item.Pose=Spawn;
        Item.Distance=0.;
        int32 Duration=600;
        FParse::Value(FCommandLine::Get(),TEXT("DriveTicks="),Duration);
        const int32 Ticks=Item.IsCar()?Duration:Item.Kind==EAnzuVehicle::Chair?40:35;
        for (int32 I=0;I<Ticks;++I)
        {
            FAnzuDriverInput Keys;
            Keys.bAuto=Item.IsCar() && I==0;
            Keys.bBoost=Item.Kind==EAnzuVehicle::Chair;
            Keys.Throttle=Item.IsCar()?0.:1.;
            Test.StepPhysics(*this,Keys,.04);
            if ((Item.IsCar() && !Test.bAuto) || Test.bObstructed) { break; }
        }
        const bool bClear=bFree && Found==Slot && Forward && Reverse && (!Item.HasDoor() || Door>.20);
        const bool bMoving=Item.IsCar()?(Test.bAuto && !Test.bObstructed && Item.Distance>Ticks*8.):
            Item.Distance>(Item.Kind==EAnzuVehicle::Chair?950.:140.);
        if (!bClear || !bMoving)
        {
            UE_LOG(LogTemp,Error,TEXT("DRIVE %d %s parking or route check failed"),Slot,*Item.Model);
        }
        UE_LOG(LogTemp,Display,TEXT("SURVEY %d %s found=%d exit=%d door=%.2f fwd=%d rev=%d dist=%.2f speed=%.1f start=%.2f,%.2f end=%.2f,%.2f yaw=%.1f"),
            Slot,*Item.Model,Found,int32(bFree),Door,int32(Forward),int32(Reverse),Item.Distance*.01,Test.Speed*.036,
            Origin.X*.01,Origin.Y*.01,Item.Pose.GetLocation().X*.01,Item.Pose.GetLocation().Y*.01,Item.Pose.Rotator().Yaw);
        Item.Pose=Spawn;
        Item.Distance=Item.Pedal=0.;
        Test.Selected=INDEX_NONE;
        Test.Phase=EAnzuDriveState::Walk;
        return;
    }
    int32 Offset=42;
    if (FParse::Param(FCommandLine::Get(),TEXT("DriveDistrict")))
    {
        struct FShot { FVector Point,Focus; double Lens; const TCHAR* File; };
        const FShot Visits[]={
            {{-1976.,-28211.,-590.},{-1321.,-28081.,-532.},83.,TEXT("Postal_front")},
            {{-2032.,-28995.,-606.},{-1057.,-28075.,-294.},78.,TEXT("Postal_corner")},
            {{-1790.,-29179.,-628.},{-1784.,-27245.,-421.},68.,TEXT("Postal_slope")},
            {{-1371.,-29171.,-545.},{-2226.,-28134.,-736.},74.,TEXT("Postal_parking")},
            {{-1732.,-28212.,-619.},{-1330.,-28207.,-543.},92.,TEXT("Postal_entry")}
        };
        const int32 Place=(Step-42)/23;
        Offset+=UE_ARRAY_COUNT(Visits)*23;
        if (Step<Offset)
        {
            const auto& Stop=Visits[Place];
            View->SetWorldLocationAndRotation(Stop.Point,(Stop.Focus-Stop.Point).Rotation());
            View->SetFieldOfView(Stop.Lens);
            if ((Step-42)%23==22)
            {
                const FString Path=FPaths::ProjectSavedDir()/TEXT("Review/Drive")/(FString(Stop.File)+TEXT(".png"));
                FScreenshotRequest::RequestScreenshot(Path,true,false);
            }
            return;
        }
    }
    bool bStudio=FParse::Param(FCommandLine::Get(),TEXT("DriveStudio"));
    bool bEntrance=FParse::Param(FCommandLine::Get(),TEXT("DriveEntry"));
    if (bStudio && bEntrance)
    {
        const int32 End=Offset+int32(UE_ARRAY_COUNT(Cases))*46;
        bStudio=Step<End;
        bEntrance=!bStudio;
        if (bEntrance) { Offset=End; }
    }
    const bool Cabin=FParse::Param(FCommandLine::Get(),TEXT("DriveCabin"));
    const int32 Frames=Cabin?72:bStudio?46:bEntrance?225:220;
    int32 First=0,Limit=UE_ARRAY_COUNT(Cases);
    FParse::Value(FCommandLine::Get(),TEXT("DriveFirst="),First);
    FParse::Value(FCommandLine::Get(),TEXT("DriveCount="),Limit);
    if (bEntrance && FParse::Param(FCommandLine::Get(),TEXT("DriveStudio"))) { Limit=2; }
    const int32 Batch=(Step-Offset)/Frames;
    const int32 Index=Batch+First;
    const int32 Raw=(Step-Offset)%Frames;
    const int32 Time=Cabin || bEntrance || FParse::Param(FCommandLine::Get(),TEXT("DrivePedals")) || FParse::Param(FCommandLine::Get(),TEXT("DriveFit"))?
        Raw:Raw<54?Raw:Raw<86?54:Raw<149?Raw-32:Raw<181?117:Raw-64;
    if (Index<0 || Index>=int32(UE_ARRAY_COUNT(Cases)) || Batch>=Limit)
    {
        UE_LOG(LogTemp,Display,TEXT("DRIVE review complete"));
        FPlatformMisc::RequestExit(false);
        return;
    }
    const FString Key=Cases[Index];
    const int32 Id=Test.Cars.IndexOfByPredicate([&](const FAnzuVehicle& V){return V.Model==Key || V.Wrap==Key;});
    if (Id==INDEX_NONE)
    {
        UE_LOG(LogTemp,Error,TEXT("DRIVE missing %s"),*Key);
        FPlatformMisc::RequestExit(false);
        return;
    }
    auto& V=Test.Cars[Id];
    const auto Image=[&](const TCHAR* Label)
    {
        const FString Path=FPaths::ProjectSavedDir()/TEXT("Review/Drive")/(Key+TEXT("_")+Label+TEXT(".png"));
        FScreenshotRequest::RequestScreenshot(Path,true,false);
    };
    const auto Camera=[&](FVector A,FVector B,double FOV)
    {
        const auto Basis=V.Frame->GetComponentTransform();
        const auto Eye=Basis.TransformPosition(A),Target=Basis.TransformPosition(B);
        View->SetWorldLocationAndRotation(Eye,(Target-Eye).Rotation());
        View->SetFieldOfView(FOV);
    };
    const bool bBike=V.Kind==EAnzuVehicle::Bicycle;
    const bool bRace=V.Kind==EAnzuVehicle::Formula;
    if (Time==0)
    {
        if (Test.Active()) { Test.Finish(*this); }
        View->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
        bAnri=Index>=6;
        bUniform=Index==1 || Index==4 || Index==8 || Index==9;
        Rig->SetAnri(bAnri);
        bHiddenUI=true;
        Figure->SetVisibility(false);
        GetCharacterMovement()->DisableMovement();
        SetActorLocation(V.Pose.TransformPosition({0.,V.Size.Y*.5+74.,74.}),false,nullptr,ETeleportType::TeleportPhysics);
    }
    if (Cabin)
    {
        if (Time==0)
        {
            Test.Selected=Id;
            Test.Phase=EAnzuDriveState::Run;
            Test.Transfer=1.;
            Test.View=EAnzuView::Cockpit;
            Test.Gaze=Test.Lock=Test.Speed=Test.Pitch=Test.Age=Test.Opening=0.;
            Test.GasPress=Test.BrakePress=0.;
            Test.Outside=V.Pose.GetLocation();
            Test.bAuto=Test.bStopping=false;
            Figure->SetVisibility(true);
            SetHour(14.);
        }
        if (Time==11) { Test.Pitch=bBike?-43.:-53.; }
        if (Time==21) { Test.Pitch=0.; SetHour(22.); }
        Test.Update(*this,FAnzuDriverInput{},1.f/60.f);
        if (Time==10)
        {
            Image(TEXT("forward"));
            CheckHands(V,Key,true);
        }
        if (Time==20)
        {
            Image(TEXT("lap"));
            if (V.IsCar())
            {
                const FVector At=V.Frame->GetComponentTransform().TransformPosition(V.Accelerator);
                const FVector Sole=Figure->GetComponentTransform().InverseTransformPosition(At);
                double Nearest=1.e6;
                for (int32 Section=0;Section<Figure->GetNumSections();++Section)
                {
                    if (!Figure->IsMeshSectionVisible(Section)) { continue; }
                    const auto* BodySection=Figure->GetProcMeshSection(Section);
                    if (!BodySection) { continue; }
                    for (const auto& Vertex:BodySection->ProcVertexBuffer)
                    {
                        const FVector Gap=Vertex.Position-Sole;
                        if (FMath::Abs(Gap.Z)<6.8 && FMath::Abs(Gap.Y)<3.35)
                            Nearest=FMath::Min(Nearest,FMath::Abs(Gap.X));
                    }
                }
                UE_LOG(LogTemp,Display,TEXT("DRIVE %s throttle surface gap=%.2f cm"),*Key,Nearest);
            }
        }
        if (Time==70) { Image(TEXT("night")); }
        return;
    }
    if (FParse::Param(FCommandLine::Get(),TEXT("DriveFit")))
    {
        static FTransform FitOrigin;
        if (Time==0) { FitOrigin=V.Pose; }
        if (Time==0)
        {
            bAnri=false;
            bUniform=false;
            Rig->SetAnri(false);
            Test.Selected=Id;
            Test.Phase=EAnzuDriveState::Run;
            Test.View=EAnzuView::Chase;
            Test.Outside=V.Pose.GetLocation();
            Test.Speed=0.;
            V.Pose=FTransform(FRotator(0.,179.,0.),FVector(38.,-5940.,-79.6));
            Figure->SetVisibility(true);
        }
        const int32 J=Time/13;
        if (J>=6)
        {
            if (Time==78)
            {
                V.Pose=FitOrigin;
                V.Place(0.,0.,0.);
                Test.Phase=EAnzuDriveState::Walk;
                Test.Selected=INDEX_NONE;
            }
            return;
        }
        bUniform=J==5;
        V.Pedal=UE_DOUBLE_PI*.5;
        V.Place(0.,0.,0.);
        Test.Driver(*this,1.,1./60.);
        const double Z=V.Seat.Z+18.;
        const FVector Shots[]={{244.,0.,Z+29.},{191.,179.,Z+45.},{0.,227.,Z+13.},{-200.,138.,Z+7.},{-238.,0.,Z+21.},{203.,162.,Z+18.}};
        Camera(Shots[J],{0.,0.,Z},64.);
        if (Time%13==12) { Image(*FString::Printf(TEXT("fit%d"),J)); }
        return;
    }
    if (bBike && FParse::Param(FCommandLine::Get(),TEXT("DrivePedals")))
    {
        if (Time==0)
        {
            bUniform=true;
            Test.Selected=Id;
            Test.Phase=EAnzuDriveState::Run;
            Test.View=EAnzuView::Chase;
            Test.Outside=V.Pose.GetLocation();
            Test.Speed=540.;
            V.Pose=FTransform(FRotator(0.,179.,0.),FVector(38.,-5940.,-79.6));
            Figure->SetVisibility(true);
        }
        const int32 J=Time/6;
        V.Pedal=J%8*UE_DOUBLE_TWO_PI/8.;
        V.Place(0.,0.,0.);
        Test.Driver(*this,1.,1./30.);
        if (J<8) { Camera({333.,26.,88.},{-5.,0.,85.},51.); }
        else if (J<16) { Camera({-1.,308.,83.},{-3.,0.,85.},54.); }
        else { Camera({235.,217.,119.},{-3.,0.,85.},56.); }
        if (Time%6==5 && J<24) { Image(*FString::Printf(TEXT("pedal%d"),J)); }
        return;
    }
    if (bEntrance)
    {
        static FTransform Original;
        if (Time==0)
        {
            Original=V.Pose;
            V.Pose=FTransform(FRotator(0.,179.,0.),FVector(38.,-5940.,-79.6));
            V.Place(0.,0.,0.);
            const double Side=bRace && Key==TEXT("RB22")?-1.:1.;
            Test.Selected=Id;
            Test.Phase=EAnzuDriveState::Board;
            Test.View=EAnzuView::Chase;
            Test.Outside=V.Pose.TransformPosition({V.Seat.X,Side*(V.Size.Y*.5+56.),0.});
            Test.OutsideHeading=V.Pose.Rotator().Yaw+180.f-90.f*Side;
            Test.DoorLimit=Test.DoorSpace(*this);
            Test.Speed=Test.Lock=Test.Tilt=Test.Lateral=Test.YawImpulse=Test.Age=Test.Transfer=0.;
            Test.OnFoot=View->GetComponentTransform();
            Figure->SetVisibility(true);
        }
        if (Time<108) { Test.Update(*this,FAnzuDriverInput(),1.f/30.f); }
        if (Time==108)
        {
            Test.Phase=EAnzuDriveState::Leave;
            Test.Age=0.;
            Test.LeaveView=View->GetComponentTransform();
        }
        if (Time>=108 && Test.Active()) { Test.Update(*this,FAnzuDriverInput(),1.f/30.f); }
        if (Time<108)
        {
            const double Y=bRace && Key==TEXT("RB22")?-1.:1.;
            Camera({159.,387.*Y,bRace?211.:168.},{V.Seat.X,61.*Y,bRace?99.:77.},54.);
        }
        const int32 T=Time%108;
        if (T%8==4 && Test.Active())
        {
            Image(*FString::Printf(TEXT("%s%d"),Time<108?TEXT("in"):TEXT("out"),T/8));
        }
        if (Time==224) { V.Pose=Original; V.Place(0.,0.,0.); }
        return;
    }
    if (bStudio)
    {
        const double L=V.Size.X,H=V.Size.Z;
        if (Time==0)
        {
            V.Frame->SetWorldLocationAndRotation(FVector(38.,-5940.,-79.6),FRotator(0.,179.,0.));
        }
        if (Time<12)
        {
            Camera({L*1.026,-L*.695,H*1.65},{0,0,H*.45},54.);
            if (Time==11) { Image(TEXT("front")); }
        }
        else if (Time<23)
        {
            Camera({-L*1.02,L*.686,H*1.86},{0.,0.,H*.43},54.);
            if (Time==22) { Image(TEXT("back")); }
        }
        else if (Time<34)
        {
            Camera({0.,L*.942,H*.796},{0.,0.,H*.51},65.);
            if (Time==33) { Image(TEXT("profile")); }
        }
        else if (Time<45)
        {
            Camera({0.,L*.08,L*1.526+H},{0.,0.,H*.53},40.);
            if (Time==44) { Image(TEXT("roof")); }
        }
        else { V.Place(0.,0.,0.); }
        return;
    }
    if (Time<30)
    {
        const double L=V.Size.X;
        if (Time<12)
        {
            Camera({L*.94,-L*.59,V.Size.Z*1.19},{0,0,V.Size.Z*.45},62.);
            if (Time==11) { Image(TEXT("nose")); }
        }
        else if (Time<22)
        {
            Camera({-L*.81,L*.67,V.Size.Z*1.65},{0.,0.,V.Size.Z*.43},65.);
            if (Time==21) { Image(TEXT("tail")); }
        }
        else
        {
            if (bBike) { Camera({-54.,-124.,48.},{-54.,0.,33.},48.); }
            else { Camera({0.,L*.947,V.Size.Z*.676},{0.,0.,V.Size.Z*.5},63.); }
            if (Time==29) { Image(TEXT("side")); }
        }
        return;
    }
    if (Time==30)
    {
        Figure->SetVisibility(true);
        GetCharacterMovement()->SetMovementMode(MOVE_Walking);
        Test.Selected=Id;
        FVector Point=V.Pose.TransformPosition({V.Seat.X,V.Size.Y*.5+62.,0.});
        const bool bFree=Test.GetExit(*this,Point);
        Test.Selected=INDEX_NONE;
        SetActorLocation(Point+FVector(0,0,GetCapsuleComponent()->GetScaledCapsuleHalfHeight()),false,nullptr,ETeleportType::TeleportPhysics);
        Heading=V.Pose.Rotator().Yaw+90.f;
        Interact();
        UE_LOG(LogTemp,Display,TEXT("DRIVE %s board target=%d found=%d space=%d door=%.2f foot=%s"),
            *Key,Id,Test.Selected,int32(bFree),Test.DoorLimit,*Point.ToString());
        if (Test.Selected!=Id)
        {
            UE_LOG(LogTemp,Error,TEXT("DRIVE %s failed to board"),*Key);
            return;
        }
    }
    if (Time==155)
    {
        UE_LOG(LogTemp,Display,TEXT("DRIVE %s exited=%d distance=%.1f"),*Key,int32(!Test.Active()),V.Distance);
        if (Test.Active()) { Test.Finish(*this); }
        return;
    }
    if (!Test.Active()) { return; }
    FAnzuDriverInput Input;
    Input.bView=Time==57 || Time==87 || Time==99;
    Input.Turn=Time>=67 && Time<80?(V.Kind==EAnzuVehicle::Chair?-.94:.995):0.;
    Input.bAuto=Time==81 && V.IsCar();
    Input.bBoost=Time>79 && Time<106 && V.Kind==EAnzuVehicle::Chair;
    Input.Throttle=Time>79 && Time<106 && bBike?1.:0.;
    Input.bExit=Time==114;
    bHiddenUI=Time<80;
    Test.Update(*this,Input,Time<56 || Time>=114?.0667f:1.f/30.f);
    if (Time==(bRace?51:V.HasDoor()?47:38)) { Image(TEXT("board")); }
    if (Time==56) { Image(TEXT("chase")); }
    if (Time==66 || Time==79)
    {
        Image(Time==66?TEXT("hands"):TEXT("lock"));
        if (!CheckHands(V,Key,true)) { UE_LOG(LogTemp,Error,TEXT("DRIVE %s cockpit pose missing"),*Key); }
    }
    if (Time==97) { Image(TEXT("rider")); }
    if (Time==105)
    {
        Image(TEXT("motion"));
        if (Test.View==EAnzuView::Chase)
        {
            const FVector Eye=View->GetComponentLocation();
            const FVector Look=V.Pose.TransformPosition({0.,0.,V.Size.Z*.67});
            for (const auto& Bush:Test.CameraHedges)
            {
                if (FMath::LineBoxIntersection(Bush,Eye,Look,Look-Eye))
                {
                    UE_LOG(LogTemp,Error,TEXT("DRIVE %s hedge between camera and vehicle at %s"),*Key,*Eye.ToString());
                }
            }
        }
        UE_LOG(LogTemp,Display,TEXT("DRIVE %s speed=%.1f blocked=%d auto=%d nitro=%.2f distance=%.1f"),
            *Key,Test.Speed,int32(Test.bObstructed),int32(Test.bAuto),Test.Nitro,V.Distance);
    }
}
#endif
