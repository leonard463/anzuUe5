#include "AnzuCoast.h"
#include "AnzuData.h"
#include "AnzuDistrict.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

namespace AnzuCoast
{
    constexpr double Sea=-19.31;
    const FVector Top(0,0,1),East(1,0,0),South(0,-1,0),Center(0,160,0);
    using FPolygon=TArray<FVector2D,TInlineAllocator<16>>;

    FVector World(FVector V) { return FVector(V.Y,V.X,V.Z); }
    FVector Side(double T) { return FVector(FMath::Cos(T),FMath::Sin(T),0); }
    double Field(double X,double Y,double W)
    {
        return FMath::PerlinNoise2D(FVector2D(X/W+11.945,Y/W+.342));
    }

    struct FSurface
    {
        TArray<FVector> Positions,Normals;
        TArray<FColor> Paint;
        TArray<int32> Indices;
        TArray<FVector2D> UV;
        TArray<FProcMeshTangent> Tangents;
        FVector Origin;
        explicit FSurface(FVector P) : Origin(P) {}

        int32 Add(FVector P,FVector N,FLinearColor Color)
        {
            N=World(N.GetSafeNormal());
            const FVector Axis=FMath::Abs(N.Z)>.97?FVector::RightVector:FVector::UpVector;
            Tangents.Emplace(FVector::CrossProduct(Axis,N).GetSafeNormal(),false);
            Normals.Add(N);
            Paint.Add(Color.ToFColor(false));
            UV.Emplace(.55*P.X,.55*P.Y);
            return Positions.Add(World(P-Origin)*100.);
        }
        void Tri(int32 A,int32 B,int32 C)
        {
            const FVector Normal=FVector::CrossProduct(Positions[B]-Positions[A],Positions[C]-Positions[A]);
            if (FVector::DotProduct(Normal,Normals[A])>0.) { Swap(B,C); }
            Indices.Add(A); Indices.Add(B); Indices.Add(C);
        }
        void Quad(int32 A,int32 B,int32 C,int32 D)
        {
            Tri(A,B,C); Tri(A,C,D);
        }
        void Panel(FVector A,FVector B,FVector C,FVector D,FVector Normal,FLinearColor Base,FLinearColor Edge)
        {
            const int32 K=Add(A,Normal,Base);
            Add(B,Normal,Base); Add(C,Normal,Edge); Add(D,Normal,Edge);
            Quad(K,K+1,K+2,K+3);
        }
        void Tube(FVector A,FVector B,double Radius,FLinearColor Color,int32 Count=8)
        {
            const FVector Axis=(B-A).GetSafeNormal();
            const FVector U=FVector::CrossProduct(Axis,FMath::Abs(Axis.Z)>.96?East:Top).GetSafeNormal();
            const FVector V=FVector::CrossProduct(Axis,U);
            const int32 First=Positions.Num();
            for (int32 I=0;I<Count;++I)
            {
                const double T=2.*UE_PI*I/Count;
                const FVector Ray=U*FMath::Cos(T)+V*FMath::Sin(T);
                const int32 K=Add(A+Ray*Radius,Ray,Color*.85f);
                Add(B+Ray*Radius,Ray,Color);
                if (I) { Quad(K-2,K,K+1,K-1); }
            }
            Quad(Positions.Num()-2,First,First+1,Positions.Num()-1);
        }
        void Spindle(FVector Root,FVector Axis,double Width,double Height,FLinearColor Color,int32 Count)
        {
            Tube(Root,Root+Axis*Height,Width,Color,Count);
            const int32 Ring=Positions.Num()-Count*2;
            const auto Cap=Root+Axis*Height;
            const auto Point=Add(Cap+Axis*FMath::Min(.004,Width*.25),Axis,Color);
            for (int32 I=0;I<Count;++I)
            {
                const auto Outer=World(Positions[Ring+I*2+1])*.01+Origin;
                const auto In=FMath::Lerp(Outer,Cap,.19)+Axis*FMath::Min(.004,Width*.25);
                const auto K=Add(Outer,Axis+(Outer-Cap).GetSafeNormal(),Color);
                Add(In,Axis,Color);
                const auto Previous=K-2;
                if (I)
                {
                    Quad(Previous,K,K+1,Previous+1);
                    Tri(Point,Previous+1,K+1);
                }
            }
            Quad(Point+Count*2-1,Point+1,Point+2,Point+Count*2);
            Tri(Point,Point+Count*2,Point+2);
        }

