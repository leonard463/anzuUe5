#include "AnzuRig.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#if WITH_EDITOR
#include "Chaos/CollectionPropertyFacade.h"
#include "ChaosClothAsset/CollectionClothFacade.h"
#include "ChaosClothAsset/CollectionClothSimPatternFacade.h"
#include "ChaosClothAsset/SimulationMaxDistanceConfigNode.h"
#include "ChaosClothAsset/SimulationCollisionConfigNode.h"
#include "ChaosClothAsset/SimulationAnimDriveConfigNode.h"
#include "ChaosClothAsset/SimulationSelfCollisionSpheresConfigNode.h"
#include "ChaosClothAsset/SimulationStretchConfigNode.h"
#include "Dataflow/DataflowGraph.h"
#include "Dataflow/DataflowNodeFactory.h"
#include "Dataflow/DataflowInputOutput.h"
#include "Dataflow/DataflowNodeParameters.h"
#include "Misc/CommandLine.h"
#include "Modules/ModuleManager.h"
#endif

void FAnzuRig::FDrape::Configure(int32 Suit)
{
    const FString Path=AnzuData::Root()/TEXT("Physics")/(Suit?TEXT("Pleats.panel"):TEXT("Alice.panel"));
    const int32 Version=0x50434C02;
    const int32 Count=Points.Num();
    TArray<uint8> Bytes;
#if WITH_EDITOR
    if (FParse::Param(FCommandLine::Get(),TEXT("AnzuBakePanels")))
    {
        using namespace UE::Chaos::ClothAsset;
        using namespace UE::Dataflow;
        const auto Fabric=MakeShared<FManagedArrayCollection>();
        FCollectionClothFacade Cloth(Fabric);
        Cloth.DefineSchema();
        for (const FPanel& Patch:Panels)
        {
            TArray<FVector2f> Pattern;
            TArray<FVector3f> Rest;
            TArray<FIntVector3> Triangles;
            const auto Index=[&](int32 Y,int32 X){return Patch.At(Y,X)-Patch.First;};
            for (int32 Y=0;Y<Patch.Rows;++Y)
            {
                for (int32 X=0;X<Patch.Columns;++X)
                {
                    const auto& Point=Points[Patch.At(Y,X)];
                    const float Angle=2.f*UE_PI*X/Patch.Columns;
                    Pattern.Add(FVector2f(FMath::Cos(Angle),FMath::Sin(Angle))*(3.f+Y*2.4f));
                    Rest.Add(Point.Rest);
                    if (!Y) { continue; }
                    Triangles.Emplace(Index(Y-1,X),Index(Y-1,X+1),Index(Y,X));
                    Triangles.Emplace(Index(Y,X),Index(Y-1,X+1),Index(Y,X+1));
                }
            }
            Cloth.AddGetSimPattern().Initialize(Pattern,Rest,Triangles);
        }
        if (Cloth.GetSimPosition3D().Num()!=Count)
        {
            UE_LOG(LogTemp,Error,TEXT("PANEL changed simulation topology"));
            return;
        }
        Cloth.AddWeightMap(FName(TEXT("MaxDistance")));
        Cloth.AddWeightMap(TEXT("AnimDriveStiffness"));
        auto Distance=Cloth.GetWeightMap(FName(TEXT("MaxDistance")));
        auto Drive=Cloth.GetWeightMap(TEXT("AnimDriveStiffness"));
        auto Bones=Cloth.GetSimBoneIndices();
        auto Weights=Cloth.GetSimBoneWeights();
        for (int32 I=0;I<Count;++I)
        {
            const auto& P=Points[I];
            Distance[I]=P.Radius/12.f;
            Drive[I]=FMath::Clamp(P.Spring/1600.f,.0f,1.f);
            for (int32 J=0;J<4;++J)
            {
                if (P.Skin.Weight[J]<=0.f) { continue; }
                Bones[I].Add(P.Skin.Joint[J]);
                Weights[I].Add(P.Skin.Weight[J]);
            }
        }
        if (!FModuleManager::Get().LoadModule(TEXT("ChaosClothAssetDataflowNodes")))
        {
            UE_LOG(LogTemp,Error,TEXT("PANEL unavailable Chaos Cloth Dataflow module"));
            return;
        }
        FGraph Graph;
        FDataflowOutput* Tail=nullptr;
        const auto Config=[&]<typename T>(T*& Node)
        {
            const FName Type=T::StaticType();
            const auto New=FNodeFactory::GetInstance()->NewNodeFromRegisteredType(Graph,{FGuid::NewGuid(),Type,Type,nullptr});
            if (!New || !New->IsA(Type))
            {
                UE_LOG(LogTemp,Error,TEXT("PANEL cannot create %s"),*Type.ToString());
                return false;
            }
            Node=static_cast<T*>(New.Get());
            if (Tail)
            {
                auto* ClothInput=Node->FindInput(FName(TEXT("Collection")));
                if (!ClothInput || !Graph.Connect(*Tail,*ClothInput)) { return false; }
            }
            else { Node->Collection=*Fabric; }
            Tail=Node->FindOutput(FName(TEXT("Collection")));
            return Tail!=nullptr;
        };
        FChaosClothAssetSimulationMaxDistanceConfigNode* Limit=nullptr;
        FChaosClothAssetSimulationCollisionConfigNode* Collision=nullptr;
        FChaosClothAssetSimulationAnimDriveConfigNode* Anim=nullptr;
        FChaosClothAssetSimulationSelfCollisionSpheresConfigNode* Self=nullptr;
        FChaosClothAssetSimulationStretchConfigNode* Stretch=nullptr;
        if (!Config(Limit) || !Config(Collision) || !Config(Anim) || !Config(Self) || !Config(Stretch))
        {
            UE_LOG(LogTemp,Error,TEXT("PANEL missing Chaos Cloth Dataflow node"));
            return;
        }
        Limit->MaxDistance.High=12.f;
        Anim->AnimDriveStiffness.Low=0.f;
        Anim->AnimDriveStiffness.High=1.f;
        Collision->CollisionThicknessImported.ImportedValue=Suit?.38f:.47f;
        Collision->bUseCCD=true;
        Self->SelfCollisionSphereRadius=Suit?.55f:.77f;
        Self->SelfCollisionSphereStiffness=.88f;
        Stretch->DistributionType=EChaosClothAssetConstraintDistributionType::Isotropic;
        Stretch->SolverType=EChaosClothAssetConstraintSolverType::XPBD;
        Stretch->StretchStiffness.Low=Stretch->StretchStiffness.High=Suit?180000.f:145000.f;
        FContextSingle Context;
        const auto Cooked=MakeShared<FManagedArrayCollection>(Tail->GetValue<FManagedArrayCollection>(Context,*Fabric));
        FCollectionClothFacade Baked(Cooked);
        const ::Chaos::Softs::FCollectionPropertyConstFacade Properties(Cooked);
        const auto Distances=Baked.GetWeightMap(FName(TEXT("MaxDistance")));
        const auto Stiffness=Baked.GetWeightMap(TEXT("AnimDriveStiffness"));
        const float LimitCm=Properties.GetWeightedFloatValue(FName(TEXT("MaxDistance"))).Y;
        float Thickness=Properties.GetValue<float>(FName(TEXT("CollisionThickness")));
        float Radius=Properties.GetValue<float>(FName(TEXT("SelfCollisionSphereRadius")));
        float XPBD=Properties.GetValue<float>(FName(TEXT("XPBDEdgeSpringStiffness")));
        bool Continuous=Properties.GetValue<bool>(FName(TEXT("UseCCD")));
        if (Distances.Num()!=Count || Stiffness.Num()!=Count || LimitCm<1.f || !Continuous || Thickness<=0.f || Radius<=0.f || XPBD<1.f)
        {
            UE_LOG(LogTemp,Error,TEXT("PANEL invalid Dataflow result %d/%d max=%.2f thickness=%.2f radius=%.2f XPBD=%.1f CCD=%d"),
                Distances.Num(),Count,LimitCm,Thickness,Radius,XPBD,int32(Continuous));
            return;
        }
        FMemoryWriter Data(Bytes);
        int32 Magic=Version,Size=Count;
        TArray<FIntVector3> Surface(Baked.GetSimIndices3D());
        Data<<Magic<<Size<<Thickness<<Radius<<XPBD<<Continuous<<Surface;
        for (int32 I=0;I<Count;++I)
        {
            float Leash=Distances[I]*LimitCm;
            float Spring=Stiffness[I]*1600.f;
            Data<<Leash<<Spring;
        }
        IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path),true);
        if (!FFileHelper::SaveArrayToFile(Bytes,*Path))
        {
            UE_LOG(LogTemp,Error,TEXT("PANEL failed to write %s"),*Path);
        }
        UE_LOG(LogTemp,Display,TEXT("PANEL baked %d patterns %d simulation points %d triangles XPBD %.0f contact %.2f self %.2f CCD %d"),
            Panels.Num(),Count,Surface.Num(),XPBD,Thickness,Radius,int32(Continuous));
    }
