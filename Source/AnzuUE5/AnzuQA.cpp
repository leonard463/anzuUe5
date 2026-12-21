#include "AnzuGameMode.h"
#include "AnzuVending.h"
#include "AnzuDistrict.h"
#include "AnzuEffects.h"
#include "AnzuMenu.h"
#include "AnzuRest.h"
#include "AnzuRig.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/WorldSettings.h"
#include "Engine/World.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"
#include "UnrealClient.h"

#if !UE_BUILD_SHIPPING
int32 FAnzuRig::CheckSkirt(int32 Pass,int32 Frame) const
{
    struct FTriangle
    {
        FVector P[3];
        FBox Bounds;
        FVector Rest;
    };
    auto Triangles=[&](bool bLeg,auto Visit)
    {
        for (int32 Id=0;Id<Pieces.Num();++Id)
        {
            const auto& Piece=Pieces[Id];
            const int32 Tag=Piece.Tag;
            const bool bMatch=bLeg?(Tag==1 || Tag==12 || Tag==25):(Tag==8 || Tag==10 || Tag==15 || Tag==23 || Tag==21);
            if (!bMatch || !Body->IsMeshSectionVisible(Id)) { continue; }
            const auto* Section=Body->GetProcMeshSection(Id);
            const auto& Index=Section->ProcIndexBuffer;
            for (int32 I=0;I+2<Index.Num();I+=3)
            {
                FTriangle Tri;
                Tri.Bounds.Init();
                Tri.Rest=FVector::ZeroVector;
                for (int32 J=0;J<3;++J)
                {
                    const int32 Row=Index[I+J];
                    Tri.P[J]=Section->ProcVertexBuffer[Row].Position;
                    Tri.Bounds+=Tri.P[J];
                    Tri.Rest+=Piece.Shape.Vertices[Piece.Original(Row)].Position()/3.;
                }
                const bool bForearm=Tri.Rest.Z>87. && FMath::Abs(Tri.Rest.Y)>30. && FMath::Abs(Tri.Rest.Y)<39.f;
                if (bLeg?((Tri.Rest.Z<86. && Tri.Rest.Z>14.) || bForearm):(((Tag==21 || Tag==8) && bForearm) || (Tag!=21 && Tri.Rest.Z<98.)))
                {
                    Visit(Tri);
                }
            }
        }
    };
    auto Cells=[](const FBox& Box,auto Visit)
    {
        auto Cell=[](FVector P) { return FIntVector(FMath::FloorToInt(P.X/5.),FMath::FloorToInt(P.Y/5.),FMath::FloorToInt(P.Z/5.)); };
        const FIntVector Min=Cell(Box.Min),Max=Cell(Box.Max);
        for (int32 Z=Min.Z;Z<=Max.Z;++Z)
        {
            for (int32 Y=Min.Y;Y<=Max.Y;++Y)
            {
                for (int32 X=Min.X;X<=Max.X;++X)
                {
                    if (Visit(FIntVector(X,Y,Z))) { return; }
                }
            }
        }
    };
    TArray<FTriangle> Skin;
    TMap<FIntVector,TArray<int32>> Grid;
    Triangles(true,[&](const FTriangle& T)
    {
        const int32 Id=Skin.Add(T);
        Cells(T.Bounds,[&](FIntVector Key){ Grid.FindOrAdd(Key).Add(Id); return false; });
    });
    auto Cuts=[](const FTriangle& A,const FTriangle& B)
    {
        FVector Hit,Normal;
        for (int32 J=0;J<3;++J)
        {
            if (FMath::SegmentTriangleIntersection(A.P[J],A.P[(J+1)%3],B.P[0],B.P[1],B.P[2],Hit,Normal))
            {
                return true;
            }
        }
        return false;
    };
    int32 Count=0;
    FBox Legs(ForceInit),Dress(ForceInit);
    Triangles(false,[&](const FTriangle& T)
    {
        Cells(T.Bounds,[&](FIntVector Key)
        {
            if (const auto* Bucket=Grid.Find(Key))
            {
                for (int32 Id:*Bucket)
                {
                    const auto& Other=Skin[Id];
                    if (T.Bounds.Intersect(Other.Bounds) && (Cuts(T,Other) || Cuts(Other,T)))
                    {
                        ++Count;
                        Legs+=Other.Rest;
                        Dress+=T.Rest;
                        return true;
                    }
                }
            }
            return false;
        });
    });
    if (Count)
    {
        UE_LOG(LogTemp,Warning,TEXT("Hem %d %d n=%d legs %s / %s skirt %s / %s"),Pass,Frame,Count,*Legs.Min.ToString(),*Legs.Max.ToString(),*Dress.Min.ToString(),*Dress.Max.ToString());
    }
    return Count;
}
#endif