        void Publish(AAnzuDistrict* Map,int32 Material,float Range,bool bShadow) const
        {
            if (Positions.IsEmpty()) { return; }
            auto* Mesh=NewObject<UProceduralMeshComponent>(Map);
            Mesh->SetupAttachment(Map->GetRootComponent());
            Mesh->SetRelativeLocation(World(Origin)*100.);
            Mesh->SetCanEverAffectNavigation(false);
            Mesh->SetGenerateOverlapEvents(false);
            Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Mesh->SetCastShadow(bShadow);
            Mesh->SetCullDistance(Range);
            if (!bShadow) { Mesh->SetVisibleInRayTracing(false); }
            Mesh->CreateMeshSection(0,Positions,Indices,Normals,UV,Paint,Tangents,false);
            Mesh->SetMaterial(0,Map->MaterialAt(Material));
            Mesh->RegisterComponent();
        }
    };

    struct FHeadland
    {
        static constexpr int32 AxisX=201,AxisY=241;
        static constexpr double MinX=-34.,MinY=120.;
        TArray<float> Z;
        explicit FHeadland(const TSharedPtr<FJsonObject>& Scene)
        {
            Z.Init(-45.f,AxisX*AxisY);
            const auto& Meshes=Scene->GetArrayField(TEXT("meshes"));
            for (int32 Id:{393,434,436,397,450})
            {
                AnzuData::FShape Shape;
                Shape.Load(Meshes[Id]->AsObject());
                auto V=[&](int32 K)
                {
                    const auto& P=Shape.Vertices[Shape.Indices[K]];
                    return FVector((P.X-MinX)*4.,(P.Z-MinY)*4.,P.Y);
                };
                for (int32 K=0;K<Shape.IndexCount;K+=3)
                {
                    const FVector A=V(K),B=V(K+1),C=V(K+2);
                    const int32 X0=FMath::Max(0,FMath::CeilToInt32(FMath::Min3(A.X,B.X,C.X)));
                    const int32 X1=FMath::Min(AxisX-1,FMath::FloorToInt32(FMath::Max3(A.X,B.X,C.X)));
                    const int32 Y0=FMath::Max(0,FMath::CeilToInt32(FMath::Min3(A.Y,B.Y,C.Y)));
                    const int32 Y1=FMath::Min(AxisY-1,FMath::FloorToInt32(FMath::Max3(A.Y,B.Y,C.Y)));
                    if (X1<X0 || Y1<Y0) { continue; }
                    const FVector U=B-A,W=C-A;
                    const double Den=U.X*W.Y-U.Y*W.X;
                    if (FMath::Abs(Den)<.000001) { continue; }
                    for (int32 Y=Y0;Y<=Y1;++Y)
                    {
                        for (int32 X=X0;X<=X1;++X)
                        {
                            const double S=((X-A.X)*W.Y-(Y-A.Y)*W.X)/Den;
                            const double T=((Y-A.Y)*U.X-(X-A.X)*U.Y)/Den;
                            if (S<-.0001 || T<-.0001 || S+T>1.0001) { continue; }
                            auto& H=Z[Y*AxisX+X];
                            H=FMath::Max(H,float(A.Z+S*U.Z+T*W.Z));
                        }
                    }
                }
            }
        }
        double Height(double X,double Y) const
        {
            const double U=(X-MinX)*4.,V=(Y-MinY)*4.;
            const int32 I=FMath::FloorToInt32(U),J=FMath::FloorToInt32(V);
            if (I<0 || I+1>=AxisX || J<0 || J+1>=AxisY) { return -45.; }
            const int32 K=J*AxisX+I;
            return FMath::Lerp(FMath::Lerp(Z[K],Z[K+1],U-I),FMath::Lerp(Z[K+AxisX],Z[K+AxisX+1],U-I),V-J);
        }
    };

    void Trim(FPolygon& Face,const FVector2D& Axis)
    {
        FPolygon Out;
        const double Half=Axis.SizeSquared()*.5;
        FVector2D A=Face.Last();
        double From=FVector2D::DotProduct(A,Axis)-Half;
        for (const FVector2D& B:Face)
        {
            const double To=FVector2D::DotProduct(B,Axis)-Half;
            if ((From>0.)!=(To>0.)) { Out.Add(FMath::Lerp(A,B,From/(From-To))); }
            if (To<=0.) { Out.Add(B); }
            A=B;
            From=To;
        }
        Face=MoveTemp(Out);
    }