#endif
    if (Bytes.IsEmpty() && !FFileHelper::LoadFileToArray(Bytes,*Path)) { return; }
    FMemoryReader Data(Bytes);
    int32 Magic=0,Size=0;
    Data<<Magic<<Size;
    if (Magic!=Version || Size!=Count)
    {
        UE_LOG(LogTemp,Warning,TEXT("Rebuild cloth panel weights for %d points"),Count);
        return;
    }
    Data<<CollisionThickness<<SelfRadius<<EdgeStiffness<<bCCD<<Faces;
    for (auto& Point:Points) { Data<<Point.Radius<<Point.Spring; }
    for (auto& Stitch:Threads)
    {
        if (Stitch.Compliance<=.00001f)
        {
            Stitch.Compliance=FMath::Min(Stitch.Compliance,1.f/EdgeStiffness);
        }
    }
}

namespace AnzuSurface
{
    inline FVector3f Nearest(const FVector3f& P,const FVector3f& A,const FVector3f& B,const FVector3f& C,FVector3f* Bary=nullptr)
    {
        const FVector3f AB=B-A,AC=C-A;
        const auto Evaluate=[&](float U,float V)
        {
            if (Bary) { *Bary=FVector3f(1.f-U-V,U,V); }
            return A+U*AB+V*AC;
        };
        const float A1=AB.Dot(P-A),A2=AC.Dot(P-A);
        if (A1<=0.f && A2<=0.f) { return Evaluate(0.f,0.f); }
        const float B1=AB.Dot(P-B),B2=AC.Dot(P-B);
        if (B1>=0.f && B2<=B1) { return Evaluate(1.f,0.f); }
        const float Z=A1*B2-B1*A2;
        if (Z<=0.f && A1>=0.f && B1<=0.f) { return Evaluate(A1/FMath::Max(A1-B1,1.e-8f),0.f); }
        const float C1=AB.Dot(P-C),C2=AC.Dot(P-C);
        if (C2>=0.f && C1<=C2) { return Evaluate(0.f,1.f); }
        const float Y=C1*A2-A1*C2;
        if (Y<=0.f && A2>=0.f && C2<=0.f) { return Evaluate(0.f,A2/FMath::Max(A2-C2,1.e-8f)); }
        const float X=B1*C2-C1*B2;
        if (X<=0.f && B2>=B1 && C1>=C2)
        {
            const float W=(B2-B1)/FMath::Max(1.e-8f,B2-B1+C1-C2);
            return Evaluate(1.f-W,W);
        }
        const float Weight=1.f/FMath::Max(1.e-8f,X+Y+Z);
        return Evaluate(Y*Weight,Z*Weight);
    }