void AAnzuWalker::VendingReview(int32 Step)
{
#if !UE_BUILD_SHIPPING
    static int32 Hero=0;
    static int32 Failed=0;
    static int32 Count=0;
    auto Test=[&](bool Good,const TCHAR* Label)
    {
        Count++;
        if (!Good) { ++Failed; UE_LOG(LogTemp,Warning,TEXT("Vend FAIL %s step %d"),Label,Step); }
    };
    auto CheckKick=[&](const FTransform& Base,int32 Index,bool bImpact,bool bStraight=true)
    {
        const FVector Hip=Base.InverseTransformPosition(Rig->JointWorld(9).GetLocation());
        const FVector Knee=Base.InverseTransformPosition(Rig->JointWorld(10).GetLocation());
        const FVector Foot=Base.InverseTransformPosition(Rig->JointWorld(11).GetLocation());
        const FVector A=Hip-Knee,B=Foot-Knee;
        const double Angle=FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(A.GetSafeNormal().Dot(B.GetSafeNormal()),-1.,1.)));
        const double Bow=FVector::CrossProduct(Knee-Hip,(Foot-Hip).GetSafeNormal()).Size();
        const FTransform BodySpace=Figure->GetComponentTransform().GetRelativeTransform(Base);
        const FVector Ankle=BodySpace.InverseTransformPosition(Foot);
        double Gap=100.;
        for (int32 Id=0;Id<Figure->GetNumSections();++Id)
        {
            const auto* Section=Figure->GetProcMeshSection(Id);
            if (!Section || !Section->bSectionVisible) continue;
            for (const auto& Vertex:Section->ProcVertexBuffer)
            {
                if ((Vertex.Position-Ankle).SizeSquared()>24.*24.) continue;
                Gap=FMath::Min(Gap,BodySpace.TransformPosition(Vertex.Position).X-50.3);
            }
        }
        UE_LOG(LogTemp,Display,TEXT("Vend kick %d t=%.3f knee=%.3f bow=%.4f gap=%.3f height=%.2f"),Index,Vending->Age,Angle,Bow,Gap,Foot.Z);
        Test(Gap>=-.03,TEXT("foot swept clear"));
        if (bStraight)
        {
            Test(Vending->Active() && Angle>179.8 && Bow<.06,TEXT("straight leg"));
        }
        Test(FMath::Abs(A.Size()-36.623)<.02 && FMath::Abs(B.Size()-35.330)<.02,TEXT("leg length"));
        if (bImpact)
        {
            Test(FMath::Abs(Gap)<.1,TEXT("shoe contact"));
            Test(Foot.Z-Hip.Z>14. && FMath::Abs(Foot.Y-10.)<.25,TEXT("strike height and lane"));
        }
    };
    const auto& Stations=Vending->Stations;
    auto Put=[&](const FTransform& Frame)
    {
        Vending->End();
        GetCharacterMovement()->StopMovementImmediately();
        SetActorLocation(Frame.TransformPosition(FVector(113,6,76)),false,nullptr,ETeleportType::TeleportPhysics);
        Heading=Frame.Rotator().Yaw;
    };
    if (Step==0)
    {
        Test(Stations.Num()==13,TEXT("station count"));
        if (Stations.IsEmpty()) { FPlatformMisc::RequestExit(false); return; }
        double Best=DBL_MAX;
        for (int32 I=0;I<Stations.Num();++I)
        {
            const auto& B=Stations[I].Base;
            const double D=FVector::Dist(B.GetLocation(),FVector(-2517,-6537,-76));
            if (D<Best) { Best=D; Hero=I; }
            Test(Vending->Find(B.TransformPosition(FVector(108,0,0)))==I,TEXT("front"));
            Test(Vending->Find(B.TransformPosition(FVector(-106,0,0)))!=I,TEXT("back"));
            UE_LOG(LogTemp,Display,TEXT("Vend unit %d %s"),I,*B.ToHumanReadableString());
        }
    }
    const int32 Lead=Stations.Num()*25;
    if (Step<Lead)
    {
        const int32 Id=Step/25;
        const int32 Trial=Step%25;
        if (Trial==0)
        {
            Put(Stations[Id].Base);
            bAnri=false;
            bUniform=true;
            Rig->SetAnri(false);
        }
        if (Trial==5)
        {
            Interact();
            Test(Vending->Selected==Id,TEXT("use"));
            UE_LOG(LogTemp,Display,TEXT("Vend approach %d feet %s"),Id,*Stations[Id].Base.InverseTransformPosition(Feet()).ToString());
        }
        if (Trial==6) Vending->Age=.55f;
        if (Trial==11) Vending->Age=1.f;
        if (Trial==12)
        {
            CheckKick(Stations[Id].Base,Id,true);
            Vending->Age=1.97f;
        }
        if (Trial==17) Vending->Age=2.47f;
        if (Trial==18)
        {
            UE_LOG(LogTemp,Display,TEXT("Vend tray %d gap %.2f feet %s"),Id,Vending->GripGap,*Stations[Id].Base.InverseTransformPosition(Feet()).ToString());
            Test(Vending->Active() && Vending->GripGap<.9f,TEXT("tray reach"));
        }
        if (Trial==22) Vending->End();
        if (Trial==23) Test(!Vending->Can->IsVisible(),TEXT("cancel"));
        return;
    }
    const auto& Base=Stations[Hero].Base;
    const int32 Pass=(Step-Lead)/278;
    const int32 K=(Step-Lead)%278;
    if (Pass>=6)
    {
        UE_LOG(LogTemp,Display,TEXT("Vend review checks %d failed %d"),Count,Failed);
        FPlatformMisc::RequestExit(false);
        return;
    }
    if (K==0)
    {
        Put(Base);
        bNoShoes=Pass>=4;
        bAnri=Pass==1 || Pass==3;
        bUniform=Pass==1 || Pass==2 || Pass==5;
        Rig->SetAnri(bAnri);
        bHiddenUI=false;
        Pitch=-8;
        Yaw=Base.Rotator().Yaw+177;
        Range=198;
    }
    if (K==36) { Interact(); bHiddenUI=true; }
    if (K>=36 && K<=258)
    {
        Test(Vending->Active(),TEXT("playback"));
        if (K==37 || K==89 || K==134 || K==204)
        {
            Yaw=Base.Rotator().Yaw+(Pass<2?(K==37?108:K==89?98:K==134?219:253):(K==37?-103:K==89?-93:K==134?177:196));
            Range=K==37?(Pass>=4?220:197):K==89?145:K==134?155:108;
            Pitch=K==37?(Pass>=4?-8:-11):K==89?-9:K==134?3:12;
            if (K==37 && Pass>=4) Yaw=Base.Rotator().Yaw+(Pass==4?143.f:-57.f);
        }
        if (K==38 || K==90 || K==135 || K==205)
        {
            Test(FMath::IsNearlyEqual(float(Boom->TargetArmLength),Range,.2f) &&
                FMath::Abs(FMath::FindDeltaAngleDegrees(Yaw,float(Boom->GetComponentRotation().Yaw)))<.2f &&
                FMath::Abs(FMath::FindDeltaAngleDegrees(Pitch,float(Boom->GetComponentRotation().Pitch)))<.2f,TEXT("camera orbit"));
        }
    }
    const bool bKickSample=!bAnri && K>=48 && K<=87;
    if (bKickSample)
    {
        CheckKick(Base,100+Pass,K>=66 && K<=68,K>=66 && K<=68);
        Test(Rig->CheckSkirt(Pass,K)==0,TEXT("clothing against limbs"));
    }
    if (K==111 || K==218)
    {
        UE_LOG(LogTemp,Display,TEXT("Vend contact %d k=%d gap %.2f"),Pass,K,Vending->GripGap);
        Test(Vending->GripGap<.9f,TEXT("hand contact"));
    }
    if (K==272)
    {
        Test(!Vending->Active() && !Vending->Can->IsVisible() && GetCharacterMovement()->IsMovingOnGround(),TEXT("finish"));
        return;
    }
    if (bKickSample || (Pass<4 && (K==31 || K==60 || K==66 || K==68 || K==80 || K==85 || K==111 || K==122 || K==132 || K==157 || K==191 || K==218 || K==242)) || K==67)
    {
        const FString File=FPaths::ProjectSavedDir()/TEXT("Review")/FString::Printf(TEXT("Vend%d_%03d.png"),Pass,K);
        FScreenshotRequest::RequestScreenshot(File,true,false);
        UE_LOG(LogTemp,Display,TEXT("Vend %d %d time %.2f feet %s wrist %s can %s foot %s"),Pass,K,Vending->Age,
            *Base.InverseTransformPosition(Feet()).ToString(),*Base.InverseTransformPosition(Rig->JointWorld(237).GetLocation()).ToString(),
            *Base.InverseTransformPosition(Vending->Can->GetComponentLocation()).ToString(),*Base.InverseTransformPosition(Rig->JointWorld(11).GetLocation()).ToString());
    }