    void Talus(FSurface& Out,FVector P,double Size,FRandomStream& R)
    {
        const FLinearColor Stone=FLinearColor(.79f,.76f,.721f)*R.FRandRange(.52f,1.02f);
        const double Angle=R.FRandRange(0.,UE_PI*2.);
        const FVector Peak=P+(Top*R.FRandRange(.38,.86)+Side(Angle)*.24)*Size;
        const int32 Count=R.RandRange(5,8);
        const FVector First=P+Side(Angle)*Size;
        FVector A=First;
        for (int32 I=1;I<=Count;++I)
        {
            const FVector B=I==Count?First:P+(Side(Angle+2.*UE_PI*I/Count)*R.FRandRange(.68,1.03)+Top*R.FRandRange(-.18,.22))*Size;
            const FVector N=FVector::CrossProduct(A-Peak,B-Peak).GetSafeNormal();
            const int32 K=Out.Add(Peak,N,Stone);
            Out.Add(A,N,Stone*.91f);
            Out.Add(B,N,Stone*.85f);
            Out.Tri(K,K+1,K+2);
            Out.Panel(A,B,B-Top*Size*1.4,A-Top*Size*1.4,A+B-P*2.,Stone*.79f,Stone*.44f);
            A=B;
        }
    }

    int32 Tawara(const FHeadland& Ground,FSurface& Out,FRandomStream& Rand)
    {
        constexpr int32 Width=33,Length=61;
        TArray<FVector2D> Nuclei;
        for (int32 Row=0;Row<Length;++Row)
        {
            for (int32 Col=0;Col<Width;++Col)
            {
                Nuclei.Emplace(-34.+.872*Col+(Row%2)*.436+Rand.FRandRange(-.152,.152),
                               128.+Row*.76+Rand.FRandRange(-.134,.134));
            }
        }
        int32 Created=0;
        for (int32 Row=2;Row<Length-2;++Row)
        {
            for (int32 Col=2;Col<Width-2;++Col)
            {
                const FVector2D P=Nuclei[Row*Width+Col];
                const double X=P.X,Y=P.Y;
                const double Base=Ground.Height(X,Y);
                const double D=FMath::Min3(
                    FVector2D((X+19.)/7.3,(Y-152.)/10.2).Size(),
                    FVector2D((X+24.)/6.,(Y-166.)/5.9).Size(),
                    FVector2D((X+20.)/5.7,(Y-135.)/4.9).Size());
                const double Waste=Field(X,Y,4.75);
                if (Base>-.6 || D>1.+.35*Waste || X> -12.2 || X< -30.) { continue; }
                const double Break=Field(X,Y,8.)*1.4+Field(X,Y,2.1)*.53;
                const double Reach=-X+Break-4.2*FMath::SmoothStep(160.,166.,Y);
                double H=-1.8-4.6*FMath::SmoothStep(15.4,17.65,Reach)-5.8*FMath::SmoothStep(19.52,21.2,Reach)
                    -4.63*FMath::SmoothStep(22.3,24.1,Reach);
                H+=Break+Rand.FRandRange(-.67,.55)-FMath::SmoothStep(.66,1.21,D)*4.2;
                H=FMath::Min(H,Base+7.6+1.35*Waste);
                if (Rand.FRand()<.21f) { H-=Rand.FRandRange(.49,2.67); }
                if (Base<Sea-3.5) { H=FMath::Min(H,Sea+1.5+Break); }
                if (H<Base+.092 || H<Sea-.38) { continue; }
                FPolygon Face={{-1.4,-1.4},{1.4,-1.4},{1.4,1.4},{-1.4,1.4}};
                for (int32 J=-2;J<=2;++J)
                {
                    for (int32 I=-2;I<=2;++I)
                    {
                        if (!I && !J) { continue; }
                        Trim(Face,Nuclei[(Row+J)*Width+Col+I]-P);
                    }
                }
                ++Created;
                const double Bottom=FMath::Max(Sea-2.,Base-3.1);
                const double Tilt=Rand.FRandRange(.062,.162)+.095*Waste;
                const double Cut=Rand.FRandRange(-.51,.69);
                const double Slope=Rand.FRandRange(-.55,.49);
                const double Skew=.108*Field(X,Y,5.);
                const float Hue=Rand.FRandRange(.53f,.92f);
                const FLinearColor Stone=FLinearColor(.87f,.88f,.897f)*Hue;
                const FVector Crest(X,Y,H);
                if (Rand.FRand()<(H>-5.0 ? .47f : .20f)) { Talus(Out,Crest,Rand.FRandRange(.19,.55),Rand); }
                auto Wear=[&](FVector2D V){ return Field(X+V.X,Y+V.Y,.48); };
                auto Lip=[&](FVector2D V,double Scale)
                {
                    return Crest+FVector(V.X*Scale,V.Y*Scale,(V.X*Cut+V.Y*Slope+.18*Wear(V))*Scale);
                };
                const FVector Normal=FVector(-Cut,-Slope,1).GetSafeNormal();
                const int32 Cap=Out.Add(Crest+Top*Rand.FRandRange(0.,.054),Normal,Stone*1.13f);
                const double Channel=Rand.FRandRange(.047,.21);
                const double Part=FMath::Lerp(H,Bottom,Rand.FRandRange(.23,.63));
                const double Crack=Rand.FRand()<.34f?Rand.FRandRange(.033,.125):.0;
                auto Split=[&](FVector2D V){ return Part-.71*V.X+.39*V.Y+.22*Wear(V); };
                auto Offset=[&](double Height)
                {
                    return FVector(Tilt,Skew,-1.)*(H-Height);
                };
                FVector2D A=Face.Last();
                for (const auto& B:Face)
                {
                    const FVector SideNormal=FVector(B.Y-A.Y,A.X-B.X,(B.Y-A.Y)*Tilt+(A.X-B.X)*Skew).GetSafeNormal();
                    const FVector L=Lip(A,.73+.24*Wear(A)),R=Lip(B,.73+.24*Wear(B));
                    const int32 Corner=Out.Add(L,Normal+SideNormal*.16,Stone*1.06f);
                    Out.Add(R,Normal+SideNormal*.16,Stone*1.04f);
                    Out.Tri(Cap,Corner,Corner+1);
                    const FVector Ledge=Lip(A,.957)-Top*Channel,Redge=Lip(B,.957)-Top*Channel;
                    Out.Panel(L,R,Redge,Ledge,Normal+SideNormal,Stone,Stone*.92f);
                    FVector P0=Lip(A,.957+.12*Wear(A))+Offset(Split(A));
                    FVector P1=Lip(B,.957+.12*Wear(B))+Offset(Split(B));
                    const FVector Wall=SideNormal+Top*(.14*Wear(A));
                    Out.Panel(Ledge,Redge,P1,P0,Wall,Stone*.91f,Stone*.77f);
                    if (Crack>0.)
                    {
                        const FVector L0=Lip(A,.94-Crack)+Offset(Split(A)-Crack*.5);
                        const FVector L1=Lip(B,.94-Crack)+Offset(Split(B)-Crack*.5);
                        Out.Panel(P0,P1,L1,L0,SideNormal-Top,Stone*.7f,Stone*.24f);
                        P0=Lip(A,.972)+Offset(Split(A)-Crack);
                        P1=Lip(B,.972)+Offset(Split(B)-Crack);
                        Out.Panel(L0,L1,P1,P0,SideNormal+Top,Stone*.37f,Stone*.85f);
                    }
                    Out.Panel(P0,P1,Lip(B,.993)+Offset(Bottom),Lip(A,.993)+Offset(Bottom),SideNormal,Stone*.82f,Stone*.49f);
                    A=B;
                }
            }
        }
        return Created;
    }