    static int32 Bucket(int32 X,int32 Y,int32 Z)
    {
        return ((uint32(X)*73856093u)^(uint32(Y)*19349663u)^(uint32(Z)*83492791u))&2047u;
    }

    static FIntVector Cell(const FVector3f& P)
    {
        return {FMath::FloorToInt(P.X*.125f),FMath::FloorToInt(P.Y*.125f),FMath::FloorToInt(P.Z*.125f)};
    }
}

void FAnzuRig::FDrape::BuildContacts(float R)
{
    using namespace AnzuSurface;
    Pairs.Reset();
    if (Faces.IsEmpty()) { return; }
    Heads.SetNumUninitialized(2048,EAllowShrinking::No);
    FMemory::Memset(Heads.GetData(),255,Heads.Num()*sizeof(int32));
    Links.SetNumUninitialized(Points.Num(),EAllowShrinking::No);
    for (int32 I=0;I<Points.Num();++I)
    {
        const auto& V=Points[I];
        if (V.bFitted || V.Mobility<=.025f) { continue; }
        const auto C=Cell(V.Position);
        auto& First=Heads[Bucket(C.X,C.Y,C.Z)];
        Links[I]=First;
        First=I;
    }
    const float Distance=R*2.f+.94f;
    for (int32 Face=0;Face<Faces.Num();++Face)
    {
        const auto& T=Faces[Face];
        const auto& A=Points[T.X];
        const auto& B=Points[T.Y];
        const auto& C=Points[T.Z];
        if (A.bFitted || A.bSleeve) { continue; }
        const auto Min=A.Position.ComponentMin(B.Position).ComponentMin(C.Position)-FVector3f(Distance);
        const auto Max=A.Position.ComponentMax(B.Position).ComponentMax(C.Position)+FVector3f(Distance);
        const auto Lo=Cell(Min),Hi=Cell(Max);
        if ((Hi-Lo).GetMax()>4) { continue; }
        for (int32 Z=Lo.Z;Z<=Hi.Z;++Z)
        for (int32 Y=Lo.Y;Y<=Hi.Y;++Y)
        for (int32 X=Lo.X;X<=Hi.X;++X)
        {
            for (int32 J=Heads[Bucket(X,Y,Z)];J!=INDEX_NONE;J=Links[J])
            {
                if (J==T.X || J==T.Y || J==T.Z) { continue; }
                const auto& V=Points[J];
                const auto P=V.Position;
                if (Cell(P)!=FIntVector(X,Y,Z)) { continue; }
                if (P.X<Min.X || P.X>Max.X || P.Y<Min.Y || P.Y>Max.Y || P.Z<Min.Z || P.Z>Max.Z) { continue; }
                if ((V.Rest-A.Rest).SizeSquared()<8.f || (V.Rest-B.Rest).SizeSquared()<8.f || (V.Rest-C.Rest).SizeSquared()<8.f) { continue; }
                const auto Q=AnzuSurface::Nearest(P,A.Position,B.Position,C.Position);
                if ((Q-P).SizeSquared()<Distance*Distance) { Pairs.Emplace(J,Face); }
            }
        }
    }
}

