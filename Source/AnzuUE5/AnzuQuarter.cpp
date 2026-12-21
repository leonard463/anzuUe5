#include "AnzuQuarter.h"
#include "AnzuDrive.h"
#include "AnzuGraphics.h"
#include "AnzuDistrict.h"
#include "AnzuData.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace AnzuQuarter
{
    struct FSundries
    {
        TArray<FVector> Points,Normals;
        TArray<int32> Faces;
        TArray<FVector2D> UV;
        TArray<FColor> Tint;
        FVector Center;

        void Panel(FVector A,FVector B,FVector C,FVector D,FLinearColor Color)
        {
            const FVector Normal=FVector::CrossProduct(B-A,D-A).GetSafeNormal();
            const int32 K=Points.Num();
            for (const FVector& P:{A,B,C,D})
            {
                Points.Add((P-Center)*100.);
                Normals.Add(Normal);
                Tint.Add(Color.ToFColor(false));
                UV.Emplace(P.X+P.Y,P.Z);
            }
            Faces.Append({K,K+2,K+1,K,K+3,K+2});
        }

        void Trim(FVector A,FVector B,double Width,double Depth,FLinearColor Paint,bool bSoften=false)
        {
            const auto Axis=(B-A).GetSafeNormal();
            const auto U=FVector::CrossProduct(FMath::Abs(Axis.Z)>.95?FVector::ForwardVector:FVector::UpVector,Axis).GetSafeNormal();
            const auto V=FVector::CrossProduct(Axis,U);
            const auto X=U*(Width*.5),Y=V*(Depth*.5);
            const double Cut=FMath::Min(.008,FMath::Min(Width,Depth)*.19);
            const FVector Rim[]={X+Y-U*Cut,Y-X+U*Cut,Y-X-V*Cut,-X-Y+V*Cut,
                -X-Y+U*Cut,X-Y-U*Cut,X-Y+V*Cut,X+Y-V*Cut};
            const FVector Corner[]={X+Y,Y-X,-X-Y,X-Y};
            const int32 Count=bSoften?8:4;
            const auto* Outline=bSoften?Rim:Corner;
            for (int32 I=0;I<Count;++I)
            {
                const auto P=Outline[I],Q=Outline[(I+1)%Count];
                Panel(A+P,A+Q,B+Q,B+P,Paint*(bSoften && I%2?.9f:1.f));
            }
            for (int32 End=0;End<2;++End)
            {
                const auto P=End?B:A;
                const int32 First=Points.Num();
                for (int32 I=0;I<Count;++I)
                {
                    Points.Add((P+Outline[I]-Center)*100.);
                    Normals.Add(End?Axis:-Axis);
                    Tint.Add(Paint.ToFColor(false));
                    UV.Emplace(FVector::DotProduct(Outline[I],U),FVector::DotProduct(Outline[I],V));
                    if (I>=2)
                    {
                        Faces.Add(First);
                        Faces.Add(First+I-(End?0:1));
                        Faces.Add(First+I-(End?1:0));
                    }
                }
            }
        }

        void Mount(AAnzuDistrict* Map)
        {
            auto* Batch=NewObject<UProceduralMeshComponent>(Map);
            Batch->SetupAttachment(Map->GetRootComponent());
            Batch->SetRelativeLocation(Center*100.);
            Batch->SetCastShadow(false);
            Batch->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Batch->SetCanEverAffectNavigation(false);
            Batch->SetVisibleInRayTracing(true);
            Batch->SetCullDistance(6700.f);
            Batch->CreateMeshSection(0,Points,Faces,Normals,UV,Tint,TArray<FProcMeshTangent>(),false);
            Batch->SetMaterial(0,Map->MaterialAt(179));
            Batch->RegisterComponent();
        }
    };

    void SeparateGlass(AAnzuDistrict* Map,UInstancedStaticMeshComponent* Group,int32 Model)
    {
        auto Load=[&](const TCHAR* Layer)
        {
            const FString Name=FString::Printf(TEXT("SM_%s_%04d"),Layer,Model);
            return LoadObject<UStaticMesh>(nullptr,*(TEXT("/Game/Anzu/Architecture/")+Name+TEXT(".")+Name));
        };
        UStaticMesh* Shell=Load(TEXT("Envelope"));
        UStaticMesh* Windows=Load(TEXT("Fenestration"));
        if (!Shell || !Windows) return;
        TArray<UMaterialInterface*> Materials;
        for (int32 J=0;J<Group->GetNumMaterials();++J)
        {
            auto* Material=Group->GetMaterial(J);
            if (Material!=Map->MaterialAt(75) && Material!=Map->MaterialAt(132)) Materials.Add(Material);
        }
        if (Shell->GetStaticMaterials().Num()!=Materials.Num())
        {
            UE_LOG(LogTemp,Warning,TEXT("Yamate wall slot mismatch for model %d"),Model);
            return;
        }
        auto* Panes=NewObject<UInstancedStaticMeshComponent>(Map);
        Panes->SetupAttachment(Map->GetRootComponent());
        Panes->SetRelativeTransform(Group->GetRelativeTransform());
        Panes->SetStaticMesh(Windows);
        Panes->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Panes->SetCanEverAffectNavigation(false);
        Panes->SetGenerateOverlapEvents(false);
        Panes->SetCastShadow(false);
        Panes->SetVisibleInRayTracing(true);
        for (int32 I=0;I<Group->GetInstanceCount();++I)
        {
            FTransform Frame;
            Group->GetInstanceTransform(I,Frame,false);
            Panes->AddInstance(Frame);
        }
        Panes->RegisterComponent();
        Group->EmptyOverrideMaterials();
        Group->SetStaticMesh(Shell);
        for (int32 J=0;J<Materials.Num();++J) Group->SetMaterial(J,Materials[J]);
    }

    void Elevations(AAnzuDistrict* Map)
    {
        constexpr int32 Models[]={64,68,72,174,76,170};
        constexpr int32 Count=UE_ARRAY_COUNT(Models);
        constexpr double HalfSpan[]={4.49,4.40,4.18,4.79,5.62,5.62};
        constexpr double HalfDepth[]={3.48,3.89,3.62,3.98,4.11,3.89};
        const FLinearColor Zinc(.28f,.311f,.34f),Trim(.665f,.64f,.532f),Carbon(.041f,.052f,.063f);
        const FLinearColor Brass(.544f,.342f,.142f),Cedar(.257f,.125f,.060f);
        TInlineComponentArray<UInstancedStaticMeshComponent*> Groups;
        Map->GetComponents(Groups);
        TMap<FIntPoint,FSundries> Details;
        UInstancedStaticMeshComponent* Kits[Count]={};
        TMap<int32,UInstancedStaticMeshComponent*> Additions;
        auto* LeafSurface=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Anzu/Materials/M_YamateLeaf.M_YamateLeaf"));
        auto Place=[&](int32 Id,const FTransform& Frame)
        {
            auto*& Batch=Additions.FindOrAdd(Id);
            if (!Batch)
            {
                const FString Path=FString::Printf(TEXT("/Game/Anzu/Architecture/SM_Atelier_%04d.SM_Atelier_%04d"),Id,Id);
                Batch=NewObject<UInstancedStaticMeshComponent>(Map);
                Batch->SetupAttachment(Map->GetRootComponent());
                Batch->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,*Path));
                Batch->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                Batch->SetCanEverAffectNavigation(false);
                Batch->SetGenerateOverlapEvents(false);
                Batch->SetCastShadow(true);
                const bool bFlower=Id>=2500 && Id<2600;
                Batch->SetCullDistances(0,bFlower?8100:18000);
                if (bFlower && LeafSurface)
                    for (int32 Slot=0;Slot<Batch->GetNumMaterials();++Slot)
                        if (Batch->GetMaterial(Slot)==Map->MaterialAt(179)) Batch->SetMaterial(Slot,LeafSurface);
                Batch->RegisterComponent();
            }
            Batch->AddInstance(Frame);
        };
        FRandomStream Blooms(1227);
        auto BorderPlant=[&](int32 Id,FVector P,double Size)
        {
            Place(Id,FTransform(FRotator(0,Blooms.FRandRange(-180.f,180.f),0),P*100.,FVector(Size,Size,Size*Blooms.FRandRange(.87f,1.16f))));
        };
        for (int32 Side:{-1,1})
        {
            for (int32 J=0;J<32;++J)
            {
                double Z=-69.76-J*.445;
                if (Z< -80.8 && Z> -82.9) { continue; }
                const double Across=2.629+Blooms.FRandRange(-.29f,.27f);
                BorderPlant(J%5==2?2505:2503+int32((J/7+Side+1)%2),{Z,-336.8+Side*Across,-6.752},Blooms.FRandRange(.57f,1.06f));
            }
            for (int32 K=0;K<6;++K)
            {
                for (int32 J=0;J<8;++J)
                {
                    BorderPlant(2503+(K%2),{-57.1-K*1.86,-336.8+Side*(2.01+.48*J),-6.743},Blooms.FRandRange(.59f,.82f));
                }
            }
        }
        for (int32 J=0;J<84;++J)
        {
            const double A=J*2.*UE_DOUBLE_PI/84.;
            const double R=13.54+Blooms.FRandRange(-.34f,.49f);
            const FVector P(4.4+R*FMath::Sin(A),-16.8+R*FMath::Cos(A),-.891);
            if ((P.Y< -26. && (P.X>6.5 && P.X<13.9)) ||
                (P.X< -7. && (P.Y< -20.5 || P.Y> -14.7)) ||
                (P.X>14.8 && P.Y> -22.5 && P.Y< -16.2))
            {
                BorderPlant(J%4==2?2505:2503+(J/6)%2,P,Blooms.FRandRange(.61f,1.03f));
            }
        }
        for (auto* Set:Groups)
        {
            int32 Index=0;
            while (Index<Count && Set->GetStaticMesh()!=Map->ShapeAt(Models[Index])) ++Index;
            if (Index==Count)
            {
                if (Set->GetStaticMesh()==Map->ShapeAt(153))
                {
                    FBox Left=Set->GetStaticMesh()->GetBoundingBox();
                    FBox Right=Left;
                    Left.Max.Y=-191.;
                    Right.Min.Y=191.;
                    for (int32 J=0;J<Set->GetInstanceCount();++J)
                    {
                        FTransform Frame;
                        Set->GetInstanceTransform(J,Frame,true);
                        Map->Fleet->CameraHedges.Add(Left.TransformBy(Frame));
                        Map->Fleet->CameraHedges.Add(Right.TransformBy(Frame));
                    }
                }
                if (Set->GetStaticMesh()==Map->ShapeAt(184))
                {
                    for (int32 J=0;J<Set->GetInstanceCount();++J)
                    {
                        FTransform Frame;
                        Set->GetInstanceTransform(J,Frame,false);
                        Place(2511,Frame*Set->GetRelativeTransform());
                        Map->Fleet->CameraHedges.Add(Set->GetStaticMesh()->GetBoundingBox().TransformBy(Frame*Set->GetComponentTransform()));
                    }
                }
                if (Set->GetStaticMesh()==Map->ShapeAt(132))
                {
                    auto* Planting=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Anzu/Architecture/SM_Horticulture_0132.SM_Horticulture_0132"));
                    if (Planting)
                    {
                        Set->EmptyOverrideMaterials();
                        Set->SetStaticMesh(Planting);
                        constexpr double Offset[]={2.90738,2.34386,2.773,2.77551};
                        for (int32 Side:{-1,1})
                        {
                            for (int32 J=0;J<4;++J)
                            {
                                const FVector P(-71.2925-J*3.488,-336.8+Side*Offset[J],-5.61);
                                BorderPlant((J+Side+1)%3==1?2504:2507,P,.674);
                                BorderPlant(2505,P-FVector(0.,0.,.103),1.02);
                            }
                            for (int32 J=0;J<37;++J)
                            {
                                const double D=-69.86-.398*J;
                                const FVector P(D,-336.8+Side*(J%2==0?3.058:2.236),-6.638);
                                BorderPlant(J%6==1?2508:J%3==1?2504:2507,P,Blooms.FRandRange(.466f,.839f));
                            }
                        }
                    }
                }
                for (int32 Home:{109,120})
                    if (Set->GetStaticMesh()==Map->ShapeAt(Home)) SeparateGlass(Map,Set,Home);
                continue;
            }
            SeparateGlass(Map,Set,Models[Index]);
            auto*& Kit=Kits[Index];
            if (!Kit)
            {
                const FString Path=FString::Printf(TEXT("/Game/Anzu/Architecture/SM_Facade_%04d.SM_Facade_%04d"),Models[Index],Models[Index]);
                Kit=NewObject<UInstancedStaticMeshComponent>(Map);
                Kit->SetupAttachment(Map->GetRootComponent());
                Kit->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,*Path));
                Kit->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                Kit->SetCanEverAffectNavigation(false);
                Kit->SetCastShadow(true);
                Kit->SetVisibleInRayTracing(true);
                Kit->SetCullDistances(0,12200);
                Kit->RegisterComponent();
            }
            Set->SetCastShadow(true);
            Set->SetVisibleInRayTracing(true);
            const double W=HalfSpan[Index],D=HalfDepth[Index];
            const double Bay=2.*(W-.24)/3.;
            for (int32 I=0;I<Set->GetInstanceCount();++I)
            {
                FTransform T;
                Set->GetInstanceTransform(I,T,false);
                Kit->AddInstance(T);
                const FVector Anchor=T.GetLocation()*.01;
                const int32 LotKey=FMath::Abs(FMath::RoundToInt(Anchor.X*37.+Anchor.Y*19.));
                const bool bCorner=FMath::Abs(Anchor.Y+70.12)<.3 && Anchor.X> -32.;
                const int32 Variant=bCorner ? 0 : (LotKey%2);
                Place(2000+2*Models[Index]+Variant,T);
                const int32 Style=bCorner?0:int32(HashCombineFast(uint32(LotKey),uint32(Index*7+I))%4);
                Place(2600+4*Index+Style,T);
                FRandomStream Plants(713+LotKey);
                auto Pot=[&](double U,double Offset,double Size,int32 Id)
                {
                    const double Ground=Anchor.Y< -69.8 && Anchor.Y> -70.4 ? (Index==0?.109:.009) : .013;
                    const FTransform Local(FRotator(0,Plants.FRandRange(-176.f,176.f),0),FVector(D+Offset,U,Ground)*100.,FVector(Size));
                    Place(Id,Local*T);
                };
                for (int32 Side:{-1,1})
                {
                    const bool bDoorSide=(Index==0 || Index==1 || Index==3 || Index==5) && Side>0;
                    if (Side<0 && Index==2) { continue; }
                    if (Side<0 && bCorner && Index==1) { continue; }
                    const int32 Pots=bDoorSide?1:(bCorner ? 6 : Plants.RandRange(1,4));
                    for (int32 J=0;J<Pots;++J)
                    {
                        const double U=Side*(W-.523-J*.453);
                        const double Size=Plants.FRandRange(.78f,1.24f);
                        Pot(U,Plants.FRandRange(.257f,.365f),Size,2500+Plants.RandRange(0,2));
                    }
                    if ((bCorner || LotKey%3!=0) && Index!=4 && Index!=5)
                    {
                        const FVector RootPoint(D+.053,Side*(W-.489),.159);
                        Place(2506,FTransform(FQuat::Identity,RootPoint*100.,FVector(1.,.89,Plants.FRandRange(.73f,1.16f)))*T);
                    }
                }
                if (Anchor.Y< -116. && Anchor.Y> -227. && Anchor.X> -107.)
                {
                    for (int32 Side:{-1,1})
                    {
                        for (int32 J=0;J<4;++J)
                        {
                            const double U=Side*(W-.714-J*.65);
                            const FVector P(D+1.01+Plants.FRandRange(-.21f,.36f),U,-.043);
                            const double Scale=Plants.FRandRange(.76f,1.37f);
                            Place(J==2?2507+LotKey%2:2505,FTransform(FRotator(0,Plants.FRandRange(-179.f,179.f),0),P*100.,FVector(Scale))*T);
                        }
                    }
                }
                if (Index==0 || Index==4 || Index==5)
                {
                    for (int32 J=0;J<3;++J)
                    {
                        Pot(-1.443+.437*J,.313,Plants.FRandRange(.85f,1.09f),2500+(LotKey+J)%3);
                    }
                }
                if (Models[Index]==76 || Models[Index]==170) continue;
                const auto Root=T.GetLocation()*.01;
                T.SetLocation(Root);
                const FIntPoint Tile(FMath::FloorToInt(Root.X/31.),FMath::FloorToInt(Root.Y/31.));
                auto& M=Details.FindOrAdd(Tile);
                M.Center=FVector((Tile.X+.5)*31.,(Tile.Y+.5)*31.,0.);
                const auto At=[&](double U,double X,double H){return T.TransformPosition(FVector(U,X,H));};
                const auto Entry=[&](double U,double X,double H)
                {
                    return At(D+U,X+(Index==2?0.:Bay),H);
                };
                for (int32 S:{-1,1})
                {
                    const double Edge=S*.519;
                    M.Trim(Entry(.008,Edge,.35),Entry(.008,Edge,2.46),.024,.033,Carbon);
                    M.Trim(Entry(.092,Edge,.36),Entry(.092,Edge,2.47),.031,.056,Cedar,true);
                    M.Trim(Entry(.014,.724*S,2.35),Entry(.71,.724*S,2.612),.028,.031,Zinc);
                    M.Trim(Entry(.046,.724*S,2.262),Entry(.046,.724*S,2.51),.043,.079,Carbon);
                }
                M.Trim(Entry(-.019,-.489,.662),Entry(-.019,.49,.662),.031,.033,Carbon);
                M.Trim(Entry(.01,-.216,.811),Entry(.01,.216,.811),.086,.106,Cedar,true);
                M.Trim(Entry(.054,-.192,.837),Entry(.054,.192,.837),.016,.021,Carbon);
                M.Trim(Entry(.085,-.28,1.07),Entry(.085,-.28,1.13),.081,.113,Brass,true);
                for (int32 K=0;K<4;++K)
                {
                    const double U=.49+.036*K;
                    M.Trim(Entry(U,-.883,.239),Entry(U,.883,.239),.015,.006,Zinc);
                }
                const double Pier=Bay*.5*(I%2?1.:-1.);
                for (double K:{-.151,.131})
                {
                    const double X=Pier+K;
                    M.Trim(At(-D-.048,X,.09),At(-D-.048,X,1.663),.036,.041,Zinc);
                    M.Trim(At(-D-.067,X,.487),At(-D-.067,X,.539),.061,.068,Carbon);
                }
                M.Trim(At(-D-.129,Pier,1.42),At(-D-.129,Pier,1.989),.501,.262,Trim,true);
                for (int32 K=0;K<5;++K)
                {
                    const double H=1.51+K*.038;
                    M.Trim(At(-D-.278,Pier-.16,H),At(-D-.278,Pier+.16,H),.038,.014,Zinc);
                }
                M.Trim(At(-D-.269,Pier,1.818),At(-D-.269,Pier,1.925),.205,.026,Carbon);
                for (double C:{-Bay,0.,Bay})
                {
                    for (int32 S:{-1,1})
                    {
                        const double X=C+S*.878;
                        M.Trim(At(-D-.034,X,4.091),At(-D-.274,X,4.21),.039,.045,Carbon);
                        M.Trim(At(-D-.034,X,4.672),At(-D-.274,X,4.672),.026,.028,Zinc);
                        M.Trim(At(-D-.274,X,4.21),At(-D-.274,X,4.679),.032,.035,Carbon);
                    }
                    for (double H:{4.214,4.479,4.675})
                        M.Trim(At(-D-.274,C-.895,H),At(-D-.274,C+.895,H),.037,.036,Carbon);
                    for (int32 K=-5;K<=5;++K)
                        M.Trim(At(-D-.274,C+K*.148,4.208),At(-D-.274,C+K*.148,4.679),.017,.016,Zinc);
                }
            }
        }
        for (auto& Block:Details) Block.Value.Mount(Map);
    }

    void Fill(AAnzuDistrict* Map)
    {
        const auto& Plan=Map->StreetPlan;
        TMap<FString,UMaterialInterface*> Paint;
        auto* Leaves=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Anzu/Materials/M_YamateLeaf.M_YamateLeaf"));
        int32 Placed=0;
        for (const auto& Value:Plan->GetArrayField(TEXT("groups")))
        {
            const auto Group=Value->AsObject();
            const FString Key=Group->GetStringField(TEXT("asset"));
            const int32 Index=Key.IsNumeric()?FCString::Atoi(*Key):INDEX_NONE;
            UStaticMesh* Mesh=Index>=0 ? Map->ShapeAt(AnzuGraphics::TreeMesh(Index,Map->SceneQuality)) :
                LoadObject<UStaticMesh>(nullptr,*(TEXT("/Game/Anzu/Architecture/")+Key+TEXT(".")+Key));
            if (!Mesh)
            {
                UE_LOG(LogTemp,Error,TEXT("Missing Yamate component %s"),*Key);
                continue;
            }
            const bool bSolid=Group->GetBoolField(TEXT("solid"));
            auto* Set=NewObject<UInstancedStaticMeshComponent>(Map);
            Set->SetupAttachment(Map->GetRootComponent());
            Set->SetStaticMesh(Mesh);
            Set->SetCanEverAffectNavigation(false);
            Set->SetGenerateOverlapEvents(false);
            if (bSolid)
            {
                Set->SetCollisionProfileName(TEXT("BlockAll"));
                Set->SetCollisionResponseToChannel(ECC_GameTraceChannel1,ECR_Ignore);
            }
            else Set->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Set->SetCastShadow(Group->GetBoolField(TEXT("casts")));
            const int32 End=int32(Group->GetNumberField(TEXT("distance"))*100.);
            if (End>0) Set->SetCullDistances(End-600,End);
            const auto& Slots=Group->GetArrayField(TEXT("finish"));
            for (int32 J=0;J<Slots.Num();++J)
            {
                const FString Name=Slots[J]->AsString();
                if (Name.IsEmpty()) continue;
                auto*& M=Paint.FindOrAdd(Name);
                if (!M)
                {
                    if (Name.IsNumeric()) M=Map->MaterialAt(FCString::Atoi(*Name));
                    else
                    {
                        const FString Path=TEXT("/Game/Anzu/Architecture/MI_Bluff_")+Name+TEXT(".MI_Bluff_")+Name;
                        M=LoadObject<UMaterialInterface>(nullptr,*Path);
                        if (!M) UE_LOG(LogTemp,Error,TEXT("Missing Yamate finish %s"),*Name);
                    }
                }
                if (Name==TEXT("LEDOpal") && M)
                {
                    if (!Map->LanternGlass) Map->LanternGlass=UMaterialInstanceDynamic::Create(M,Map);
                    Set->SetMaterial(J,Map->LanternGlass);
                }
                else Set->SetMaterial(J,M);
            }
            if (Index==85 || Key==TEXT("SM_Yamate_BluffPole"))
            {
                if (!Map->ParkGlass) Map->ParkGlass=UMaterialInstanceDynamic::Create(Map->MaterialAt(81),Map);
                for (int32 J=0;J<Set->GetNumMaterials();++J)
                    if ((Index==85 && J==1) || Set->GetMaterial(J)==Map->MaterialAt(81)) Set->SetMaterial(J,Map->ParkGlass);
            }
            if (Leaves && Key.StartsWith(TEXT("SM_Atelier_25")))
            {
                for (int32 J=0;J<Set->GetNumMaterials();++J)
                    if (Set->GetMaterial(J)==Map->MaterialAt(179)) Set->SetMaterial(J,Leaves);
            }
            const auto& Instances=Group->GetArrayField(TEXT("items"));
            Set->PreAllocateInstancesMemory(Instances.Num());
            for (const auto& Item:Instances)
            {
                const auto& F=Item->AsArray();
                const FVector P(F[0]->AsNumber(),F[1]->AsNumber(),F[2]->AsNumber());
                const FRotator R(F[7]->AsNumber(),F[3]->AsNumber(),F[8]->AsNumber());
                const FVector S(F[4]->AsNumber(),F[5]->AsNumber(),F[6]->AsNumber());
                Set->AddInstance(FTransform(R,P*100.,S));
                if (Index==85) Map->StreetLights.Add(P*100.+FVector(0,0,190.*S.Z));
                if (Key==TEXT("SM_Yamate_AvenueLantern")) Map->AvenueLights.Add(P*100.+FVector(0,0,393.7));
                if (Key==TEXT("SM_Yamate_BluffPole")) Map->RoadLights.Add(P*100.+R.RotateVector(FVector(121.7,0,501.)));
                ++Placed;
            }
            if (!bSolid) Map->TrackScenery(Set,Key,Index,End,Group->GetBoolField(TEXT("casts")));
            Set->RegisterComponent();
            const bool bRim=Key==TEXT("SM_Yamate_Rim");
            if (bRim || Key==TEXT("SM_Yamate_Cabin")) { Map->AttachWheel(Set,bRim); }
        }
        for (const auto& Item:Plan->GetArrayField(TEXT("boxes")))
        {
            const auto& F=Item->AsArray();
            auto* Body=NewObject<UBoxComponent>(Map);
            Body->SetupAttachment(Map->GetRootComponent());
            Body->InitBoxExtent(FVector(F[3]->AsNumber(),F[4]->AsNumber(),F[5]->AsNumber())*50.);
            Body->SetRelativeLocationAndRotation(FVector(F[0]->AsNumber(),F[1]->AsNumber(),F[2]->AsNumber())*100.,FRotator(0,F[6]->AsNumber(),0));
            Body->SetCollisionProfileName(TEXT("BlockAll"));
            Body->SetCollisionResponseToChannel(ECC_GameTraceChannel1,ECR_Ignore);
            Body->SetGenerateOverlapEvents(false);
            Body->SetCanEverAffectNavigation(false);
            Body->RegisterComponent();
        }
        for (const auto& Item:Plan->GetArrayField(TEXT("seats")))
        {
            const auto& F=Item->AsArray();
            Map->ParkSeats.Emplace(FRotator(0,F[3]->AsNumber(),0),FVector(F[0]->AsNumber(),F[1]->AsNumber(),F[2]->AsNumber())*100.);
        }
        Map->Fleet=MakeShared<FAnzuDrive>();
        Elevations(Map);
        Map->Fleet->Create(Map,Plan);
        Map->StreetPlan.Reset();
        UE_LOG(LogTemp,Display,TEXT("Yamate streets: %d placements, %d park seats"),Placed,Map->ParkSeats.Num());
    }
}