    void Beacon(FSurface& Stone,FSurface& Steel,FSurface& Joints)
    {
        const FLinearColor White(.87f,.88f,.855f),Grout(.55f,.58f,.583f),Grey(.36f,.41f,.431f);
        const FLinearColor Alloy(.55f,.58f,.599f),Graphite(.105f,.135f,.166f);
        auto Front=[](double A) { return FVector(FMath::Sin(A),-FMath::Cos(A),0.); };
        auto Skin=[](double H) { return 2.065-(H-6.48)*.03174; };
        auto Body=[&](double Angle,double H) { return Center+Front(Angle)*(Skin(H)+.0028)+Top*H; };
        auto Bead=[&](FSurface& Mesh,double H,double R,double H2,double R2,FLinearColor C)
        {
            for (int32 I=0;I<96;++I)
            {
                const double T=I*(2.*UE_PI/96.);
                const FVector A=Side(T),B=Side(T+2.*UE_PI/96.);
                const FVector N=(A+B)*(.5*(H2-H))+Top*(R-R2);
                Mesh.Panel(Center+A*R+Top*H,Center+B*R+Top*H,Center+B*R2+Top*H2,Center+A*R2+Top*H2,N,C*.81f,C);
            }
        };
        auto Covered=[](double Angle,double H)
        {
            const double A=FMath::Abs(FMath::UnwindRadians(Angle));
            return (A<.51 && H<9.075) || (A<.17 && H>17.89 && H<18.81);
        };
        constexpr double Step=2.*UE_PI/96.;
        for (int32 Row=0;Row<66;++Row)
        {
            const double H=6.522+.192*Row;
            for (int32 I=0;I<96;++I)
            {
                const double A=I*Step;
                if (Covered(A+Step*.5,H)) { continue; }
                const FLinearColor Mortar=Grout*float(.94+.08*FMath::Cos(A*3.+H*.6));
                Joints.Panel(Body(A,H),Body(A+Step,H),Body(A+Step,H+.004),Body(A,H+.004),Front(A+Step*.5),Mortar,Mortar);
                if ((I%2)==0 && !Covered(A,H+.192))
                {
                    Joints.Panel(Body(A,H+.004),Body(A+.002,H+.004),Body(A+.002,H+.192),Body(A,H+.192),Front(A),Mortar,Mortar);
                }
            }
        }
        auto FrontPoint=[](double X,double H,double R) { return Center+East*X+Top*H+South*R; };
        auto Sill=[&](double X,double H,double R,double W,double Lift,double Depth)
        {
            const FVector A=FrontPoint(X-W,H,R),B=FrontPoint(X+W,H,R);
            Stone.Panel(A,B,B+Top*Lift,A+Top*Lift,South,Grout,White);
            const FVector Back=-South*Depth+Top*.022;
            Stone.Panel(A+Top*Lift,B+Top*Lift,B+Top*Lift+Back,A+Top*Lift+Back,Top+South*.13,White,White);
            Stone.Panel(A,B,B+Back,A+Back,-Top,Grout,Grey);
            for (double Sign:{-1.,1.})
            {
                const FVector E=Sign<0?A:B;
                Stone.Panel(E,E+Back,E+Back+Top*Lift,E+Top*Lift,East*Sign,Grout,White);
            }
        };
        Sill(0.,17.928,1.945,.346,.057,.29);
        Sill(0.,18.702,1.901,.316,.039,.26);
        Steel.Tube(FrontPoint(-.215,18.344,1.818),FrontPoint(.215,18.344,1.818),.013,Alloy);
        Steel.Tube(FrontPoint(0,18.03,1.814),FrontPoint(0,18.66,1.814),.012,Alloy);
        for (double S:{-1.,1.})
        {
            Steel.Tube(FrontPoint(S*.203,18.03,1.82),FrontPoint(S*.203,18.66,1.82),.016,Grey);
            Steel.Tube(FrontPoint(S*.748,6.48,2.237),FrontPoint(S*.748,8.719,2.237),.013,Grey);
            for (double H:{6.65,7.04,7.61,8.22,8.57})
            {
                Steel.Tube(FrontPoint(S*.772,H,2.23),FrontPoint(S*.772,H,2.249),.012,Graphite);
            }
            for (int32 I=0;I<10;++I)
            {
                const double X=S*.898,Y=6.537+I*.216;
                Joints.Panel(FrontPoint(X-.141,Y,2.29),FrontPoint(X+.141,Y,2.29),FrontPoint(X+.141,Y+.004,2.29),FrontPoint(X-.141,Y+.004,2.29),South,Grout,Grout);
            }
            const double A=S*.89;
            const auto Drain=[&](double H){ return Center+Front(A)*(Skin(H)+.047)+Top*H; };
            Steel.Tube(Drain(6.58),Drain(19.38),.031,White,12);
            for (double H=7.;H<19.3;H+=1.74)
            {
                Steel.Tube(Drain(H),Drain(H+.04),.039,Grey,12);
                Steel.Tube(Drain(H),Drain(H)-Front(A)*.06,.021,Alloy);
            }
        }
        for (int32 I=0;I<5;++I)
        {
            const double H=5.696+I*.196;
            const double R=4.462-I*.39;
            for (int32 J=0;J<3;++J)
            {
                const double Edge=R-.019-.024*J;
                Steel.Tube(FrontPoint(-1.07,H+.003,Edge),FrontPoint(1.07,H+.003,Edge),.0048,Grey,5);
            }
        }
        for (int32 Sign:{-1,1})
        {
            const auto Ray=Front(.89*Sign);
            const auto Outlet=Center+Ray*(Skin(6.58)+.047)+Top*6.58;
            Steel.Tube(Outlet+Top*.03,Outlet+Ray*.156-Top*.077,.034,White,14);
            Steel.Spindle(Outlet+Ray*.156-Top*.077,-Top,.032,.013,Graphite,14);
            const auto Shoe=Center+Ray*2.259+Top*6.483;
            const auto Along=FVector::CrossProduct(Top,Ray);
            for (int32 K=-4;K<=4;++K)
            {
                const auto C=Shoe+Along*(K*.021);
                Steel.Tube(C-Ray*.071,C+Ray*.071,.0044,Grey,5);
            }
            for (double H:{6.74,8.27})
            {
                const auto Seat=FrontPoint(Sign*.796,H,2.289);
                for (double Offset:{-.072,.072})
                {
                    Steel.Spindle(Seat+Top*Offset,South,.016,.014,Alloy,10);
                    Steel.Spindle(Seat+Top*Offset+South*.014,South,.007,.006,Graphite,6);
                }
            }
        }
        for (int32 I=-8;I<=8;++I)
        {
            const double Angle=UE_DOUBLE_PI*(1.+I*20.1/180.);
            const auto Out=Side(Angle);
            const auto Axis=FVector::CrossProduct(Top,Out);
            const auto Base=Center+Out*2.543+Top*19.906;
            Steel.Spindle(Base-Top*.002,Top,.081,.018,Graphite,20);
            Steel.Spindle(Base+Top*.016,Top,.049,.045,Alloy,16);
            for (double S:{-1.,1.})
                Steel.Spindle(Base+Top*.018+Axis*(.064*S),Top,.009,.011,Alloy,6);
            for (double H:{20.216,20.596,20.968})
            {
                const auto At=Center+Out*2.543+Top*H;
                const double R=H>20.9?.041:.032;
                const auto A=At-Axis*.047;
                Steel.Tube(A,At+Axis*.047,R,Graphite,12);
                Steel.Spindle(At+Out*(R-.004),Out,.008,.009,Alloy,6);
            }
        }
        Bead(Steel,19.65,2.652,19.676,2.661,Grey);
        Bead(Stone,19.676,2.661,19.692,2.65,White);
        Bead(Steel,19.861,2.658,19.889,2.663,Alloy);
        Bead(Steel,21.45,1.147,21.469,1.111,Graphite);
        Bead(Steel,22.946,1.129,22.975,1.172,Alloy);
        Bead(Steel,23.078,1.227,23.103,1.217,Grey);
        Bead(Steel,21.346,1.154,21.365,1.173,Alloy);
        Bead(Steel,21.365,1.173,21.395,1.173,Grey);
        Bead(Steel,21.395,1.173,21.409,1.148,Graphite);
        Bead(Steel,23.773,.315,23.796,.319,Alloy);
        Bead(Steel,23.796,.319,23.842,.293,Graphite);
        for (int32 I=0;I<36;++I)
        {
            const double Angle=I*UE_DOUBLE_PI/18.;
            const auto R=Side(Angle);
            const auto U=Side(Angle+UE_DOUBLE_PI*.5);
            const auto Base=Center+Top*20.862+R*1.327;
            const auto Bottom=Base+R*.003;
            const auto A=Bottom-U*.061,B=Bottom+U*.061;
            Steel.Panel(A-R*.012,B-R*.012,B,A,-Top,Grey,Alloy);
            for (double S:{-1.,1.})
            {
                const auto End=Bottom+U*(S*.061);
                Steel.Panel(End-R*.012,End,End+Top*.065,End-R*.012+Top*.065,U*S,Grey,Alloy);
            }
            Steel.Panel(A,B,B+Top*.065,A+Top*.065,R,Graphite,Grey);
            Steel.Panel(A+Top*.065,B+Top*.065,B+Top*.057+R*.029,A+Top*.057+R*.029,Top,White,Alloy);
            for (int32 J=1;J<4;++J)
            {
                const auto H=Top*(J*.015);
                Steel.Tube(A+H+R*.007,B+H+R*.007,.0036,Alloy,5);
            }
        }
        constexpr double Heights[]={23.081,23.149,23.238,23.39,23.553,23.684,23.746,23.774};
        constexpr double Radii[]={1.221,1.182,1.062,.926,.756,.564,.416,.318};
        for (int32 Rib=0;Rib<12;++Rib)
        {
            const double A=Rib*UE_PI/6.;
            const FVector V=Side(A);
            for (int32 J=0;J<7;++J)
            {
                const auto P=[&](int32 I){return Center+V*(Radii[I]+.005)+Top*Heights[I];};
                Steel.Tube(P(J),P(J+1),.012,White);
            }
            for (double Z:{21.484,22.944})
            {
                const FVector Plate=Center+V*1.113+Top*Z;
                Steel.Spindle(Plate,V,.018,.021,Alloy,8);
            }
            const FVector Jamb=Center+V*1.11;
            Steel.Tube(Jamb+Top*21.451,Jamb+Top*22.977,.009,Grey,6);
            for (double H:{21.62,22.18,22.8})
            {
                Steel.Spindle(Jamb+Top*H,V,.011,.014,White,8);
            }
        }
        for (int32 I=0;I<24;++I)
        {
            const FVector V=Side(I*2.*UE_PI/24.);
            const FVector Start=Center+V*2.654+Top*19.731;
            Steel.Spindle(Start,V,.023,.011,Grey,12);
            Steel.Spindle(Start+V*.013,V,.014,.009,Alloy,6);
        }
    }