void FAnzuRig::FDrape::Separate(float R)
{
    for (const auto& Pair:Pairs)
    {
        const auto& T=Faces[Pair.Y];
        auto& V=Points[Pair.X];
        auto& A=Points[T.X];
        auto& B=Points[T.Y];
        auto& C=Points[T.Z];
        FVector3f W;
        const auto Q=AnzuSurface::Nearest(V.Position,A.Position,B.Position,C.Position,&W);
        const auto Delta=V.Position-Q;
        const float Gap=Delta.Size();
        const float Thickness=R*2.f;
        if (!FMath::IsFinite(Gap) || Gap>=Thickness) { continue; }
        const auto OldGap=V.Start-W.X*A.Start-W.Y*B.Start-W.Z*C.Start;
        FVector3f Normal=Gap>.0001f?Delta/Gap:OldGap.GetSafeNormal();
        const bool Crossed=Normal.Dot(OldGap)<0.f && OldGap.SizeSquared()>.09f;
        if (Crossed) { Normal=-Normal; }
        const float Sum=V.Mobility+A.Mobility*W.X*W.X+B.Mobility*W.Y*W.Y+C.Mobility*W.Z*W.Z;
        const FVector3f Correction=Normal*(.88f*FMath::Min(1.7f,Thickness+(Crossed?Gap:-Gap))/FMath::Max(.1f,Sum));
        V.Position+=Correction*V.Mobility;
        A.Position-=Correction*(A.Mobility*W.X);
        B.Position-=Correction*(B.Mobility*W.Y);
        C.Position-=Correction*(C.Mobility*W.Z);
    }
}

