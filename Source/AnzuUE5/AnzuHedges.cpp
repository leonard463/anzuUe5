#include "AnzuHedges.h"
#include "AnzuData.h"
#include "AnzuDistrict.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace AnzuHedges
{
    struct FPatch
    {
        TArray<FVector> P,N;
        TArray<int32> Indices;
        TArray<FVector2D> UV;
        TArray<FColor> Colors;
        TArray<FProcMeshTangent> Tangents;

        int32 Add(const FVector& Point,const FVector& Normal,const FVector& Tangent,double U,double V,double Shade)
        {
            N.Add(Normal);
            Tangents.Emplace(Tangent,false);
            UV.Emplace(U,V);
            const uint8 L=uint8(255.*FMath::Clamp(Shade,.08,1.));
            Colors.Emplace(L,L,L,255);
            return P.Add(Point);
        }

        void Quad(int32 I,int32 Stride)
        {
            const int32 A=I-Stride-1,B=I-1,C=I-Stride;
            const bool bForward=FVector::DotProduct(FVector::CrossProduct(P[I]-P[A],P[B]-P[A]),N[A])>0.;
            Indices.Add(A); Indices.Add(bForward?B:C); Indices.Add(I);
            Indices.Add(A); Indices.Add(I); Indices.Add(bForward?C:B);
        }

        void Publish(AAnzuDistrict* Map,const FVector& Origin,UMaterialInterface* Surface,float Distance)
        {
            if (P.IsEmpty()) { return; }
            auto* Mesh=NewObject<UProceduralMeshComponent>(Map);
            Mesh->SetupAttachment(Map->GetRootComponent());
            Mesh->SetRelativeLocation(Origin);
            Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Mesh->SetGenerateOverlapEvents(false);
            Mesh->SetCanEverAffectNavigation(false);
            Mesh->SetCastShadow(Distance==0.f || Distance>=14000.f);
            if (Distance>0.f)
            {
                Mesh->SetCullDistance(Distance);
                Mesh->SetVisibleInRayTracing(false);
            }
            Mesh->CreateMeshSection(0,P,Indices,N,UV,Colors,Tangents,false);
            Mesh->SetMaterial(0,Surface);
            Mesh->RegisterComponent();
        }
    };

    struct FBed
    {
        FPatch Canopy,Branches,Leaves;
        FRandomStream Seed;
        FVector Origin;
        FTransform Frame;
        double Phase=0.;
        bool bLoose=false;

        struct FSample
        {
            FVector Position,Normal;
            double Shade;
        };

        FSample Sample(const FVector& Local) const
        {
            if (bLoose)
            {
                const FVector Axis=(Local/FVector(45.,99.,45.)).GetSafeNormal();
                const FVector Radii(54.,92.,44.);
                const double Ripple=.088*FMath::Sin(6.1*Axis.X+3.8*Axis.Z+Phase)
                    +.057*FMath::Cos(8.1*Axis.Y-4.7*Axis.X+Phase)+.04*FMath::Sin(9.2*Axis.Z+5.5*Axis.Y-Phase);
                const FVector P=Axis*Radii*(1.+Ripple)+FVector(0.,0.,39.);
                const FVector N=(Axis/Radii/Frame.GetScale3D()).GetSafeNormal();
                return {Frame.TransformPosition(P)-Origin,Frame.TransformVectorNoScale(N),.77+.24*Axis.Z+.27*Ripple};
            }
            const FVector Core=Local.BoundToBox(FVector(-27.,-82.,-32.),FVector(27.,82.,32.));
            const FVector Normal=(Local-Core).GetSafeNormal();
            const double Wave=FMath::Sin(Local.Y*.067+Local.X*.024+Phase)+
                .65*FMath::Sin(Local.X*.139-Local.Z*.091+Phase*.49)+
                .55*FMath::Sin(Local.Y*.25+Local.Z*.18-Phase);
            const double Radius=17.+Wave*2.56;
            const FVector LocalPoint=Core+Normal*Radius+FVector(0.,0.,45.);
            const double Shade=.55+.0035*LocalPoint.Z+.06*Wave;
            return {Frame.TransformPosition(LocalPoint)-Origin,Frame.TransformVectorNoScale(Normal),Shade};
        }

        void Sprig(const FSample& S,const FVector& U,const FVector& V)
        {
            const double Angle=Seed.FRand()*2.*UE_DOUBLE_PI;
            FVector Heading=U*FMath::Cos(Angle)+V*FMath::Sin(Angle);
            if (Heading.Z<-.12) { Heading=-Heading; }
            const FVector Span=FVector::CrossProduct(S.Normal,Heading);
            const double Width=9.+6.*Seed.FRand();
            const double Length=Width*1.77;
            const FVector Lift=S.Normal*(4.+6.*Seed.FRand());
            const double Shade=S.Shade*(.8+.39*Seed.FRand());
            for (int32 I=-1;I<=1;++I)
            {
                const FVector Normal=(S.Normal+Span*(.41*I)-Heading*(.12*I)).GetSafeNormal();
                for (int32 J=-1;J<=1;++J)
                {
                    const FVector P=S.Position+Span*(Width*I)+Heading*(Length*J)+Lift*(1.-.36*I*I-.61*J*J);
                    const int32 Index=Branches.Add(P,Normal,-Heading,.632-.359*J,.791+.206*I,Shade*(1.+.08*J));
                    if (I>-1 && J>-1) { Branches.Quad(Index,3); }
                }
            }
        }

        void Shoot(const FSample& S,const FVector& U,const FVector& V)
        {
            static const FVector4 Rects[]={
                FVector4(.215,.635,.335,.931),FVector4(.362,.688,.492,.938),
                FVector4(.540,.666,.652,.893),FVector4(.124,.087,.237,.325)
            };
            const double Start=Seed.FRand()*2.*UE_DOUBLE_PI;
            const FVector Base=S.Position+S.Normal*(1.+4.*Seed.FRand());
            const double Shade=S.Shade*(.84+.39*Seed.FRand());
            for (int32 K=0;K<5;++K)
            {
                const auto& Rect=Rects[Seed.RandRange(0,3)];
                const double A=Start+K*2.39996;
                const FVector Tangent=U*FMath::Cos(A)+V*FMath::Sin(A);
                const FVector Span=FVector::CrossProduct(Tangent,S.Normal);
                const double Slope=.16+.83*Seed.FRand();
                const FVector Direction=(Tangent+S.Normal*Slope+FVector::UpVector*.18).GetSafeNormal();
                const double Length=6.+4.1*Seed.FRand();
                const double Width=Length*(.21+.07*Seed.FRand());
                const FVector Axis=(S.Normal-Tangent*Slope).GetSafeNormal();
                for (int32 J=0;J<2;++J)
                {
                    for (int32 I=-1;I<=1;++I)
                    {
                        const FVector P=Base+Span*(I*Width)+Direction*(J*Length)+Axis*(.47*I*I);
                        const FVector N=(Axis-Span*(.33*I)).GetSafeNormal();
                        const int32 Index=Leaves.Add(P,N,Span,FMath::Lerp(Rect.X,Rect.Z,.5+.5*I),
                            J?Rect.Y:Rect.W,Shade*(J?1.14:.73));
                        if (J && I>-1) { Leaves.Quad(Index,3); }
                    }
                }
            }
        }

        void Face(FVector Center,FVector U,FVector V,int32 X,int32 Y,bool bNear)
        {
            const FVector Across=Frame.TransformVectorNoScale(U);
            const FVector Along=Frame.TransformVectorNoScale(V);
            for (int32 I=0;I<=Y;++I)
            {
                for (int32 J=0;J<=X;++J)
                {
                    const FVector P=Center+U*((J-X*.5)*18.)+V*((I-Y*.5)*18.);
                    const auto Surface=Sample(P);
                    const auto Normal=Surface.Normal;
                    const auto Tangent=(Across-Normal*FVector::DotProduct(Normal,Across)).GetSafeNormal();
                    const int32 Index=Canopy.Add(Surface.Position,Normal,Tangent,J*.124+Phase,I*.124,Surface.Shade);
                    if (!I || !J) { continue; }
                    Canopy.Quad(Index,X+1);
                    if (Center.Z<0. || Surface.Position.Z<Frame.GetLocation().Z-Origin.Z+4.) { continue; }
                    const int32 Count=bNear?3:(bLoose?3:1);
                    for (int32 K=0;K<Count;++K)
                    {
                        const auto Leaf=Sample(P-U*(18.*Seed.FRand())-V*(18.*Seed.FRand()));
                        const FVector A=FVector::CrossProduct(Along,Leaf.Normal).GetSafeNormal();
                        const FVector B=FVector::CrossProduct(Leaf.Normal,A);
                        if (bNear && K>1) { Shoot(Leaf,A,B); }
                        else if (bNear || Seed.FRand()<.59) { Sprig(Leaf,A,B); }
                    }
                }
            }
        }

        void Plant(const FTransform& Placement,bool bNear)
        {
            Frame=Placement;
            Phase=Seed.FRand()*2.*UE_DOUBLE_PI;
            const FVector X=FVector::ForwardVector,Y=FVector::RightVector,Z=FVector::UpVector;
            for (int32 S:{-1,1})
            {
                Face(X*(45.*S),Y,Z,11,5,bNear);
                Face(Y*(99.*S),X,Z,5,5,bNear);
            }
            Face(Z*45.,X,Y,5,11,bNear);
            Face(Z*(-45.),X,Y,5,11,false);
        }
    };

    void Gardens(AAnzuDistrict* Map,const TArray<FTransform>& Plants,bool bLoose)
    {
        auto* Core=UMaterialInstanceDynamic::Create(Map->MaterialAt(154),Map);
        Core->SetVectorParameterValue(TEXT("Tint"),bLoose?FLinearColor(.073f,.148f,.039f):FLinearColor(.058f,.122f,.032f));
        Core->SetScalarParameterValue(TEXT("Relief"),.35f);
        auto* Branch=UMaterialInstanceDynamic::Create(Map->MaterialAt(180),Map);
        Branch->SetVectorParameterValue(TEXT("Tint"),FLinearColor(.36f,.58f,.31f));
        auto* Shoots=UMaterialInstanceDynamic::Create(Map->MaterialAt(168),Map);
        Shoots->SetVectorParameterValue(TEXT("Tint"),FLinearColor(.57f,.96f,.45f));
        TMap<FIntPoint,FBed> Blocks;
        for (const auto& Frame:Plants)
        {
            const FVector P=Frame.GetLocation();
            const FIntPoint Cell(FMath::FloorToInt(P.X/1600.),FMath::FloorToInt(P.Y/1600.));
            auto& Bed=Blocks.FindOrAdd(Cell);
            if (Bed.Canopy.P.IsEmpty())
            {
                Bed.Seed.Initialize(int32(GetTypeHash(Cell)));
                Bed.Origin=P;
            }
            Bed.bLoose=bLoose || (Bed.Seed.FRand()<.19f);
            FTransform Plant=Frame;
            Plant.SetScale3D(Frame.GetScale3D()*FVector(1.,1.,Bed.Seed.FRandRange(.87f,1.11f)));
            Bed.Plant(Plant,true);
        }
        for (auto& Block:Blocks)
        {
            auto& Bed=Block.Value;
            Bed.Canopy.Publish(Map,Bed.Origin,Core,14300.f);
            Bed.Branches.Publish(Map,Bed.Origin,Branch,4930.f);
            Bed.Leaves.Publish(Map,Bed.Origin,Shoots,2740.f);
        }
    }

    void CrownEdges(AAnzuDistrict* Map,const TArray<TSharedPtr<FJsonValue>>& Models)
    {
        const int32 Index=Models.IndexOfByPredicate([](const auto& Item)
        {
            return Item->AsObject()->GetStringField(TEXT("label"))==TEXT("Park-m32-art1");
        });
        AnzuData::FShape Boughs;
        Boughs.Load(Models[Index]->AsObject());
        TMap<FIntPoint,FPatch> Beds;
        FRandomStream Rng(5517);
        for (int32 I=0;I+15<Boughs.Count;I+=16)
        {
            const auto* V=Boughs.Vertices+I;
            const FVector A=V[5].Position(),B=V[10].Position();
            if (A.Z>980. || FMath::Abs(A.Y+1660.)>2770.) continue;
            const FVector Center=(A+B)*.5;
            const FVector Original=V[5].Normal();
            const FIntPoint Key(FMath::FloorToInt(Center.X/1600.),FMath::FloorToInt(Center.Y/1600.));
            auto& Patch=Beds.FindOrAdd(Key);
            for (int32 J=0;J<3;++J)
            {
                const int32 Edge=(J+Rng.RandRange(0,1))%4;
                const FVector Border=FMath::Lerp(V[Edge*4].Position(),V[Edge*4+3].Position(),Rng.FRandRange(.18f,.82f));
                const FVector P=FMath::Lerp(Center,Border,.58)+Original*Rng.FRandRange(3.f,31.f);
                const FVector N=(Original*.38+Rng.VRand()+FVector::UpVector*.31).GetSafeNormal();
                const FVector X=FVector::CrossProduct(N,Rng.VRand()).GetSafeNormal();
                const FVector Y=FVector::CrossProduct(N,X);
                const double Size=Rng.FRandRange(32.f,65.f);
                const double Shade=Rng.FRandRange(.65f,1.f);
                for (int32 H=-1;H<=1;++H)
                {
                    for (int32 W=-1;W<=1;++W)
                    {
                        const FVector Branch=P+Size*(X*W+Y*(H*.75)-N*(.21*W*W+.125*H*H));
                        const FVector Axis=(N+X*(.29*W)+Y*(.16*H)+Original*.54).GetSafeNormal();
                        const FVector T=(X-Axis*FVector::DotProduct(Axis,X)).GetSafeNormal();
                        const int32 K=Patch.Add(Branch,Axis,T,(W+1)*.5,(1-H)*.5,Shade*(1.+.11*H));
                        if (W>-1 && H>-1) Patch.Quad(K,3);
                    }
                }
            }
        }
        for (auto& Part:Beds) Part.Value.Publish(Map,FVector::ZeroVector,Map->MaterialAt(29),3200.f);
    }

    void Dress(AAnzuDistrict* Map,const TSharedPtr<FJsonObject>& Scene)
    {
        const auto& Models=Scene->GetArrayField(TEXT("meshes"));
        const int32 Model=Models.IndexOfByPredicate([](const auto& Item)
        {
            return Item->AsObject()->GetStringField(TEXT("label"))==TEXT("SM_ClippedHedge_L0");
        });
        if (Model==INDEX_NONE) { return; }
        TInlineComponentArray<UInstancedStaticMeshComponent*> Pools(Map);
        auto** Found=Pools.FindByPredicate([&](auto* Pool){return Pool->GetStaticMesh()==Map->ShapeAt(Model);});
        if (!Found) { return; }
        auto* Old=*Found;
        const auto& Finishes=Scene->GetArrayField(TEXT("materials"));
        auto Finish=[&](const TCHAR* Name,FLinearColor Tint)
        {
            const int32 Id=Finishes.IndexOfByPredicate([&](const auto& Item)
            {
                return Item->AsObject()->GetStringField(TEXT("label"))==Name;
            });
            auto* Material=UMaterialInstanceDynamic::Create(Map->MaterialAt(Id),Map);
            Material->SetVectorParameterValue(TEXT("Tint"),Tint);
            Material->SetScalarParameterValue(TEXT("Relief"),.39f);
            return Material;
        };
        auto* Core=Finish(TEXT("M_Boxwood"),FLinearColor(.045f,.108f,.041f));
        auto* Branches=Finish(TEXT("Bay shrubs"),FLinearColor(.385f,.58f,.29f));
        auto* Leaves=Finish(TEXT("Fern-shrub_04-shrub_04"),FLinearColor(.56f,1.04f,.59f));
        TMap<FIntPoint,TArray<FTransform>> Blocks;
        for (int32 I=0;I<Old->GetInstanceCount();++I)
        {
            FTransform Frame;
            Old->GetInstanceTransform(I,Frame,false);
            Frame=Frame*Old->GetRelativeTransform();
            const FVector P=Frame.GetLocation();
            const FIntPoint Cell(FMath::FloorToInt(P.X/1000.),FMath::FloorToInt(P.Y/1000.));
            Blocks.FindOrAdd(Cell).Add(Frame);
        }
        const auto* Machine=Map->MachineRoot();
        const FVector Entrance=Machine?Machine->GetComponentLocation():Map->GetActorLocation();
        for (auto& Block:Blocks)
        {
            FBed Bed;
            Bed.Seed.Initialize(int32(GetTypeHash(Block.Key)));
            Bed.Origin=Block.Value[0].GetLocation();
            for (const auto& Frame:Block.Value)
            {
                const FVector World=Map->GetActorTransform().TransformPosition(Frame.GetLocation());
                Bed.Plant(Frame,FVector::DistSquared(World,Entrance)<FMath::Square(1400.));
            }
            Bed.Canopy.Publish(Map,Bed.Origin,Core,0.f);
            Bed.Branches.Publish(Map,Bed.Origin,Branches,3750.f);
            Bed.Leaves.Publish(Map,Bed.Origin,Leaves,1700.f);
        }
        Old->SetVisibility(false);
    }
}