    void Daffodil(FSurface& Out,FVector Root,FRandomStream& R,bool bBloom)
    {
        const double Size=R.FRandRange(.72,1.17);
        const double Rotation=R.FRandRange(0.,2.*UE_PI);
        const FLinearColor Green=FMath::Lerp(FLinearColor(.045f,.12f,.031f),FLinearColor(.165f,.298f,.082f),R.FRand());
        const FVector Draft(.058,-.013,0);
        for (int32 I=0;I<6;++I)
        {
            const FVector V=Side(Rotation+2.41*I);
            const FVector D=FVector::CrossProduct(Top,V)*R.FRandRange(.006,.013);
            const FVector Begin=Root+V*.025;
            const double Height=Size*R.FRandRange(.19,.38);
            const FVector Mid=Begin+Top*(.61*Height)+(V*.041+Draft*.36)*Size;
            const FVector End=Begin+Top*Height+(V*R.FRandRange(.074,.217)+Draft)*Size;
            const int32 K=Out.Add(Begin-D,Top-V,Green*.42f);
            Out.Add(Begin+D,Top-V,Green*.42f);
            Out.Add(Mid-D,Top-V,Green);
            Out.Add(Mid+D,Top-V,Green);
            Out.Add(End,Top,Green*1.28f);
            Out.Quad(K,K+1,K+3,K+2);
            Out.Tri(K+2,K+3,K+4);
        }
        if (!bBloom) { return; }
        const FVector Joint=Root+Top*(.39*Size)+Draft;
        Out.Tube(Root,Joint,.0038,Green,4);
        const FLinearColor Cream(.93f,.914f,.816f),Gold(.95f,.514f,.026f);
        for (int32 I=0;I<2;++I)
        {
            const FVector Facing=(Side(Rotation+2.8*I)+Top*R.FRandRange(.14,.46)).GetSafeNormal();
            const FVector U=FVector::CrossProduct(Facing,Top).GetSafeNormal();
            const FVector V=FVector::CrossProduct(U,Facing);
            const FVector Head=Joint+Facing*.047+Top*(I*.021);
            Out.Tube(Joint,Head,.0022,Green,4);
            for (int32 Leaf=0;Leaf<6;++Leaf)
            {
                const double T=Leaf*UE_PI/3.;
                const FVector Ray=U*FMath::Cos(T)+V*FMath::Sin(T);
                const FVector Width=FVector::CrossProduct(Ray,Facing)*.0078;
                const FVector Neck=Head+Ray*.013+Facing*.002;
                const FVector Tip=Head+Ray*R.FRandRange(.019,.024)+Facing*.006;
                Out.Panel(Head,Neck-Width,Tip,Neck+Width,Facing,Cream*.78f,Cream);
            }
            Out.Tube(Head+Facing*.001,Head+Facing*.011,.0068,Gold,6);
            const FVector Tip=Head+Facing*.009;
            Out.Panel(Tip-U*.005,Tip-V*.005,Tip+U*.005,Tip+V*.005,Facing,Gold*.57f,Gold);
        }
    }