#if !UE_BUILD_SHIPPING
#include "AnzuVending.h"

void FAnzuRig::ReviewDrape()
{
    const FTransform Original=Body->GetComponentTransform();
    const bool Resident=bAnri;
    SetAnri(false);
    FAnzuVending Kick;
    Kick.Selected=0;
    Kick.bKick=true;
    Kick.Stations.AddDefaulted_GetRef().Base=FTransform(FRotator(0,180,0),FVector(-64.,0.,0.))*Original;
    const TCHAR* Names[]={TEXT("walk"),TEXT("run"),TEXT("jump"),TEXT("turn"),TEXT("sit"),TEXT("flowerHands"),TEXT("kick"),TEXT("teleport")};
    for (int32 Suit=0;Suit<2;++Suit)
    {
        for (int32 Action=0;Action<int32(UE_ARRAY_COUNT(Names));++Action)
        {
            auto& Cloth=Clothes[Suit];
            float Stretch=0.f,Error=0.f,Velocity=0.f;
            int32 Cuts=0,Self=0;
            ViewScale(320.f,Action==4 || Action==6);
            for (int32 K=0;K<25;++K)
            {
                const float Dt=Action==7 && K==12?.145f:K%7?.0333333f:.018f;
                const float Heading=Action==3?K*14.f:0.f;
                FTransform At=Original;
                At.SetRotation(Original.GetRotation()*FRotator(0.,Heading,0.).Quaternion());
                if (Action==7 && K>=12) { At.AddToTranslation({10500.,600.,0.}); }
                Body->SetWorldTransform(At);
                const bool bJump=Action==2 && K<20;
                Locomotion(At.TransformVectorNoScale(FVector(Action==0?-180.:Action==1?-480.:0.,0.,bJump?410.-40.*K:0.)),
                    float(At.Rotator().Yaw),bJump,-1.f,Dt);
                Kick.Age=.27f+.039f*K;
                const FName Act=Action==3 || Action==6 || Action==7?FName(TEXT("idle")):FName(Names[Action]);
                Pose(Act,Dt,Suit!=0,false,0,0.f,Action==6?&Kick:nullptr);
                if (K==12 || K==21) { Cuts+=CheckSkirt(20+Suit*8+Action,K); }
                for (const auto& P:Cloth.Points)
                {
                    Error=FMath::Max(Error,(P.Position-P.Goal).Size()-P.Radius);
                    Velocity=FMath::Max(Velocity,P.Velocity.Size());
                    if (P.Position.ContainsNaN() || P.Velocity.ContainsNaN()) { Error=999.f; }
                }
                for (const auto& T:Cloth.Threads)
                {
                    if (T.Span<2. || T.Compliance>.00002f) { continue; }
                    Stretch=FMath::Max(Stretch,(Cloth.Points[T.A].Position-Cloth.Points[T.B].Position).Size()/T.Span);
                }
                for (const auto Pair:Cloth.Pairs)
                {
                    const auto& Face=Cloth.Faces[Pair.Y];
                    const FVector3f P=Cloth.Points[Pair.X].Position;
                    const FVector3f Other=AnzuSurface::Nearest(P,Cloth.Points[Face.X].Position,Cloth.Points[Face.Y].Position,Cloth.Points[Face.Z].Position);
                    if ((P-Other).SizeSquared()<.01f) { ++Self; }
                }
            }
            UE_LOG(LogTemp,Display,TEXT("DRAPE outfit=%d %s triangleCuts=%d self=%d extension=%.3f overshoot=%.3f peak=%.1f"),
                Suit,Names[Action],Cuts,Self,Stretch,Error,Velocity);
        }
    }
    Body->SetWorldTransform(Original);
    SetAnri(Resident);
    Locomotion(FVector::ZeroVector,Original.Rotator().Yaw,false,-1.f,0.f);
    Pose(TEXT("idle"),0.f,false,false);
}
#endif