#endif
}

void AAnzuWalker::StoryReview(int32 Step)
{
#if !UE_BUILD_SHIPPING
    static double Elapsed=0.;
    static int32 Frame=0;
    const int32 Start=FParse::Param(FCommandLine::Get(),TEXT("AnzuControls"))?2610:0;
    if (!Step) { Elapsed=0.; Frame=0; }
    else Elapsed+=GetWorld()->GetDeltaSeconds();
    if (Elapsed*30.<Frame) return;
    Step=Frame++;
    StoryReviewStep(Start+Step);
    while (Frame<=Elapsed*30. && Frame+Start<=2940) StoryReviewStep(Start+Frame++);
#endif
}

void AAnzuWalker::StoryReviewStep(int32 Step)
{
#if !UE_BUILD_SHIPPING
    static int32 Passed=0,Failed=0;
    auto Verify = [Step](const TCHAR* Name, bool bOK)
    {
        if (bOK)
        {
            ++Passed;
            UE_LOG(LogTemp, Display, TEXT("Anzu story PASS %s frame=%d"), Name, Step);
        }
        else
        {
            ++Failed;
            UE_LOG(LogTemp, Warning, TEXT("Anzu story FAIL %s frame=%d"), Name, Step);
        }
    };
    auto Capture = [&](const TCHAR* Name)
    {
        const FString File = FPaths::ProjectSavedDir() / TEXT("Review") / (FString(Name) + TEXT(".png"));
        UE_LOG(LogTemp, Display, TEXT("Anzu review %s frame=%d feet=%s eye=%s action=%s light=%d"),
            Name, Step, *Feet().ToString(), *View->GetComponentLocation().ToString(), *Rest->Activity().ToString(), Lighting);
        FScreenshotRequest::RequestScreenshot(File, true, false);
    };
    auto Lens = [&](FVector Eye, FVector Target, float Vertical)
    {
        View->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
        View->SetWorldLocationAndRotation(Eye, (Target - Eye).Rotation());
        Zoom = Vertical;
        View->SetFieldOfView(2.f * FMath::RadiansToDegrees(FMath::Atan(FMath::Tan(FMath::DegreesToRadians(.5f * Vertical)) * 16.f / 9.f)));
    };
    auto Stand = [&](FVector Ground, float Facing)
    {
        ClearPose();
        GetCharacterMovement()->StopMovementImmediately();
        SetActorLocation(Ground + FVector(0,0,75), false, nullptr, ETeleportType::TeleportPhysics);
        Heading = Facing;
        Figure->SetVisibility(true);
        UpdateView();
    };
    const FVector ChairSpot(-7671.56,-32241.42,-641.4);
    const FVector Bedside(-7285.61,-32035.68,-210.4);

    const FVector ParkSpawn(204,-816,-84);
    static FVector AirStart;
    auto Spine=[&](){ return Rig->JointWorld(127).GetLocation()-Rig->JointWorld(4).GetLocation(); };

    if (Step >= 116 && Step < 206)
    {
        static const TCHAR* const Pages[] = {
            TEXT("Menu"), TEXT("Travel"), TEXT("Save"), TEXT("Load"), TEXT("Config"),
            TEXT("Sound"), TEXT("Help"), TEXT("Expression"), TEXT("Pose")
        };
        const TCHAR* Page = Pages[(Step - 116) / 10];
        if ((Step - 116) % 10 == 0) { Menu->TestOpen(Page); }
        if ((Step - 116) % 10 == 7)
        {
            Verify(Page, Menu->Active() && !Menu->InTitle());
            Capture(Page);
        }
        return;
    }

    switch (Step)
    {
    case 0:
        Passed = Failed = 0;
        Menu->TestOpen(TEXT("Title"));
        break;
    case 10:
        Verify(TEXT("Title"), Menu->Active() && Menu->InTitle());
        Capture(TEXT("Title"));
        break;
    case 13:
        Menu->TestOpen(TEXT("Extra"));
        break;
    case 21:
        Capture(TEXT("Extra"));
        break;
    case 24:
        Menu->TestOpen(TEXT("Walk"));
        Menu->Weather = Lighting = 0;
        bUniform = bNoShoes = false;
        Figure->SetVisibility(true);
        Command(TEXT("visit"));
        break;
    case 82:
        Verify(TEXT("Extra character"), bVisiting && !Menu->Active() && Figure->IsVisible() && !bSeaside);
        Capture(TEXT("Visit"));
        break;
    case 84:
        Zone = 1;
        Reaction = 0;
        break;
    case 102:
        Verify(TEXT("Head reaction"), bVisiting && Zone == 1 && Reaction > 0);
        Capture(TEXT("HeadReaction"));
        break;
    case 106:
        bVisiting = bForceVisit = false;
        Zone = 0;
        Reaction = -1;
        Rig->React(0,-1);
        View->AttachToComponent(Boom, FAttachmentTransformRules::SnapToTargetNotIncludingScale, USpringArmComponent::SocketName);
        View->SetFieldOfView(84);
        Stand(ParkSpawn, 88.15f);
        Menu->TestOpen(TEXT("Walk"));
        break;
    case 110:
    {
        const auto Record = Snapshot();
        const FVector Here = Feet();
        bUniform = true;
        Restore(Record);
        Verify(TEXT("Snapshot restore in memory"), !bUniform && !bSeaside && FVector::Dist(Feet(), Here) < 3.);
        break;
    }
    case 206:
        Menu->TestOpen(TEXT("Walk"));
        break;
    case 249:
        Verify(TEXT("Daylight park"), !bSeaside && !bNight && Lighting == 0 && !Menu->Active());
        Capture(TEXT("ParkDay"));
        break;
    case 252:
        Lens({474,-683,108}, {440,-1680,209}, 46);
        ShowCard(false);
        break;
    case 275:
        Verify(TEXT("Memory above fountain"), Effects->Card >= 0 && !Effects->bFortune &&
            Effects->Paper->IsVisible() && Effects->Paper->GetNumSections() > 0 &&
            Effects->Paper->GetComponentLocation().Equals(FVector(440,-1680,425.4), 1.));
        Capture(TEXT("FountainMemory"));
        break;
    case 278:
        ShowCard(true);
        Verify(TEXT("Fortune replaces memory"), Effects->Card >= 0 && Effects->bFortune);
        break;
    case 349:
        Verify(TEXT("Fortune settled on fountain"), Effects->bFortune && Effects->Card >= 2.f &&
            Effects->Last == Effects->Image && Effects->Paper->IsVisible() &&
            Effects->Paper->GetComponentLocation().Equals(FVector(440,-1680,425.4), 1.));
        Capture(TEXT("FountainFortune"));
        break;
    case 352:
        ShowCard(false);
        Verify(TEXT("Memory replaces fortune"), Effects->Card >= 0 && !Effects->bFortune);
        break;
    case 355:
        SwitchPhoto(true);
        Lens({-2610,-1230,74.4}, {-5590,-1790,1026.4}, 49);
        break;
    case 385:
        Shutter();
        break;
    case 389:
        Lens({-5564,-1570,297.4}, {-8017,-1689,485.4}, 38);
        break;
    case 430:
        Shutter();
        break;
    case 434:
        Lens({-2615,-2126,52.4}, {-3195,-2591,129.4}, 50);
        break;
    case 478:
        Shutter();
        break;
    case 483:
        Verify(TEXT("Photo output"), FPaths::FileExists(FPaths::ProjectSavedDir() / TEXT("Review/Capture.png")));
        SwitchPhoto(false);
        Menu->TestOpen(TEXT("Map"));
        break;
    case 490:
        Capture(TEXT("AlbumMap"));
        break;
    case 494:
        Menu->TestOpen(TEXT("Album"));
        break;
    case 506:
        Capture(TEXT("Album"));
        break;
    case 510:
        Menu->TestOpen(TEXT("Walk"));
        Stand({-3070,-2630,-78}, -125);
        Lens({-2825,-2460,71}, {-3070,-2630,21}, 42);
        break;
    case 516:
        Interact();
        Verify(TEXT("Read by tree"), Rest->Activity() == TEXT("read"));
        break;
    case 547:
        Capture(TEXT("StoryBook"));
        break;
    case 551:
        Rest->Leave();
        Stand(ParkSpawn, -90);
        Lens({204,-552,42}, {204,-816,-4}, 41);
        break;
    case 567:
        Command(TEXT("outfit"));
        break;
    case 587:
        Capture(TEXT("OutfitChange"));
        break;
    case 622:
        Verify(TEXT("Outfit finished"), bUniform && Changing < 0 && !bNoShoes);
        Capture(TEXT("OutfitAfter"));
        break;
    case 626:
        Stand(ChairSpot, -90);
        Lens({-7428,-31915,-487}, {-7671,-32146,-537.4}, 45);
        break;
    case 636:
        Interact();
        Verify(TEXT("Dining seat"), Rest->Activity() == TEXT("sit"));
        break;
    case 680:
        Verify(TEXT("Chair settled"), Rest->Activity() == TEXT("sit") && Rest->Offset().Size2D() > 30.);
        Capture(TEXT("DiningSeated"));
        break;
    case 684:
        Interact();
        break;
    case 697:
        Verify(TEXT("Stand transition"), Rest->Activity() == TEXT("sit"));
        Capture(TEXT("DiningRising"));
        break;
    case 724:
        Verify(TEXT("Stand complete"), !Rest->Active() && Rest->Offset().IsNearlyZero() && FVector::Dist2D(Feet(), ChairSpot) < 35.);
        Capture(TEXT("DiningStanding"));
        break;
    case 728:
        Stand(Bedside, 74);
        Lens({-7361.77,-32297.76,-61}, {-6725.93,-32074.99,-82}, 56);
        break;
    case 772:
        Verify(TEXT("Bedroom approach"), !Rest->Active() && Rest->Hint(Feet()).Contains(TEXT("躺下")));
        Capture(TEXT("Bedroom"));
        break;
    case 776:
        Stand(Map->MeadowBench().TransformPosition(FVector(92.,0.,-40.4)), Map->MeadowBench().Rotator().Yaw+180.f);
        Lens({-5511,-33680,-509}, {-7310,-33680,-620}, 53);
        break;
    case 819:
        Capture(TEXT("RearGarden"));
        break;
    case 823:
        Lens(Map->MeadowBench().TransformPosition(FVector(456.,-115.,109.)),
             Map->MeadowBench().TransformPosition(FVector(0.,0.,51.)),41);
        Interact();
        Verify(TEXT("Garden bench"), Rest->Activity() == TEXT("sit"));
        break;
    case 863:
        Capture(TEXT("GardenSeat"));
        break;
    case 867:
        Rest->Leave();
        break;
    case 903:
        Verify(TEXT("Garden bench released"), !Rest->Active());
        Figure->SetVisibility(false);
        Lens({-8137.82,-31207.55,-36.9}, {-7996.92,-31074.16,-127.4}, 58);
        break;
    case 949:
        Verify(TEXT("Unoccupied bathroom"), !Rest->Active() && !Figure->IsVisible());
        Capture(TEXT("BathRoom"));
        break;
    case 953:
        Stand({-7360,-1680,146}, 0);
        Lens({-7570,-1570,304}, {-7360,-1680,235}, 43);
        break;
    case 968:
        Interact();
        Verify(TEXT("Prayer starts"), Rest->Activity() == TEXT("pray") && !bNight);
        break;
    case 1012:
        Verify(TEXT("Prayer before two seconds"), !bNight);
        Capture(TEXT("Prayer"));
        break;
    case 1035:
        Verify(TEXT("Prayer turns to night"), bNight && Lighting == 3);
        break;
    case 1040:
        Rest->Leave();
        Menu->Weather = Lighting = 0;
        OpenDistrict(true,false);
        Stand({2920,123,12}, -56);
        Lens({2590,-139,209}, {3000,0,169}, 47);
        break;
    case 1080:
        Interact();
        Verify(TEXT("Doll placement leaves control free"), Rest->HasDoll() && !Rest->Active() && !Rest->DollFallen());
        break;
    case 1115:
        Verify(TEXT("Doll before two seconds"), Rest->HasDoll() && !Rest->DollFallen());
        Capture(TEXT("DollOnFrame"));
        break;
    case 1120:
        SwitchPhoto(true);
        Lens({2580,-134,206}, {2970,0,157}, 47);
        break;
    case 1184:
    {
        const auto* Toy = Map->Furnishing(TEXT("Toy"));
        const bool bFell = Rest->DollFallen();
        Verify(TEXT("Doll position after decision"), Toy && Toy->IsVisible() && Rest->HasDoll() &&
            FMath::Abs(Toy->GetComponentLocation().Z - (bFell ? 16. : 271.6)) < 2.);
        Capture(bFell ? TEXT("DollFallen") : TEXT("DollStable"));
        break;
    }
    case 1430:
        Verify(TEXT("Doll survives photo pause"), bPhoto && Rest->HasDoll());
        SwitchPhoto(false);
        Lens({2580,-134,206}, {2970,0,157}, 47);
        break;
    case 1723:
        Verify(TEXT("Doll remains at 9.77 s after photo"), !bPhoto && Rest->HasDoll());
        break;
    case 1737:
        Verify(TEXT("Doll absent at 10.23 s after photo"), !Rest->HasDoll());
        Capture(TEXT("DollExpired"));
        break;
    case 1743:
        Stand({16015,0,648},180);
        Map->SetTowerOpen(true);
        break;
    case 1762:
        Interact();
        Verify(TEXT("Ladder start"),ClimbAge>=0 && Map->TowerOpen());
        Lens({15840,260,1700},{16100,0,1424},61);
        break;
    case 1990:
        Lens({16425,390,2188},{16152,0,2046},44);
        break;
    case 2026:
        Verify(TEXT("Ladder exit"),ClimbAge<0 && Feet().Z>1890 && GetCharacterMovement()->IsMovingOnGround());
        Capture(TEXT("TowerTop"));
        break;
    case 2031:
        OpenDistrict(false,false);
        Stand(ParkSpawn,90);
        Lens({510,-595,54},{204,-816,21},46);
        break;
    case 2051:
        Ride(true);
        Verify(TEXT("Ride"),bRiding && JumpMaxCount==3);
        break;
    case 2085:
        {
            FTransform MountFrame=Map->Furnishing(TEXT("Body"))->GetComponentTransform();
            MountFrame.SetScale3D(MountFrame.GetScale3D().GetAbs());
            const FVector Hips=(Rig->JointWorld(5).GetLocation()+Rig->JointWorld(9).GetLocation())*.5;
            Verify(TEXT("Saddle fit"),MountAge>=.64f && Map->Furnishing(TEXT("Hoof3")) &&
                FMath::IsNearlyEqual(Mount->GetComponentScale().X,double(PigScale),.001) &&
                FVector::Dist(Hips,FAnzuRig::RiderHips(MountFrame))<2.);
            for (int32 Side:{-1,1})
            {
                const FVector Wrist=Rig->JointWorld(Side<0?216:237).GetLocation();
                Verify(TEXT("Mounted hands"),FVector::Dist(Wrist,MountFrame.TransformPosition(FVector(26.,Side*45.,137.)))<4.);
            }
        }
        Capture(TEXT("Saddle"));
        break;
    case 2090:
        Ride(false);
        Yaw=-90;
        Heading=90;
        Lens({204,-540,88},{440,-1680,79.4},50);
        Aim(true,false,.033f);
        Aim(false,false,.033f);
        Verify(TEXT("Right release keeps beret"),Effects->bReady && Effects->Swing<0);
        Aim(true,false,.033f);
        Verify(TEXT("Right toggle puts beret away"),!Effects->bReady && Effects->Swing<0 && !Effects->Beret->IsVisible());
        Aim(true,false,.033f);
        Aim(false,true,.033f);
        Verify(TEXT("Aim chooses fountain"),Effects->Goal==1);
        break;
    case 2098:
        Capture(TEXT("Windup"));
        break;
    case 2115:
        Capture(TEXT("Thrown"));
        break;
    case 2155:
        Verify(TEXT("Spare beret landed"),Effects->Swing<0 && !Effects->Beret->IsVisible() && Effects->Card>=0 && !Effects->bFortune);
        Stand({440,-1300,-85},90);
        Lens({751,-1045,58},{440,-1409,42},54);
        break;
    case 2167:
        Verify(TEXT("Within coin range"),ByPool());
        Effects->Change=0.f;
        Effects->bCoinFree=false;
        break;
    case 2190:
        Capture(TEXT("Coin"));
        break;
    case 2216:
        Verify(TEXT("Coin splash and picture replacement"),Effects->Change<0 && !Effects->Coin->IsVisible() && Effects->bFortune);
        break;
    case 2222:
        Stand(Bedside,74);
        Lens({-7040,-31983,-31},{-7276,-32024,-129},56);
        break;
    case 2235:
        Interact();
        Verify(TEXT("Lie on bed"),Rest->Activity()==TEXT("lie"));
        break;
    case 2299:
        Verify(TEXT("Lie settled"),Rest->Active());
        Rest->Leave();
        break;
    case 2358:
        Verify(TEXT("Stand up from bed"),!Rest->Active());
        Stand({-7997.26,-31167.34,-210.1},180);
        break;
    case 2370:
        Interact();
        Verify(TEXT("Instant bath"),Rest->Activity()==TEXT("bath"));
        break;
    case 2376:
        Interact();
        Verify(TEXT("Leave bath"),!Rest->Active());
        Stand({-8594.55,-31110.45,-209.4},180);
        break;
    case 2395:
        Interact();
        UE_LOG(LogTemp,Display,TEXT("Anzu washroom feet %s, nearby %s, action %s"),*Feet().ToString(),*Nearby(),*Rest->Activity().ToString());
        Verify(TEXT("Washroom seat"),Rest->Activity()==TEXT("wc"));
        break;
    case 2473:
        Rest->Leave();
        break;
    case 2550:
        Verify(TEXT("Washroom exit"),!Rest->Active());
        Stand(ParkSpawn,90);
        Lens({204,-541,77},{204,-816,-7},47);
        break;
    case 2564:
        Map->RestoreDoors({TEXT("Library"),TEXT("Twins")});
        Verify(TEXT("Write isolated slot and continue"),Menu->ReviewSlot(false));
        break;
    case 2584:
        bNoShoes=true;
        Verify(TEXT("Restore slot, shoes and thumbnail"),Menu->ReviewSlot(true) && !bNoShoes);
        Verify(TEXT("Save preserves doors"),Map->Opened().Contains(TEXT("Library")) && Map->Opened().Contains(TEXT("Twins")));
        break;
    case 2596:
        Menu->TestOpen(TEXT("Save"));
        break;
    case 2603:
        Menu->TestOpen(TEXT("Walk"));
        break;
    case 2610:
        // Synchronous PNG readback must not skip an entire phase of the airborne pose.
        GetWorld()->GetWorldSettings()->MaxUndilatedFrameTime=1.f/60.f;
        Menu->TestOpen(TEXT("Walk"));
        bUniform=true;
        Yaw=0;
        Stand(ParkSpawn,180);
        Lens({362,-1390,146},{362,-816,113},49);
        break;
    case 2628:
        Verify(TEXT("Launch from ground"),GetCharacterMovement()->IsMovingOnGround() && JumpFromInput());
        break;
    case 2638:
        AirStart=Feet();
        Verify(TEXT("Air launch"),GetCharacterMovement()->IsFalling() && JumpFromInput() && AirSteps==1 && GetVelocity().X>=314 && GetVelocity().Z>500);
        break;
    case 2644:
        Capture(TEXT("RollStart"));
        Verify(TEXT("Tuck rotates forward"),Spine().X>8.);
        break;
    case 2648:
        Capture(TEXT("RollMid"));
        UE_LOG(LogTemp,Display,TEXT("Anzu roll midpoint axis=%s flip=%.3f"),*Spine().ToString(),Flip);
        Verify(TEXT("Inverted in air"),Spine().Z<-9.);
        Verify(TEXT("No third foot jump"),!JumpFromInput());
        break;
    case 2654:
        Capture(TEXT("RollOpen"));
        UE_LOG(LogTemp,Display,TEXT("Anzu roll displacement near apex %s"),*(Feet()-AirStart).ToString());
        Verify(TEXT("Apex forward and up"),Feet().X-AirStart.X>110 && Feet().Z-AirStart.Z>83.);
        break;
    case 2661:
        Verify(TEXT("Upright before touchdown"),Spine().Z>16.);
        Capture(TEXT("RollEnd"));
        break;
    case 2686:
        UE_LOG(LogTemp,Display,TEXT("Anzu roll displacement on ground %s"),*(Feet()-AirStart).ToString());
        Verify(TEXT("Landing clears flip"),GetCharacterMovement()->IsMovingOnGround() && AirSteps==0 && Flip<0.f);
        Ride(true);
        break;
    case 2713:
        Verify(TEXT("Mounted jump"),JumpFromInput() && AirSteps==0);
        break;
    case 2719:
        Verify(TEXT("Mounted jump two"),JumpFromInput() && AirSteps==1);
        break;
    case 2725:
        Verify(TEXT("Mounted jump three"),JumpFromInput() && AirSteps==2 && Flip<0.f);
        Verify(TEXT("No fourth mounted jump"),!JumpFromInput());
        break;
    case 2776:
        Ride(false);
        Stand(ParkSpawn,180);
        Lens({399,-1058,25},{204,-816,4},43);
        Aim(true,false,.016f);
        break;
    case 2825:
        Verify(TEXT("Hands retain beret after release"),Effects->bReady && Effects->Beret->IsVisible() && Effects->Swing<0 &&
            FVector::Distance(Effects->Beret->GetComponentLocation(),Rig->Grip())<2.);
        Capture(TEXT("HoldHat"));
        break;
    case 2830:
        Aim(true,false,.016f);
        break;
    case 2838:
        Verify(TEXT("Cancel without throw"),!Effects->bReady && !Effects->Beret->IsVisible() && Effects->Swing<0);
        Verify(TEXT("Window and fullscreen lists"),Menu->ReviewDisplay(0));
        break;
    case 2846:
        Capture(TEXT("Display"));
        break;
    case 2848: Verify(TEXT("Sensitivity and TSR stored"),Menu->ReviewDisplay(1)); break;
    case 2854: Verify(TEXT("Apply preview"),Menu->ReviewDisplay(2)); break;
    case 2866:
        Verify(TEXT("Actual window size"),Menu->ReviewDisplay(3));
        Capture(TEXT("Preview"));
        break;
    case 2870: Verify(TEXT("Cancel preview"),Menu->ReviewDisplay(4)); break;
    case 2882: Verify(TEXT("Original window restored"),Menu->ReviewDisplay(5)); break;
    case 2886: Verify(TEXT("DLSS Balanced"),Menu->ReviewDisplay(8)); break;
    case 2894: Verify(TEXT("DLSS Performance"),Menu->ReviewDisplay(9)); break;
    case 2902: Verify(TEXT("DLAA"),Menu->ReviewDisplay(10)); break;
    case 2910: Verify(TEXT("DLSS Quality"),Menu->ReviewDisplay(7)); break;
    case 2920:
        UE_LOG(LogTemp, Display, TEXT("Anzu story checks passed=%d failed=%d"), Passed, Failed);
        UE_LOG(LogTemp, Display, TEXT("Anzu review completed"));
        FPlatformMisc::RequestExit(false);
        break;
    default:
        break;
    }
#endif
}