    void Scrub(FSurface& Sprigs,FSurface& Plants,FVector Root,double Size,FRandomStream& R)
    {
        const double Rotation=R.FRandRange(0.,UE_PI*2.);
        const FLinearColor Tint=FMath::Lerp(FLinearColor(.42f,.54f,.34f),FLinearColor(.87f,.92f,.61f),R.FRand());
        for (int32 I=0;I<10;++I)
        {
            const FVector Direction=Side(Rotation+2.4*I);
            const FVector Across=FVector::CrossProduct(Top,Direction);
            const FVector Branch=(Direction*R.FRandRange(.17,.72)+Top*R.FRandRange(.51,1.01)+East*.17)*Size;
            const FVector A=Root+Direction*(.09*Size);
            const FVector B=A+Branch;
            const FVector Width=Across*(Size*.42);
            const FVector Normal=Top+Direction*.75;
            const double U=R.FRand()<.50f?.245:.743;
            const int32 K=Sprigs.Add(A-Width,Normal,Tint*.37f);
            Sprigs.UV.Last()={U-.222,.475};
            Sprigs.Add(A+Width,Normal,Tint*.37f);
            Sprigs.UV.Last()={U+.222,.475};
            Sprigs.Add(B+Width,Normal,Tint);
            Sprigs.UV.Last()={U+.222,.012};
            Sprigs.Add(B-Width,Normal,Tint);
            Sprigs.UV.Last()={U-.222,.012};
            Sprigs.Quad(K,K+1,K+2,K+3);
            if (I>=3 || Size<.54) { continue; }
            Plants.Tube(Root,B,.012*Size,FLinearColor(.115f,.078f,.046f),4);
            const FLinearColor Green=FLinearColor(.068f,.167f,.032f)*R.FRandRange(.79f,1.49f);
            for (int32 J=0;J<10;++J)
            {
                const FVector Stem=FMath::Lerp(Root,B,.46+.06*J);
                const FVector Axis=Side(Rotation+I*2.4+J*2.72);
                const FVector Leaf=(Axis+Top*R.FRandRange(.08,.45))*R.FRandRange(.086,.157);
                const FVector Span=FVector::CrossProduct(Top,Leaf)*.236;
                const FVector Mid=Stem+Leaf*.57+Top*.017;
                Plants.Panel(Stem,Mid-Span,Stem+Leaf,Mid+Span,Top-Axis*.25,Green*.66f,Green);
            }
        }
    }

