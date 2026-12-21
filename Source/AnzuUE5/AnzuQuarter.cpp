#include "AnzuQuarter.h"
#include "AnzuDistrict.h"
#include "AnzuSurvey.h"
#include "AnzuHedges.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

namespace AnzuQuarter
{
    static constexpr double Sizes[][2]={
#include "AnzuLots.inl"
    };

    struct FRow
    {
        double Left,Right,Center,Level;
        bool bBoth;
    };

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
        for (auto* Set:Groups)
        {
            int32 Index=0;
            while (Index<Count && Set->GetStaticMesh()!=Map->ShapeAt(Models[Index])) ++Index;
            if (Index==Count) continue;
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
        FRandomStream Series(25861);
        TMap<int32,UInstancedStaticMeshComponent*> Types;
        int32 Houses=0,Trees=0;
        auto Instance=[&](int32 Model,const FVector& Point,float Angle,FVector Scale,int32 Finish=-1)
        {
            auto& Group=Types.FindOrAdd(Model==90?1000+Finish:Model);
            if (!Group)
            {
                Group=NewObject<UInstancedStaticMeshComponent>(Map);
                Group->SetupAttachment(Map->GetRootComponent());
                Group->SetStaticMesh(Map->ShapeAt(Model));
                if (Finish>=0) Group->SetMaterial(Model==90?6:0,Map->MaterialAt(Finish));
                Group->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                Group->SetCanEverAffectNavigation(false);
                Group->SetCastShadow(Model==64 || Model==68 || Model==72 || Model==174 || Model==90 || Model==143 || Model==144 || Model==147 || Model==85);
                Group->SetCullDistances(0,Model>=268?7800:Model>=139 && Model<=148?17300:37300);
                Group->RegisterComponent();
            }
            Group->AddInstance(FTransform(FRotator(0,Angle,0),Point*100.,Scale));
        };
        auto Tree=[&](FVector P,float Size)
        {
            const float Yaw=Series.FRandRange(0.f,360.f);
            const FVector Growth(Size,Size,Size*Series.FRandRange(.89f,1.16f));
            for (const int32 Model : {139,Size>.42f?143:144,147}) Instance(Model,P-FVector(0,0,.18),Yaw,Growth,(Model==143 || Model==144)?167:-1);
            ++Trees;
        };
        auto House=[&](FVector P,double Long,double Short,float Angle)
        {
            constexpr int32 Models[]={64,68,72,174};
            constexpr float Depths[]={8.6f,9.4f,8.8f,9.6f};
            constexpr float Widths[]={10.4f,10.2f,9.8f,11.f};
            const int32 Kind=Series.RandRange(0,3);
            const double W=FMath::Clamp(Long,8.,12.8),D=FMath::Clamp(Short,6.95,10.3);
            Instance(Models[Kind],P,Angle,FVector(D/Depths[Kind],W/Widths[Kind],Series.FRandRange(.91f,1.03f)));
            const FRotator Rotation(0,Angle,0);
            auto* Wall=NewObject<UBoxComponent>(Map);
            Wall->SetupAttachment(Map->GetRootComponent());
            Wall->SetBoxExtent(FVector(D*40.,W*43.,333));
            Wall->SetRelativeLocationAndRotation((P+FVector(0,0,3.28))*100.,FRotator(0,Angle,0));
            Wall->SetCollisionProfileName(TEXT("BlockAll"));
            Wall->SetCollisionResponseToChannel(ECC_GameTraceChannel1,ECR_Ignore);
            Wall->SetCanEverAffectNavigation(false);
            Wall->RegisterComponent();
            ++Houses;
        };
        struct FDeck
        {
            TArray<FVector> V,N;
            TArray<int32> Tri;
            TArray<FVector2D> UV;
            TArray<FProcMeshTangent> Tangents;
        } Decks[2];
        auto Path=[&](double X0,double X1,double Y0,double Y1,double Level,bool bDriveway=false)
        {
            auto& Deck=Decks[int32(bDriveway)];
            const int32 Start=Deck.V.Num();
            for (FVector P:{FVector(X0,Y0,Level),FVector(X0,Y1,Level),FVector(X1,Y1,Level),FVector(X1,Y0,Level)})
            {
                Deck.V.Add(P*100.);
                Deck.N.Add(FVector::UpVector);
                Deck.Tangents.Emplace(FVector::ForwardVector,false);
                Deck.UV.Add(FVector2D(P.X,P.Y)*(bDriveway?.28:.435));
            }
            Deck.Tri.Append({Start,Start+1,Start+2,Start,Start+2,Start+3});
        };
        TArray<AnzuSurvey::FFrontage> Walls;
        TArray<FTransform> Hedges;
        FRandomStream Garden(133);
        auto Boundary=[&](FVector A,FVector B,FVector Out,bool AtEnd,bool Occupied,bool Wide)
        {
            const double Length=(B-A).Size();
            if (Length<.64) return;
            const auto Along=(B-A)/Length;
            const int32 Courses=Wide?Garden.RandRange(2,4):2;
            Walls.Add({A,B,Out,Courses,AtEnd,AtEnd && Occupied,Wide});
            const double Height=.22*Courses+.09;
            auto* Block=NewObject<UBoxComponent>(Map);
            Block->SetupAttachment(Map->GetRootComponent());
            Block->SetBoxExtent(FVector(Length*50.,14.,Height*50.));
            Block->SetRelativeLocationAndRotation((A+B+FVector(0,0,Height))*50.,Along.Rotation());
            Block->SetCanEverAffectNavigation(false);
            Block->SetCollisionProfileName(TEXT("BlockAll"));
            Block->SetCollisionResponseToChannel(ECC_GameTraceChannel1,ECR_Ignore);
            Block->RegisterComponent();
            if (Wide && (Garden.FRand()>.23f || !Occupied))
            {
                const int32 Count=FMath::Max(1,FMath::CeilToInt(Length/2.24));
                const double Stride=(Length-.22)/Count;
                const float H=Garden.FRandRange(.91f,1.31f);
                for (int32 K=0;K<Count;++K)
                {
                    const FVector Root=A+Along*(.11+Stride*(K+.5))-Out*.615;
                    Hedges.Emplace(FRotator(0,180.*(K%2),0),Root*100.,FVector(.81,Stride*.526,H*1.31+Garden.FRandRange(-.082f,.082f)));
                }
            }
        };
        for (FRow Row:{FRow{-224,-117,-96.4,-.995,true},FRow{-224,-117,-55.,-.995,true},FRow{-224,-117,14.1,-.995,true},FRow{-220,-116,43.,-.995,false}})
        {
            const double Road=Row.Level+.015;
            Path(Row.Center-1.88,Row.Center+1.88,Row.Left,-111.5,Road);
            for (int32 Side:{-1,1})
            {
                const double X=Row.Center+Side*1.828;
                AnzuSurvey::RainChannels(Map,{X,Row.Left,Road},{X,-111.53,Road});
            }
            for (int32 Sign : {-1,1})
            {
                if (!Row.bBoth && Sign<0) continue;
                double Cursor=Row.Left;
                while (Cursor<Row.Right-9.)
                {
                    const int32 Nth=Series.RandRange(0,31);
                    const double Long=Sizes[Nth][0],Short=Sizes[Nth][1];
                    const double Lot=FMath::Clamp(Long,8.,12.8)+Series.FRandRange(3.4f,6.2f);
                    const double Center=Cursor+Lot*.5;
                    const double Setback=Series.FRandRange(4.9f,6.4f);
                    const double Dist=Setback+.5*FMath::Clamp(Short,6.95,10.3);
                    const FVector P(Row.Center+Sign*Dist,Center,Row.Level);
                    const bool Occupied=Series.FRand()>.19f;
                    if (Occupied)
                    {
                        House(P,Long,Short,Sign>0?180.f:0.f);
                        const double A=Row.Center+Sign*1.88,B=Row.Center+Sign*(Setback+1.2);
                        Path(FMath::Min(A,B),FMath::Max(A,B),Center-.88,Center+.88,Road,true);
                    }
                    else Tree(P,Series.FRandRange(.4f,.61f));
                    const double Opening=Occupied?1.24:1.86;
                    const FVector Pier(Row.Center+Sign*2.35,Center,Row.Level),Out(-Sign,0.,0.);
                    Boundary(Pier-FVector(0,Lot*.5-.06,0),Pier-FVector(0,Opening,0),Out,true,Occupied,true);
                    Boundary(Pier+FVector(0,Opening,0),Pier+FVector(0,Lot*.5-.06,0),Out,false,Occupied,true);
                    if (Series.FRand()<=.47f) Instance(85,FVector(Row.Center+Sign*2.037,Cursor+.61,Road+.005),0,FVector(.94));
                    Instance(80,FVector(Row.Center+Sign*1.37,Cursor+3.11,Road+.014),0,FVector(.83));
                    Tree(FVector(Row.Center+Sign*4.1,Cursor+1.7,Row.Level),Series.FRandRange(.18f,.36f));
                    Cursor+=Lot;
                }
            }
        }
        Path(-103.,48.,-111.5,-108.2,-.979);
        Path(-112.,48.,-228.,-224.,-.978);
        for (double Y:{-115.5,-64.65})
        {
            const int32 Side=Y< -90.?-1:1;
            const double Lane=Y-6.1*Side;
            Path(-413.,-125.,Lane-1.35,Lane+1.35,-.93);
            AnzuSurvey::RainChannels(Map,{-413.,Lane+Side*1.248,-.93},{-125.,Lane+Side*1.248,-.93});
            for (double X=-409;X< -130;X+=Series.FRandRange(13.8f,17.2f))
            {
                const int32 Nth=Series.RandRange(0,31);
                const double Connect=Y-Side*3.4;
                Path(X-.86,X+.86,FMath::Min(Connect,Lane)+(Side<0?0:1.35),FMath::Max(Connect,Lane)-(Side<0?1.35:0),-.93,true);
                const bool Occupied=Series.FRand()>.4f;
                const FVector Pier(X,Lane+Side*1.59,-.945),Out(0.,-Side,0.);
                Boundary(Pier-FVector(6.76,0,0),Pier-FVector(1.19,0,0),Out,true,Occupied,false);
                Boundary(Pier+FVector(1.19,0,0),Pier+FVector(6.76,0,0),Out,false,Occupied,false);
                if (Occupied)
                {
                    const double Long=FMath::Min(Sizes[Nth][0],11.35),Short=FMath::Min(Sizes[Nth][1],8.25);
                    House(FVector(X,Y,-.945),Long,Short,Side<0?90.f:-90.f);
                }
                else Tree(FVector(X,Y,-.945),Series.FRandRange(.45f,.63f));
                Tree(FVector(X-6.25,Y+Side*1.94,-.945),Series.FRandRange(.22f,.38f));
            }
        }
        for (int32 I=0;I<74;++I)
        {
            FVector P(Series.FRandRange(-113.f,54.f),Series.FRandRange(-216.f,-124.f),-.99);
            if (P.X> -16 && P.X< -5) continue;
            if (P.X> -33 && P.X< -24) continue;
            if (FMath::Abs(P.X+74)<1.8 || FMath::Abs(P.X-32)<1.9 || P.X< -108) Tree(P,Series.FRandRange(.32f,.64f));
        }
        TArray<FVector> Cedars;
        auto Meander=[](double Y){return -76.32+.81*FMath::Sin(.094*Y)+.28*FMath::Sin(.228*Y);};
        for (int32 J=0;J<75;++J)
        {
            const double Y=-224.+J*1.5;
            auto& Walk=Decks[1];
            const int32 Start=Walk.V.Num();
            for (int32 K:{0,1,2,3})
            {
                const double Along=Y+((K==1 || K==2)?1.5:0.);
                const FVector Pt(Meander(Along)+(K>1?1.07:-1.07),Along,-.98);
                Walk.V.Add(Pt*100.);
                Walk.N.Add(FVector::UpVector);
                Walk.Tangents.Emplace(FVector::ForwardVector,false);
                Walk.UV.Add(FVector2D(Pt.X,Pt.Y)*.28);
            }
            Walk.Tri.Append({Start,Start+1,Start+2,Start,Start+2,Start+3});
        }
        for (int32 Side:{-1,1})
        {
            for (double Y=-221.;Y< -114.;Y+=Garden.FRandRange(3.92f,8.4f))
            {
                const FVector P(Meander(Y)+Side*Garden.FRandRange(2.28f,2.86f),Y,-.99);
                if (Garden.FRand()<.27f) Cedars.Add(P);
                else Tree(P,Garden.FRandRange(.33f,.55f));
                for (int32 J=0;J<Garden.RandRange(4,9);++J)
                {
                    const double Y1=Y+Garden.FRandRange(-2.74f,2.74f);
                    const FVector Plant(Meander(Y1)+Side*Garden.FRandRange(1.91f,3.25f),Y1,-.99);
                    const double Scale=Garden.FRandRange(.41f,.82f);
                    Instance(J%2?268:269,Plant,Garden.FRandRange(0.f,360.f),FVector(Scale,Scale,Scale*.87),178);
                }
            }
        }
        for (int32 J=0;J<22;++J)
        {
            const double Y=-219.+J*4.76;
            if (J==7 || J==15) Cedars.Add(FVector(29.8,Y,-.99));
            else if (Garden.FRand()>.28f) Tree(FVector(Garden.FRandRange(29.3f,31.1f),Y,-.99),Garden.FRandRange(.25f,.47f));
        }
        auto Solid=[&](FVector P,FVector Half)
        {
            auto* Shape=NewObject<UBoxComponent>(Map);
            Shape->SetupAttachment(Map->GetRootComponent());
            Shape->SetRelativeLocation(P*100.);
            Shape->SetBoxExtent(Half*100.);
            Shape->SetCanEverAffectNavigation(false);
            Shape->SetCollisionProfileName(TEXT("BlockAll"));
            Shape->SetCollisionResponseToChannel(ECC_GameTraceChannel1,ECR_Ignore);
            Shape->RegisterComponent();
        };
        Solid({26.9,-75.155,-.872},{8.48,10.455,.138});
        Solid({21.72,-65.85,.14},{.33,.38,.88});
        Solid({22.99,-65.19,.52},{.067,.067,1.26});
        for (int32 Side:{-1,1})
        {
            for (int32 J=Side<0?1:0;J<9;++J)
            {
                if ((Side<0 && (J==2 || J==3 || J==7)) || (Side>0 && (J==0 || J==4 || J==6 || J==8))) continue;
                const FVector Car(26.90+Side*5.91,-65.985-2.29*J,-.73);
                const double Size=Garden.FRandRange(.897f,1.01f);
                const double Angle=Side>0?180.:0.;
                constexpr int32 Paint[]={73,96,70,73,159,90};
                Instance(90,Car,Angle,FVector(Size),Paint[(J*5+Side+1)%6]);
                Solid(Car+FVector(0,0,.637),FVector(1.65,.836,.62)*Size);
            }
            for (int32 J=0;J<10;++J)
            {
                const FVector H(26.9+Side*9.08,-65.81-J*2.052,-.995);
                Hedges.Emplace(FRotator::ZeroRotator,H*100.,FVector(1.01,1.11,Garden.FRandRange(1.25f,1.63f)));
            }
        }
        Instance(82,FVector(14.8,-54.63,-.735),0.,FVector(1.));
        for (int32 J=0;J<3;++J)
            Instance(84,FVector(16.0,-65.54-1.15*J,-.993),-15.f+J*12.f,FVector(.94));
        for (double X:{42.5,53.65})
        {
            House(FVector(X,-73.28,-.995),8.8,7.42,90.);
            Path(X-.98,X+.98,-70.6,-64.69,-.978,true);
            Boundary({X-5.28,-65.44,-.995},{X-1.19,-65.44,-.995},{0.,1.,0.},true,true,false);
            Boundary({X+1.19,-65.44,-.995},{X+5.09,-65.44,-.995},{0.,1.,0.},false,true,false);
            Tree(FVector(X-3.28,-67.46,-.995),.327f);
            Tree(FVector(X+3.32,-81.4,-.995),.448f);
            Tree(FVector(X-2.04,-80.9,-.995),.308f);
        }
        for (int32 J=0;J<7;++J)
        {
            const FVector P(.85+2.17*J,-78.57+Garden.FRandRange(-1.15f,1.12f),-.995);
            if (J%3==2) Cedars.Add(P);
            else Tree(P,Garden.FRandRange(.27f,.42f));
        }
        Elevations(Map);
        AnzuSurvey::Cedars(Map,Cedars);
        AnzuHedges::Gardens(Map,Hedges);
        AnzuSurvey::Frontages(Map,Walls);
        auto* Lanes=NewObject<UProceduralMeshComponent>(Map);
        Lanes->SetupAttachment(Map->GetRootComponent());
        Lanes->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Lanes->SetCastShadow(false);
        Lanes->SetCanEverAffectNavigation(false);
        for (int32 I=0;I<2;++I)
        {
            const auto& Deck=Decks[I];
            Lanes->CreateMeshSection(I,Deck.V,Deck.Tri,Deck.N,Deck.UV,TArray<FColor>(),Deck.Tangents,false);
            Lanes->SetMaterial(I,Map->MaterialAt(I?108:105));
        }
        Lanes->RegisterComponent();
        UE_LOG(LogTemp,Display,TEXT("Anzu quarter: %d houses, %d trees, %d cedars, %d hedges, %d batches"),Houses,Trees,Cedars.Num(),Hedges.Num(),Types.Num());
    }
}