    int32 Escarpment(const FHeadland& Ground,FSurface& Sprigs,FSurface& Plants,FSurface& Rock,FRandomStream& R)
    {
        int32 Made=0;
        for (int32 I=0;I<395;++I)
        {
            const double X=(I%3==0?1.:-1.)*R.FRandRange(5.7,16.1);
            const double Y=R.FRandRange(125.,176.);
            const double Height=Ground.Height(X,Y);
            if (Height< -12.) { continue; }
            const double Cover=Field(X,Y,3.6);
            if (Height<.45 && R.FRand()<.58f)
                { Talus(Rock,{X,Y,Height},R.FRandRange(.41,1.32),R); }
            if (Height< -6. || Cover<-.32) { continue; }
            for (int32 J=0;J<9;++J)
            {
                const FVector Spot=FVector(X,Y,0)+Side(R.FRandRange(0.,2.*UE_PI))*R.FRandRange(.08,1.97);
                const double A=Spot.X,B=Spot.Y;
                if (FMath::Abs(A)<5.7 || FVector::Dist2D(Spot,Center)<6.24) { continue; }
                const double Z=Ground.Height(A,B);
                if (Z< -6. || FMath::Abs(Ground.Height(A+.23,B)-Z)>.83 || FMath::Abs(Ground.Height(A,B+.23)-Z)>.83) { continue; }
                const FVector Root(A,B,Z);
                if (J<5)
                {
                    const double Size=R.FRandRange(.51,1.2)*(.84+.45*Cover);
                    Scrub(Sprigs,Plants,Root-Top*(.12*Size),Size,R);
                }
                else { Daffodil(Plants,Root-Top*.046,R,false); }
                ++Made;
            }
        }
        return Made;
    }

    int32 Verge(const FHeadland& Ground,FSurface& Plants,FRandomStream& Rand)
    {
        int32 Made=0;
        for (int32 I=0;I<94;++I)
        {
            const double X=(I%2==0?-1.:1.)*Rand.FRandRange(1.76,9.8);
            const double Y=Rand.FRandRange(132.,170.);
            for (int32 J=0;J<23;++J)
            {
                const FVector Spot=FVector(X,Y,0)+Side(Rand.FRandRange(0.,UE_PI*2.))*FMath::Sqrt(Rand.FRand())*Rand.FRandRange(.75,2.45);
                const double A=Spot.X,B=Spot.Y;
                if ((B<157.9 && FMath::Abs(A)<1.61) || FVector::Dist2D(Spot,Center)<5.86 || B<130.) { continue; }
                const double Height=Ground.Height(A,B);
                if (Height<.86 || FMath::Abs(Height-Ground.Height(A+.29,B))>.195 || FMath::Abs(Height-Ground.Height(A,B+.29))>.195) { continue; }
                const double Hue=Field(A,B,2.45);
                if (Rand.FRand()>.69+Hue*.38) { continue; }
                Daffodil(Plants,Spot+Top*(Height-.024),Rand,Rand.FRand()<.46+Hue*.42);
                ++Made;
            }
        }
        return Made;
    }
}

void AnzuCoast::Dress(AAnzuDistrict* Map,const TSharedPtr<FJsonObject>& Scene)
{
    FRandomStream Rand(351010);
    const FHeadland Ground(Scene);
    FSurface Rock({-20,152,-8}),Tiles(Center),TrimMetal(Center),Grout(Center),Flowers({0,151,5});
    const int32 Columns=Tawara(Ground,Rock,Rand);
    Beacon(Tiles,TrimMetal,Grout);
    FSurface Sprigs({-3,151,0});
    int32 Blooms=Verge(Ground,Flowers,Rand);
    Blooms+=Escarpment(Ground,Sprigs,Flowers,Rock,Rand);
    Sprigs.Publish(Map,206,15500.f,false);
    Rock.Publish(Map,201,34000.f,true);
    Tiles.Publish(Map,215,13000.f,true);
    TrimMetal.Publish(Map,222,13500.f,true);
    Grout.Publish(Map,214,5700.f,false);
    Flowers.Publish(Map,179,7300.f,false);
    UE_LOG(LogTemp,Display,TEXT("Anzu Tsumekizaki: columns=%d plants=%d triangles=%d"),Columns,Blooms,
        (Rock.Indices.Num()+Tiles.Indices.Num()+TrimMetal.Indices.Num()+Grout.Indices.Num()+Flowers.Indices.Num()+Sprigs.Indices.Num())/3);
}
