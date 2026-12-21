#include "AnzuHorizon.h"
#include "AnzuDistrict.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace AnzuBay
{
    constexpr double Sea = -10.5;
    const FVector Up(0,0,1), East(1,0,0), North(0,1,0);

    FVector UEPoint(const FVector& V)
    {
        return FVector(V.Y,V.X,V.Z)*100.;
    }

    double Noise(double X, double Y, double W)
    {
        return FMath::PerlinNoise2D(FVector2D(X/W+7.39,Y/W+5.28));
    }

    double Margin(double X,double Y)
    {
        auto Outside = [X,Y](double X0,double X1,double Y0,double Y1)
        {
            return FMath::Max(FMath::Max(X0-X,X-X1),FMath::Max(Y0-Y,Y-Y1));
        };
        return FMath::Min3(Outside(-377,4,-122,60),Outside(-125,-55,-443,-119),Outside(-176,-5,-492,-343));
    }

    double SurveyedRise(double X,double Y)
    {
        static constexpr int16 Decimetres[85][55]={
#include "AnzuRelief.inl"
        };
        const double Easting=FMath::Clamp(50.+X*1.55/25.,0.,54.);
        const double Northing=FMath::Clamp(56.+Y*1.55/25.,0.,84.);
        const int32 I=FMath::Min(53,FMath::FloorToInt(Easting));
        const int32 J=FMath::Min(83,FMath::FloorToInt(Northing));
        auto Row=[&](int32 R)
        {
            return FMath::Lerp(double(Decimetres[R][I]),double(Decimetres[R][I+1]),Easting-I);
        };
        return FMath::Lerp(Row(J),Row(J+1),Northing-J)*.1;
    }

    double Land(double X,double Y)
    {
        const double D = Margin(X,Y);
        const double Fall = FMath::SmoothStep(226.,280.,-X);
        const double Base = -1.35-8.1*Fall;
        const double NorthDock=FMath::SmoothStep(63.,274.,Y);
        const double Rise=SurveyedRise(X,Y);
        const double Elevation=Sea+FMath::Max(1.72,.52*Rise)+.57*Noise(X,Y,17.)+.21*Noise(X,Y,7.);
        const double Shoulder=FMath::Lerp(Base,Elevation,FMath::SmoothStep(1.,82.,D));
        const double Plateau=FMath::Lerp(Shoulder,Sea+1.98,NorthDock*FMath::SmoothStep(-120.,-5.,X));
        const double Bay=-4.-34.*FMath::SmoothStep(54.,149.,-Y)-8.*NorthDock;
        const double ShoreStart=Bay+(6.+21.*FMath::SmoothStep(80.,240.,-Y))*Noise(X,Y,54.);
        const double Shore=FMath::SmoothStep(0.,29.+14.*FMath::SmoothStep(60.,180.,FMath::Abs(Y)),X-ShoreStart);
        return FMath::Lerp(Plateau,Sea-8.,Shore);
    }

    struct FSurface
    {
        TArray<FVector> Points,Normals;
        TArray<FVector2D> UV;
        TArray<FColor> Colors;
        TArray<int32> Triangles;

        int32 Add(const FVector& P,const FVector& Normal,const FLinearColor& C)
        {
            Normals.Add(FVector(Normal.Y,Normal.X,Normal.Z).GetSafeNormal());
            UV.Add(FVector2D(P.X,P.Y)*.0028);
            Colors.Add(C.ToFColor(false));
            return Points.Add(UEPoint(P));
        }
        void Face(int32 A,int32 B,int32 C,int32 D)
        {
            Triangles.Add(A); Triangles.Add(B); Triangles.Add(C);
            Triangles.Add(A); Triangles.Add(C); Triangles.Add(D);
        }
        void Quad(FVector A,FVector B,FVector C,FVector D,FLinearColor Tint)
        {
            const FVector N = FVector::CrossProduct(B-A,C-A).GetSafeNormal();
            const int32 I=Add(A,N,Tint);
            Add(B,N,Tint); Add(C,N,Tint); Add(D,N,Tint);
            Face(I,I+1,I+2,I+3);
        }
        void Beam(FVector A,FVector B,double Width,double Depth,FLinearColor C)
        {
            const FVector Dir=(B-A).GetSafeNormal();
            const FVector X=FVector::CrossProduct(FMath::Abs(Dir.Z)>.93?North:Up,Dir).GetSafeNormal()*(Width*.5);
            const FVector Y=FVector::CrossProduct(Dir,X).GetSafeNormal()*(Depth*.5);
            Quad(A-X-Y,A+X-Y,B+X-Y,B-X-Y,C);
            Quad(A+X-Y,A+X+Y,B+X+Y,B+X-Y,C*.9f);
            Quad(A+X+Y,A-X+Y,B-X+Y,B+X+Y,C);
            Quad(A-X+Y,A-X-Y,B-X-Y,B-X+Y,C*.87f);
            Quad(B-X-Y,B+X-Y,B+X+Y,B-X+Y,C);
            Quad(A-X+Y,A+X+Y,A+X-Y,A-X-Y,C*.72f);
        }
        UProceduralMeshComponent* Submit(AActor* Owner,UMaterialInterface* Material)
        {
            auto* Component=NewObject<UProceduralMeshComponent>(Owner);
            Component->SetupAttachment(Owner->GetRootComponent());
            Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Component->SetCanEverAffectNavigation(false);
            Component->SetCastShadow(false);
            Component->CreateMeshSection(0,Points,Triangles,Normals,UV,Colors,TArray<FProcMeshTangent>(),false);
            Component->SetMaterial(0,Material);
            Component->RegisterComponent();
            return Component;
        }
    };

    const FLinearColor Amber(1.f,.55f,.208f),Arc(.55f,.82f,1.f),Beacon(1.f,.029f,.007f);

    void Flare(FSurface& Lights, FVector P, FLinearColor C, double Radius)
    {
        const FVector R=Up*Radius;
        for (FVector Axis:{East,North})
        {
            Lights.Quad(P-Axis*Radius,P-R,P+Axis*Radius,P+R,C);
        }
    }

    void Pad(FSurface& M,FVector A,double Width,double Length,FLinearColor C)
    {
        const auto W=East*(Width*.5),D=North*(Length*.5);
        M.Quad(A-W-D,A+W-D,A+W+D,A-W+D,C);
    }

    void Glow(FSurface& Lights,FVector P,double Width,double Depth,FLinearColor C)
    {
        const int32 Center=Lights.Add(P,Up,C);
        C.A=0;
        for (int32 I=0;I<=10;++I)
        {
            const double A=I*.2*UE_DOUBLE_PI;
            const int32 K=Lights.Add(P+East*(FMath::Cos(A)*Width)+North*(FMath::Sin(A)*Depth),Up,C);
            if (I)
            {
                Lights.Triangles.Add(Center);
                Lights.Triangles.Add(K-1);
                Lights.Triangles.Add(K);
            }
        }
    }

    void Relief(FSurface& Ground,FSurface& Water)
    {
        constexpr int32 Columns=143, Rows=221;
        for (int32 J=0;J<Rows;++J)
        {
            for (int32 I=0;I<Columns;++I)
            {
                const double X=(I-132)*6., Y=(J-149)*6.;
                const FVector Normal(Land(X-2,Y)-Land(X+2,Y),Land(X,Y-2)-Land(X,Y+2),4.);
                const double Height=Land(X,Y);
                const float Patch=float(.48+.48*Noise(X,Y,49)+.25*Noise(X,Y,14));
                const auto Vegetation=FMath::Lerp(FLinearColor(.036f,.092f,.049f),FLinearColor(.158f,.257f,.086f),Patch);
                const auto Tint=FMath::Lerp(Vegetation,FLinearColor(.156f,.174f,.146f),float(FMath::SmoothStep(2.,8.,Normal.Size2D())));
                const int32 K=Ground.Add(FVector(X,Y,Height),Normal,Tint);
                if (I && J) { Ground.Face(K-Columns-1,K-Columns,K,K-1); }
            }
        }
        for (int32 Layer=0;Layer<3;++Layer)
        {
            // Set the graded shore behind the island wharves. Continue over the crest
            // to avoid the visible straight edge of the old open ribbon.
            constexpr int32 N=896,Bands=16;
            const auto Shade=FMath::Lerp(FLinearColor(.057f,.117f,.092f),FLinearColor(.124f,.196f,.242f),Layer*.5f);
            for (int32 I=0;I<=N;++I)
            {
                const double A=I*2.*PI/N;
                const double X=FMath::Cos(A),Y=FMath::Sin(A);
                const double Inland=FMath::SmoothStep(-.36,.85,-X);
                const double Rise=Noise(X+Layer,Y,.28);
                const double Foot=1430.+Layer*451.+Rise*82.+Noise(X,Y+Layer,.105)*34.;
                const double Height=9.+Inland*23.+(7.+15.*Inland)*Layer+Rise*17.;
                const FVector Radial(X,Y,0);
                for (int32 Band=0;Band<=Bands;++Band)
                {
                    const double T=double(Band)/Bands;
                    const double Fold=Noise(X+.19*T,Y-.083*T+Layer,.063);
                    const double Rill=Noise(X+.064*T,Y+Layer,.013);
                    const double Gully=FMath::Abs(Noise(X+.1*T+Layer,Y,.045));
                    const double Profile=FMath::Pow(FMath::Max(0.,FMath::Sin(PI*T)),1.3);
                    const double Z=Sea-5.+Profile*(Height+8.+Fold*10.+Rill*4.1-Gully*11.);
                    const FVector V=Radial*(Foot+T*356.+38.*Fold+9.*Rill)+Up*Z;
                    const float Light=float(.85+.31*Fold+.26*Rill-.28*Gully+.14*T);
                    const int32 K=Ground.Add(V,Up,Shade*Light);
                    if (I && Band)
                    {
                        const int32 Prev=K-Bands-1;
                        Ground.Face(Prev-1,Prev,K,K-1);
                        const FVector FaceNormal=FVector::CrossProduct(Ground.Points[Prev]-Ground.Points[K],
                            Ground.Points[K-1]-Ground.Points[K]).GetSafeNormal();
                        const FVector Slope=FaceNormal.Z<0?-FaceNormal:FaceNormal;
                        Ground.Normals[K]=(Ground.Normals[K]+Slope*2.).GetSafeNormal();
                        Ground.Normals[Prev]=(Ground.Normals[Prev]+Slope).GetSafeNormal();
                    }
                }
            }
        }
        const FLinearColor Depth(.025f,.138f,.207f);
        Ground.Quad({-2600,-2700,Sea-2.},{2460,-2700,Sea-2.},{2460,2510,Sea-2.},{-2600,2510,Sea-2.},Depth);
        constexpr int32 Count=209,WaterRows=219;
        for (int32 J=0;J<WaterRows;++J)
        {
            for (int32 I=0;I<Count;++I)
            {
                const double X=I*25.-2600.,Y=J*25.-2725.;
                const FVector N(Noise(X,Y,36)*.024,Noise(X+77,Y,62)*.034,1.);
                const int32 K=Water.Add(FVector(X,Y,Sea+Noise(X,Y,88)*.085),N,FLinearColor::White);
                if (I && J) { Water.Face(K-Count-1,K-Count,K,K-1); }
            }
        }
    }

    namespace Crossing
    {
        constexpr double CenterX=620.,MainSpan=460.,SideSpan=200.;
        constexpr double Tower=MainSpan*.5,End=Tower+SideSpan;
        constexpr double Channel=260.,Clearance=55.,Gradient=.033;
        constexpr double BottomWidth=31.,WireGap=33.6,FullWidth=40.2;
        const FLinearColor White(.86f,.874f,.87f),Gray(.49f,.546f,.585f);
        const FLinearColor Concrete(.351f,.38f,.404f),Glass(.064f,.145f,.194f),Paving(.072f,.086f,.103f);
        constexpr double Upper=12.,Lower=1.;

        FVector Bed(double Along)
        {
            const double Half=Channel*.5;
            const double X=FMath::Abs(Along);
            const double S=FMath::Min(X,Channel);
            const double Rise=Gradient*((Half*Half-S*S)/(2.*Channel)-FMath::Max(0.,X-Channel));
            return FVector(CenterX,Along,Sea+Clearance+.18+Rise);
        }

        void Mast(FSurface& M,FVector Base,FVector Top,double W0,double D0,double W1,double D1,FLinearColor Paint)
        {
            const FVector Outline[]={{-.4,-.5,0},{.4,-.5,0},{.5,-.4,0},{.5,.4,0},
                {.4,.5,0},{-.4,.5,0},{-.5,.4,0},{-.5,-.4,0}};
            auto Rim=[&](int32 I,bool bTop)
            {
                return (bTop?Top:Base)+Outline[I]*FVector(bTop?W1:W0,bTop?D1:D0,0.);
            };
            for (int32 I=0;I<8;++I)
            {
                const int32 J=(I+1)%8;
                M.Quad(Rim(I,false),Rim(J,false),Rim(J,true),Rim(I,true),I%2?Paint*.86f:Paint);
            }
            M.Quad(Rim(0,true),Rim(1,true),Rim(4,true),Rim(5,true),Paint);
            M.Quad(Rim(1,true),Rim(2,true),Rim(3,true),Rim(4,true),Paint);
            M.Quad(Rim(5,true),Rim(6,true),Rim(7,true),Rim(0,true),Paint);
        }

        void Deck(FSurface& M,FSurface& Lights,double Start,double Stop,int32 Bays)
        {
            for (int32 I=0;I<Bays;++I)
            {
                const FVector A=Bed(FMath::Lerp(Start,Stop,double(I)/Bays));
                const FVector B=Bed(FMath::Lerp(Start,Stop,double(I+1)/Bays));
                const FVector Span=East*(BottomWidth*.5);
                M.Beam(A+Up*.474,B+Up*.474,BottomWidth,.948,Gray);
                M.Beam(A+Up*10.43,B+Up*10.43,32.,2.94,White);
                M.Beam(A-Span+Up*.52,A+Span+Up*.52,1.,1.,White);
                for (int32 S:{-1,1})
                {
                    const FVector Out=East*double(S);
                    const FVector L=A+Out*15.5,R=B+Out*15.5;
                    M.Beam(L+Up*.65,R+Up*.65,1.12,1.2,White);
                    M.Beam(L+Up*1.11,R+Up*1.11,1.21,.15,Gray);
                    M.Beam(L+Up,L+Up*9.1,.81,.82,White);
                    M.Beam(L+Up*((I%2)?9.:1.),R+Up*((I%2)?1.:9.),.77,.75,White);
                    M.Beam(L+Up*1.48-Out*.64,R+Up*1.48-Out*.64,.4,.97,Gray);
                    for (double Height:{Lower,Upper})
                    {
                        const double HalfWidth=Height==Lower?14.3:14.8;
                        const FVector Crest=Up*(Height+.27),Shoulder=Out*HalfWidth+Up*(Height-.02);
                        if (S==1) { M.Quad(A+Crest,A+Shoulder,B+Shoulder,B+Crest,Paving); }
                        else { M.Quad(B+Crest,B+Shoulder,A+Shoulder,A+Crest,Paving); }
                        for (double Lane:{4.,7.5,11.})
                        {
                            const FVector Stripe=Out*Lane+Up*(Height+.292-.29*Lane/HalfWidth);
                            const FVector Gap=(Lane==11.)?FVector::ZeroVector:(B-A)*.29;
                            M.Beam(A+Stripe+Gap,B+Stripe-Gap,.149,.021,White);
                        }
                    }
                    const FVector Edge=Out*(FullWidth*.5)+Up*10.84;
                    const FVector Flank=Out*15.89+Up*9.;
                    const FVector Lip=Out*15.24+Up*11.956;
                    M.Quad(A+Flank,A+Edge,B+Edge,B+Flank,Gray);
                    M.Quad(A+Edge,A+Lip,B+Lip,B+Edge,White);
                    M.Beam(A+Edge,B+Edge,.179,.241,White);
                    M.Beam(A+Lip,B+Lip,.48,1.96,White);
                    if (I%3==1)
                    {
                        const FVector Post=A+Lip+Up*.89;
                        M.Beam(Post,Post+Up*8.56,.135,.135,Gray);
                        M.Beam(Post+Up*8.56,Post+Up*9.17-Out*1.32,.146,.183,Gray);
                        M.Beam(Post+Up*9.17-Out*1.3,Post+Up*9.17-Out*2.49,.46,.231,White);
                        Flare(Lights,Post+Up*9.06-Out*1.97,Arc,.69);
                        Glow(Lights,A+Out*10.2+Up*12.26,4.4,9.,{.36f,.62f,.9f,.093f});
                    }
                }
                M.Beam(A+Up*12.817,B+Up*12.817,.551,1.169,White);
            }
        }

        void Pylon(FSurface& M,FSurface& Lights,int32 Sign)
        {
            const FVector Foot(CenterX,Tower*Sign,Sea);
            const FVector Along=North*double(Sign);
            Mast(M,Foot-Up*6.,Foot+Up*2.6,58.,37.,57.,36.,Concrete);
            Mast(M,Foot+Up*2.59,Foot+Up*3.,57.7,36.7,57.6,36.6,White);
            for (int32 Plane:{-1,1})
            {
                const FVector Out=East*double(Plane);
                const FVector A=Foot+Out*23.6+Up*3.;
                const FVector Knee=Foot+Out*22.85+Up*70.;
                const FVector B=Foot+Out*15.68+Up*175.;
                Mast(M,A,Knee,5.81,8.,5.21,6.6,White);
                Mast(M,Knee,B,5.21,6.6,4.,5.1,White);
                Mast(M,A,A+Up*.69,7.1,9.4,6.69,9.,Gray);
                Mast(M,B-Up*.42,B,4.09,5.2,4.09,5.2,White);
                Flare(Lights,B+Up*.47,Beacon,1.05);
                Flare(Lights,Knee+Out*2.9,Arc,.83);
                const FVector Shine=FMath::Lerp(Knee,B,65./105.);
                for (double S:{-1.,1.})
                {
                    const FVector V=North*S;
                    Lights.Quad(Shine+V*2.93-East*1.58,Shine+V*2.93+East*1.58,
                        B+V*2.62+East*1.5,B+V*2.62-East*1.5,{.029f,.14f,1.f,.20f});
                    const auto W=East*S;
                    Lights.Quad(Shine+W*2.32-North*2.27,Shine+W*2.32+North*2.27,
                        B+W*2.09+North*2.04,B+W*2.09-North*2.04,{.029f,.14f,1.f,.20f});
                }
                const FLinearColor Wire(.813f,.837f,.834f);
                for (int32 Level=0;Level<11;++Level)
                {
                    const double Part=double(Level)/10.;
                    const FVector Head=FMath::Lerp(Knee,B,(55.+43.8*Part)/105.);
                    for (int32 Fan:{-1,1})
                    {
                        const double Chainage=Tower+Fan*(Fan<0?30.+185.*Part:27.5+167.5*Part);
                        const FVector Shoe=Bed(Sign*Chainage)+Out*(WireGap*.5)+Up*11.63;
                        const FVector Tip=Head+Along*(Fan*2.38);
                        M.Beam(Shoe-Up*.186,Shoe+Up*.486,1.49,1.91,Gray);
                        for (int32 Pair:{-1,1})
                        {
                            const FVector Offset=Out*(Pair*.312);
                            const FVector Heel=Shoe+Offset;
                            const FVector Start=Tip+Offset;
                            M.Beam(Start,Heel,.175,.175,Wire);
                            M.Beam(Heel,Heel+(Start-Heel).GetSafeNormal()*3.08,.317,.317,White);
                        }
                    }
                }
            }
            for (double Level:{43.5,112.8})
            {
                const double Half=Level>100.?19.66:23.44;
                const FVector A=Foot-East*Half+Up*Level,B=Foot+East*Half+Up*Level;
                M.Beam(A,B,5.75,4.93,White);
                for (int32 S:{-1,1})
                {
                    const FVector In=East*double(-S);
                    const FVector Root=Foot-In*Half+Up*Level;
                    M.Beam(Root-Up*6.55,Root+In*6.44-Up*2.,4.39,2.32,White);
                }
            }
        }

        void Approach(FSurface& M,FSurface& Lights,int32 Side)
        {
            constexpr double Limit=1746.;
            constexpr int32 N=25;
            for (int32 I=0;I<N;++I)
            {
                const FVector A=Bed(Side*FMath::Lerp(End,Limit,double(I)/N));
                const FVector B=Bed(Side*FMath::Lerp(End,Limit,double(I+1)/N));
                const double ADeck=FMath::SmoothStep(1100.,1390.,FMath::Abs(A.Y));
                const double BDeck=FMath::SmoothStep(1100.,1390.,FMath::Abs(B.Y));
                // The upper ramp descends to a separate lane next to the lower road.
                const FVector UA=A+East*(37.*ADeck)+Up*(11.-10.98*FMath::SmoothStep(1180.,Limit,FMath::Abs(A.Y)));
                const FVector UB=B+East*(37.*BDeck)+Up*(11.-10.98*FMath::SmoothStep(1180.,Limit,FMath::Abs(B.Y)));
                const FVector Foot(A.X,A.Y,Sea-3.);
                for (int32 K:{-1,1})
                {
                    const FVector Pier=East*(K*10.46);
                    Mast(M,Foot+Pier,A+Pier-Up,5.,5.84,4.,4.1,Concrete);
                    M.Beam(A+Pier-Up*7.,A+Pier*1.48-Up*.51,4.,3.,Gray);
                    M.Beam(A+Pier,B+Pier,2.,3.,White);
                    const FVector C=East*(K*14.84);
                    if (ADeck>.75 || (K>0 && ADeck>.21))
                        Mast(M,FVector(UA.X,UA.Y,Sea-1.)+Pier,UA+Pier-Up*.87,3.6,3.2,3.1,2.9,Concrete);
                    else
                    {
                        const FVector Crown=A+C-Up*.1+Up*(UA.Z-A.Z);
                        M.Beam(A+C+Up*.986,Crown,1.7,3.,White);
                        if (ADeck>0.) M.Beam(Crown-Up*1.17,UA+C-Up*1.17,2.9,2.6,Gray);
                    }
                    const FVector Pole=UA+C+Up*1.34;
                    M.Beam(Pole,Pole+Up*7.7,.17,.17,Gray);
                    M.Beam(Pole+Up*7.7,Pole+Up*8.31-East*(K*2.),.35,.29,White);
                    Flare(Lights,Pole+Up*8.31-East*(K*2.),Arc,.74);
                    M.Beam(A+C+Up*1.53,B+C+Up*1.53,.462,1.07,White);
                    M.Beam(UA+C+Up*1.53,UB+C+Up*1.53,.462,1.07,White);
                }
                M.Beam(A-East*16.-Up*1.03,A+East*16.-Up*1.03,4.34,2.39,Gray);
                M.Beam(A+Up*.51,B+Up*.51,30.24,.98,Gray);
                M.Beam(UA-Up*.68,UB-Up*.68,31.,3.11,White);
                M.Beam(UA+Up*.93,UB+Up*.93,29.35,.13,Paving);
            }
        }

        void Skywalk(FSurface& M)
        {
            const FVector Hub(CenterX,Tower,Sea+50.);
            constexpr int32 N=48;
            for (int32 I=0;I<N;++I)
            {
                auto Rim=[](int32 K)
                {
                    const double A=2.*UE_DOUBLE_PI*K/48.;
                    return FVector(FMath::Cos(A),FMath::Sin(A),0.);
                };
                const FVector P=Rim(I),Q=Rim(I+1);
                const FVector A=Hub+P*16.,B=Hub+Q*16.;
                M.Quad(A-Up*1.63,B-Up*1.63,B+Up*1.24,A+Up*1.24,Glass);
                M.Quad(Hub+P*11.-Up*2.87,Hub+Q*11.-Up*2.87,B-Up*1.62,A-Up*1.62,White);
                M.Beam(A-Up*1.6,B-Up*1.6,.28,.37,Gray);
                M.Beam(A+Up*1.34,B+Up*1.34,.387,.46,White);
                M.Beam(A-Up*1.65,A+Up*1.31,.168,.175,White);
                M.Quad(A+Up*1.42,B+Up*1.42,Hub+Q*12.+Up*2.32,Hub+P*12.+Up*2.32,White);
            }
            M.Beam(Hub-Up*3.98,Hub-Up*2.,18.,14.,Gray);
            M.Beam(Hub+Up*2.,Hub+Up*3.41,19.,16.,Gray);
            for (int32 Side:{-1,1})
            {
                const FVector Out=East*double(Side);
                for (int32 I=0;I<40;++I)
                {
                    const FVector A=Bed(Tower+8.*I)+Out*17.57;
                    const FVector B=Bed(Tower+8.*(I+1))+Out*17.57;
                    M.Beam(A+Up*.51,B+Up*.51,2.5,.49,Gray);
                    M.Beam(A+Up*3.58,B+Up*3.58,2.79,.29,White);
                    M.Beam(A+Up*1.19+Out*1.16,B+Up*1.19+Out*1.16,.16,1.,White);
                    M.Beam(A+Up*2.61+Out*1.16,B+Up*2.61+Out*1.16,.14,1.96,Glass);
                    M.Beam(A+Out*1.27+Up*.4,A+Out*1.27+Up*3.6,.21,.22,White);
                    M.Beam(A+Out*1.22+Up*.25,A-Out*2.61+Up*.25,.32,.28,White);
                }
                const FVector Entry=Bed(Tower+8.)+Out*17.57+Up*.63;
                const FVector Lounge=Hub+Out*14.21+North*6.95-Up*1.04;
                M.Beam(Entry,Lounge,2.54,.58,Gray);
                M.Beam(Entry+Up*2.99,Lounge+Up*2.99,2.7,.27,White);
                for (int32 Rail:{-1,1})
                {
                    const FVector Shift=North*(Rail*1.21)+Up*1.18;
                    M.Beam(Entry+Shift,Lounge+Shift,.14,1.48,White);
                }
                const FVector P(CenterX+Side*22.2,Tower+320.,Sea+2.);
                Mast(M,P,P+Up*60.,6.71,8.38,6.71,8.38,White);
                M.Beam(P+Out*3.37+Up*1.68,P+Out*3.37+Up*56.,.28,4.4,Glass);
                M.Beam(P+Up*56.,P+Up*57.7,7.63,9.61,Gray);
                const FVector L=Bed(Tower+320.)+Out*17.57;
                M.Beam(L+Up*.56,L+Up*.56+Out*3.86,4.28,.57,Gray);
                M.Beam(L+Up*3.58,L+Up*3.58+Out*3.86,4.28,.33,White);
            }
        }
    }

    void Bridge(FSurface& Port,FSurface& Lights)
    {
        using namespace Crossing;
        Deck(Port,Lights,-End,-Tower,20);
        Deck(Port,Lights,-Tower,Tower,46);
        Deck(Port,Lights,Tower,End,20);
        for (int32 S:{-1,1})
        {
            Pylon(Port,Lights,S);
            Approach(Port,Lights,S);
        }
        Skywalk(Port);
    }

    namespace Freight
    {
        const FLinearColor Asphalt(.106f,.126f,.142f),Steel(.37f,.43f,.466f),Oxide(.59f,.143f,.048f);
        const FLinearColor Chalk(.69f,.68f,.604f),Hinge(.035f,.059f,.083f),Paint(.862f,.544f,.153f);

        void Shed(FSurface& M,FSurface& Lights,FVector P,double W,double D,double H,int32 Side,int32 Seed)
        {
            const auto In=North*double(Side);
            const auto Across=East*(W*.5),Depth=In*(D*.5),Rise=Up*H;
            const auto Roof=FMath::Lerp(Steel,Chalk,float((Seed*31)%11)*.08f);
            Pad(M,P+Up*.025,W+3.2,D+3.2,Asphalt*.7f);
            M.Beam(P,P+Rise,W,D,Roof*.78f);
            for (int32 End:{-1,1})
            {
                const auto Edge=P+Rise+Depth*double(End);
                const auto Peak=P+Rise+Up*2.42;
                const auto Eave=Edge+In*(End*.8);
                const auto EdgeSpan=Across*double(-End*Side);
                M.Quad(Eave-EdgeSpan,Eave+EdgeSpan,Peak+EdgeSpan,Peak-EdgeSpan,Roof*(End>0?.82f:1.f));
                M.Beam(Edge-Across,Edge+Across,.84,.66,Seed%2?Oxide:Steel*.45f);
                for (int32 K=-2;K<=2;++K)
                {
                    const auto Offset=East*(K*W*.177)+Up*.092;
                    M.Beam(FMath::Lerp(Edge,Peak,.18)+Offset,FMath::Lerp(Edge,Peak,.82)+Offset,1.86,.154,Steel*.51f);
                }
                const auto G=Across*double(End);
                M.Quad(P+Rise+G-Depth,P+Rise+G+Depth,Peak+G+Depth*.003,Peak+G-Depth*.003,Roof);
            }
            const auto Crest=P+Rise+Up*2.42;
            M.Beam(Crest-Across,Crest+Across,.46,.244,Roof*.65f);
            for (int32 K=-2;K<=2;++K)
            {
                const auto Vent=Crest+East*(K*W*.153);
                M.Beam(Vent-Up*.24,Vent+Up*.48,2.49,1.75,Hinge);
                M.Beam(Vent+Up*.42,Vent+Up*.71,2.93,2.09,Roof);
            }
            for (int32 I=0;I<=int32(W/5.);++I)
            {
                const auto U=Across*(I*2./int32(W/5.)-1.);
                for (double Sign:{-1.,1.})
                {
                    const auto Edge=P+U+Depth*Sign+Rise+In*(Sign*.8)+Up*.023;
                    M.Beam(Edge,Crest+U,.107,.096,Roof*.705f);
                }
            }
            const auto Rear=P+Depth;
            M.Beam(Rear+In*.11-Across+Up*1.65,Rear+In*.11+Across+Up*1.65,.24,3.3,Roof*.55f);
            for (int32 J=0;J<8;++J)
            {
                const auto Pillar=Rear+East*((J+.5)*W/8.-W*.5)+In*.162;
                const auto Base=Pillar+Up*(H*.591);
                const auto SideEdge=East*(W*.046);
                const auto Height=Up*1.84;
                const auto Cap=Base+Height+Up*.19;
                M.Quad(Base-SideEdge*double(-Side),Base+SideEdge*double(-Side),
                    Base+SideEdge*double(-Side)+Height,Base-SideEdge*double(-Side)+Height,Hinge);
                M.Beam(Base+In*.072,Base+Height+In*.072,.095,.155,Chalk);
                M.Beam(Cap-SideEdge,Cap+SideEdge,.73,.17,Steel);
                const auto Down=Pillar-SideEdge;
                M.Beam(Down,Down+Rise,.184,.22,Roof*.78f);
                if (J%3==0)
                {
                    const auto A=Base-SideEdge+In*.105,B=Base+SideEdge+In*.105;
                    Lights.Quad(A,B,B+Height,A+Height,{.98f,.719f,.412f,.193f});
                }
            }
            const auto Front=P-Depth;
            const int32 Bays=FMath::Max(3,int32(W/8.));
            M.Beam(Front-Across+Up*5.92-In*.74,Front+Across+Up*5.92-In*.74,2.8,.36,Steel);
            for (int32 K=0;K<Bays;++K)
            {
                const auto Bay=Front+East*((K+.5)*W/Bays-W*.5)-In*.06;
                const auto V=East*2.45;
                M.Quad(Bay-V,Bay+V,Bay+V+Up*5.38,Bay-V+Up*5.38,(K+Seed)%3?Steel*.64f:Hinge);
                const auto L=Bay+Up*(H-1.39)-In*.11;
                M.Quad(L-V,L+V,L+V+Up*1.1,L-V+Up*1.1,Hinge);
                if ((K+Seed)%4)
                {
                    const auto A=L-In*.15;
                    Lights.Quad(A-V,A+V,A+V+Up,A-V+Up,{.95f,.727f,.436f,.48f});
                }
                Pad(M,Bay-V-In*5.6+Up*.06,.16,10.4,Chalk);
                if ((K+Seed)%3==0)
                {
                    const auto Trailer=Bay-In*6.6;
                    M.Beam(Trailer+Up*.28,Trailer+Up*1.26,2.31,10.8,Hinge);
                    M.Beam(Trailer+Up*1.24,Trailer+Up*3.89,2.6,11.4,K%2?Chalk:Steel);
                    const auto Cab=Trailer-In*6.94;
                    M.Beam(Cab+Up*.44,Cab+Up*3.24,2.44,2.3,Seed%2?Oxide:Chalk);
                    M.Beam(Cab+Up*2.,Cab+Up*2.81,2.48,2.36,Hinge);
                    M.Beam(Cab-In*1.133+Up*.526,Cab-In*1.133+Up*.749,2.53,.26,Steel);
                    for (double Axle:{-6.93,-4.89,3.8,4.91})
                    {
                        const auto Wheel=Trailer+In*Axle+Up*.492;
                        M.Beam(Wheel-East*1.26,Wheel+East*1.26,.98,.98,Hinge);
                        M.Beam(Wheel-East*1.28,Wheel+East*1.28,.42,.42,Steel);
                    }
                }
            }
        }

        void Tank(FSurface& M,FSurface& Lights,FVector P,double Radius,double H,int32 Seed)
        {
            Pad(M,P+Up*.05,Radius*2.+3.5,Radius*2.+3.5,Asphalt);
            const auto Lid=P+Up*H;
            const auto Paintwork=Seed%3?Chalk:Steel;
            for (int32 I=0;I<16;++I)
            {
                auto R=[Radius](int32 K)
                {
                    const double A=K*UE_DOUBLE_PI/8.;
                    return FVector(FMath::Cos(A),FMath::Sin(A),0.)*Radius;
                };
                const FVector A=R(I),B=R(I+1);
                M.Quad(P+A,P+B,Lid+B,Lid+A,Paintwork);
                M.Quad(Lid+A,Lid+B,Lid+B*.13+Up*1.5,Lid+A*.13+Up*1.5,Steel);
                const auto Stripe=Lid-Up*2.2;
                M.Quad(Stripe+A*1.008,Stripe+B*1.008,Stripe+B*1.008+Up*.82,Stripe+A*1.008+Up*.82,Seed%2?Oxide:Asphalt);
            }
            M.Beam(Lid,Lid+Up*1.77,Radius*.29,Radius*.29,Steel);
            M.Beam(P-East*Radius,Lid-East*Radius,.35,1.05,Asphalt);
            Flare(Lights,Lid-East*Radius+Up*.74,Amber,.71);
        }

        void TransitYard(FSurface& M,FSurface& Lights)
        {
            const auto Pier=[](double X,double Y,double H=0.){return FVector(X,Y,Sea+2.2+H);};
            Pad(M,Pier(54.,377.,.036),111.,139.,Asphalt*1.74f);
            Pad(M,Pier(53.,391.,.09),77.,12.,Asphalt);
            Pad(M,Pier(55.,441.,.08),73.,11.,Asphalt);
            Pad(M,Pier(25.,416.,.113),9.7,50.,Asphalt);
            Pad(M,Pier(82.,417.,.113),8.6,51.,Asphalt);
            Pad(M,Pier(51.,417.,.141),44.,37.,{.135f,.218f,.081f});
            Pad(M,Pier(51.,425.,.19),47.,6.,Chalk*.67f);
            Pad(M,Pier(52.,417.,.232),4.2,38.,Chalk*.73f);
            for (int32 I=0;I<8;++I)
            {
                const auto P=Pier(141.,314.+18.*I,.094);
                const auto B=P+East*29.;
                Pad(M,P,17.5,14.,Asphalt*1.49f);
                Pad(M,B,27.,14.,Asphalt*.91f);
                if (I==3 || I==5) continue;
                for (int32 K=0;K<3;++K)
                {
                    const auto Pallet=B+East*(K*7.16-6.97)+North*(1.02*(I%2));
                    const double H=1.82+.44*((I+2*K)%4);
                    const auto Canvas=(I*3+K)%4?Steel:FLinearColor(.105f,.207f,.374f);
                    Crossing::Mast(M,Pallet,Pallet+Up*H,5.53,9.73,5.2,9.41,Canvas);
                    for (double Binder:{-3.,0.,3.})
                    {
                        const auto Band=Pallet+North*Binder+Up*H;
                        M.Beam(Band-East*2.61,Band+East*2.61,.172,.112,Chalk);
                    }
                }
            }
            for (int32 J=0;J<28;++J)
            {
                Pad(M,Pier(98.,308.+J*5.4,.158),.164,2.56,Chalk);
                if (J<17) Pad(M,Pier(129.63,321.+J*3.5,.171),8.,.184,Chalk);
            }
            for (int32 J=0;J<10;++J)
            {
                const auto Base=Pier(21.+J*7.,391.,.13);
                M.Beam(Base,Base+Up*5.32,.153,.153,Steel);
                const auto Bulb=Base+Up*5.38;
                M.Beam(Bulb-Up*.064,Bulb+Up*.259,.473,.47,Hinge);
                Flare(Lights,Bulb,Amber,.361);
            }
            for (int32 J=0;J<29;++J)
            {
                const auto Base=Pier(5.+J*9.91,490.91);
                M.Beam(Base,Base+Up*1.13,.143,.16,Steel);
                for (double H:{.56,1.09})
                    M.Beam(Base+Up*H,Base+Up*H+East*9.91,.079,.094,Steel);
            }
        }

        void Shoreline(FSurface& M,FSurface& Lights,int32 Side)
        {
            const auto In=North*double(Side);
            const auto Quay=[Side](double X,double Y){return FVector(X,Y*Side,Sea+2.2);};
            const auto ShedBase=Quay(164.,417.);
            M.Beam(Quay(113.9,305.)-Up*1.98,Quay(113.9,457.)-Up*1.98,.63,1.8,Asphalt*.72f);
            M.Beam(Quay(114.,304.9)-Up*1.98,Quay(701.,304.9)-Up*1.98,.63,1.8,Asphalt*.72f);
            for (int32 K=0;K<12;++K)
            {
                const auto Moor=Quay(114.,308.+K*12.98);
                M.Beam(Moor-Up*2.7,Moor+Up*.13,1.11,1.68,Hinge);
                if (K%3==0) Flare(Lights,Moor+Up*.69,Amber,.61);
            }
            Pad(M,Quay(407.,380.)+Up*.01,585.,149.,Asphalt*1.32f);
            if (Side>0)
            {
                TransitYard(M,Lights);
                for (int32 I=0;I<4;++I)
                {
                    const auto Center=Quay(248.+I*85.,375.);
                    Shed(M,Lights,Center-In*39.,76.,41.5,9.32+I%2,-Side,8+I);
                    Shed(M,Lights,Center+In*43.,76.,46.,10.34+I%2,Side,3+I);
                }
                M.Beam(Quay(54.,381.)-Up*11.,Quay(54.,381.),120.,152.,Steel*.72f);
                M.Beam(Quay(142.,474.)-Up*11.,Quay(142.,474.),296.,34.,Steel);
                Pad(M,Quay(120.,474.)+Up*.08,248.,22.,{.146f,.253f,.078f});
                Pad(M,Quay(98.,381.)+Up*.12,10.2,151.,Asphalt);
                for (int32 I=0;I<16;++I)
                {
                    const auto Pole=Quay(9.+I*18.,488.);
                    M.Beam(Pole,Pole+Up*4.56,.19,.19,Hinge);
                    Flare(Lights,Pole+Up*4.56,Amber,.41);
                }
            }
            else
            {
                for (int32 I=0;I<5;++I)
                {
                    Shed(M,Lights,ShedBase+East*(87.*I),I%2?78.:67.,36.+I*2.,9.+(I%3)*2.34,Side,I+5+Side);
                }
            }
            for (double Y:{309.,322.,326.,371.,383.,449.})
            {
                Pad(M,Quay(337.,Y)+Up*.053,438.,.31,Y==322.?Paint:Chalk);
            }
            for (int32 I=0;I<32;++I)
            {
                const auto P=Quay(120.+I*14.,305.);
                M.Beam(P-Up*3.1,P+Up*.21,1.84,.97,Hinge);
                M.Beam(P+In*1.22,P+In*1.22+Up*.82,1.,1.,Paint);
                Pad(M,P+In*72.+Up*.055,6.8,.25,Chalk);
                if (I%4==0) Flare(Lights,P+In*1.18+Up*.88,Amber,.64);
            }
            for (int32 I=0;I<9;++I)
            {
                const auto Pole=Quay(129.+I*52.,Side>0?376.:(I%2?368.:326.));
                M.Beam(Pole,Pole+Up*21.,.35,.35,Steel);
                M.Beam(Pole+Up*21.-East*2.,Pole+Up*21.+East*2.,.99,.72,Steel);
                for (int32 K:{-1,1}) Flare(Lights,Pole+Up*20.63+East*(K*1.5),Arc,.93);
                Glow(Lights,Pole+Up*.13+In*(I%2?7.:-1.),17.,10.,{.62f,.724f,.86f,.147f});
            }
            for (int32 I=0;Side<0 && I<6;++I)
            {
                const auto P=Quay(560.,340.+I*19.);
                Tank(M,Lights,P,7.72,11.26+3.44*(I%2),I+2);
                M.Beam(P+East*10.-In*8.,P+East*10.+In*11.,1.36,1.62,Steel);
            }
            const auto Far=Quay(634.,703.);
            M.Beam(Far-Up*11.,Far,134.,132.,Asphalt*1.88f);
            Pad(M,Quay(634.,547.)+Up*.037,132.,178.,Asphalt*1.45f);
            for (int32 K:{-1,1})
            {
                const auto Lane=Quay(620.+K*32.,574.);
                Pad(M,Lane+Up*.081,11.,390.,Asphalt*.69f);
                for (int32 I=0;I<22;++I)
                {
                    Pad(M,Lane+In*(I*17.5-184.)+Up*.117,.23,7.,Chalk);
                }
                for (int32 I=0;I<6;++I)
                {
                    const auto P=Lane+East*(K*5.)+In*(I*62.-157.);
                    M.Beam(P,P+Up*12.,.32,.32,Steel);
                    Flare(Lights,P+Up*12.,Amber,.89);
                    Glow(Lights,P+Up*.15-East*(K*5.),5.,12.,{.94f,.52f,.16f,.16f});
                }
            }
            for (int32 I=0;I<4;++I)
            {
                Shed(M,Lights,Quay(679.,425.+I*85.),33.,49.,11.+I*2.,Side,8+I);
            }
            // Retain the access road and its quay, without the old 63 m green
            // mound. The viaduct is visible above this logistics corridor.
            const auto QuayEnd=Quay(620.,798.);
            M.Beam(QuayEnd-Up*8.,QuayEnd,102.,60.,Asphalt*1.53f);
            for (int32 LaneSide:{-1,1})
            {
                const auto Edge=QuayEnd+East*(LaneSide*32.);
                Pad(M,Edge+Up*.085,11.,60.,Asphalt*.69f);
                Pad(M,Edge+Up*.106,9.4,1.4,Chalk);
                for (int32 J=0;J<5;++J)
                {
                    const auto P=Edge+East*(LaneSide*13.)+In*(11.*J-22.);
                    M.Beam(P,P+Up*2.6,2.47,8.39,J%2?Oxide:Steel);
                }
            }
            const auto Rear=Quay(620.,1490.);
            M.Beam(Rear-Up*8.,Rear,359.,556.,Asphalt*1.67f);
            for (int32 Row=0;Row<4;++Row)
            {
                const auto P=Quay(497.,1292.+Row*116.);
                const double Height=15.+(Row%3)*4.;
                M.Beam(P,P+Up*Height,91.,69.,Steel);
                M.Beam(P+Up*Height,P+Up*(Height+1.04),94.,72.,Chalk);
                for (double Level=4.;Level<Height;Level+=5.)
                    M.Beam(P+Up*Level-In*35.-East*39.,P+Up*Level-In*35.+East*39.,1.2,2.,Hinge);
                for (int32 I=0;I<4;++I)
                    Tank(M,Lights,P+East*218.+North*(I*26.-39.),11.5,13.+(I%3)*3.8,Row+I);
            }
        }
    }

    namespace Yamashita
    {
        const FLinearColor Silver(.696f,.711f,.73f),Core(.183f,.167f,.132f),Glazing(.057f,.113f,.172f);
        const FLinearColor Black(.017f,.023f,.031f),Enamel(.768f,.785f,.76f),Stripe(.664f,.033f,.029f);

        FVector Decagon(int32 I)
        {
            const double Angle=(I+.5)*UE_DOUBLE_PI*.2;
            return FVector(FMath::Cos(Angle),FMath::Sin(Angle),0.);
        }

        void Drum(FSurface& M,FVector Axis,double Base,double Top,double R0,double R1,FLinearColor Tint)
        {
            for (int32 I=0;I<10;++I)
            {
                const auto U=Decagon(I),V=Decagon(I+1);
                M.Quad(Axis+U*R0+Up*Base,Axis+V*R0+Up*Base,Axis+V*R1+Up*Top,Axis+U*R1+Up*Top,Tint);
            }
        }

        void MarineTower(FSurface& M,FSurface& Lights)
        {
            const FVector Origin(67.,423.,Sea+2.2);
            Drum(M,Origin,0.,3.2,22.5,21.4,Freight::Steel);
            Drum(M,Origin,3.2,16.,20.9,20.9,Glazing);
            for (int32 K=1;K<=4;++K)
            {
                const double H=K*3.71;
                Drum(M,Origin,H,H+.98,21.5,21.5,Silver);
            }
            Drum(M,Origin,16.,16.12,21.6,.05,Freight::Steel);
            Drum(M,Origin,16.,93.,2.52,2.52,Core);
            constexpr int32 Bays=11;
            for (int32 J=0;J<Bays;++J)
            {
                const double A=double(J)/Bays,B=double(J+1)/Bays;
                const auto Ring=[Origin](double T,int32 I)
                {
                    return Origin+Up*(16.+75.*T)+Decagon(I)*(4.66+9.97*FMath::Pow(1.-T,1.92));
                };
                for (int32 I=0;I<10;++I)
                {
                    const auto U=Ring(A,I),V=Ring(A,I+1),X=Ring(B,I),Y=Ring(B,I+1);
                    M.Beam(U,X,.428,.465,Silver);
                    M.Beam(U,V,.286,.236,Silver);
                    M.Beam(U,Y,.173,.17,Silver*.81f);
                    M.Beam(V,X,.173,.17,Silver*.8f);
                    if (J%2==0) M.Beam(U,Origin+Up*(16.+75.*A)+Decagon(I)*2.5,.21,.23,Core);
                    const auto W=Decagon(I)*.31;
                    Lights.Quad(U+W*.4,X+W*.4,X+W*1.58,U+W*1.58,{.84f,.87f,1.f,.285f});
                }
            }
            Drum(M,Origin,89.6,92.8,4.55,8.52,Silver);
            Drum(M,Origin,92.8,100.65,8.13,8.13,Glazing);
            for (double Z:{92.55,96.21,99.9})
            {
                Drum(M,Origin,Z,Z+.73,8.62,8.62,Silver);
            }
            for (int32 I=0;I<10;++I)
            {
                const auto A=Decagon(I)*8.26,B=Decagon(I+1)*8.26;
                M.Beam(Origin+A+Up*93.,Origin+A+Up*100.,.33,.33,Silver);
                for (double Z:{93.33,97.})
                {
                    const auto P=Origin+Up*Z+FMath::Lerp(A,B,.06);
                    const auto Q=Origin+Up*Z+FMath::Lerp(A,B,.94);
                    Lights.Quad(P,Q,Q+Up*2.83,P+Up*2.83,{1.f,.792f,.538f,.267f});
                }
            }
            Drum(M,Origin,100.55,101.83,8.65,3.5,Silver);
            Drum(M,Origin,101.78,104.85,3.5,3.5,Core);
            Drum(M,Origin,104.85,106.,3.64,.025,Silver);
            Flare(Lights,Origin+Up*106.,Beacon,.63);
        }

        void HikawaMaru(FSurface& M,FSurface& Lights)
        {
            const FVector Origin(188.,544.,Sea);
            const FVector Ax=FVector(1.,.285,0.).GetSafeNormal(),Side=FVector::CrossProduct(Up,Ax);
            auto Point=[&](double X,double Y,double H){return Origin+Ax*X+Side*Y+Up*H;};
            auto Rail=[&](double T,double S)
            {
                const double Stern=FMath::Max(0.,-T);
                const double Bow=FMath::Max(0.,T);
                const double Beam=10.05*(1.-.97*FMath::Pow(Bow,3.6)-.875*FMath::Pow(Stern,5.7));
                return Point(T*81.65,S*Beam,6.47+2.67*FMath::Pow(Bow,3.6)+.98*FMath::Pow(Stern,4.));
            };
            for (int32 I=-20;I<20;++I)
            {
                const double T=I*.05,U=(I+1)*.05;
                M.Quad(Rail(T,1),Rail(T,-1),Rail(U,-1),Rail(U,1),Core);
                for (double S:{-1.,1.})
                {
                    const auto A=Rail(T,S),B=Rail(U,S);
                    const auto Foot=[&](FVector P,double F){P.Z=Sea+.37;return P-Ax*FMath::Max(F,0.)*1.8-Side*(S*.22);};
                    const auto C=Foot(A,T),D=Foot(B,U);
                    M.Quad(A,C,D,B,Black);
                    M.Quad(C,C-Up*1.8,D-Up*1.8,D,Stripe*.65f);
                    M.Beam(A,B,.228,.37,Enamel);
                    const auto P=FMath::Lerp(A,B,.5)+Side*(S*.24)-Up*1.53;
                    M.Quad(P-Ax*.41,P+Ax*.41,P+Ax*.41+Up*.72,P-Ax*.41+Up*.72,Freight::Steel);
                    if (I%3!=0) Flare(Lights,P+Up*.38,Amber,.296);
                }
            }
            const auto Stern=Rail(-1.,1.),Transom=Rail(-1.,-1.);
            M.Quad(Stern,Transom,Transom-Up*9.,Stern-Up*9.,Black);
            for (int32 I=0;I<4;++I)
            {
                const double H=6.47+I*2.96,W=19.58-I*1.49;
                const double A=-42.5+I*5.82,B=35.64-I*2.1;
                M.Beam(Point(A,0.,H+1.47),Point(B,0.,H+1.47),W,2.96,Enamel);
                M.Beam(Point(A-.5,0.,H+2.96),Point(B+.5,0.,H+2.96),W+1.09,.29,Silver);
                for (double S:{-1.,1.})
                {
                    for (double X=A+1.;X<B-2.75;X+=3.16)
                    {
                        const auto P=Point(X,S*(W*.5+.08),H+1.08),Q=P+Ax*2.26;
                        M.Quad(P,Q,Q+Up*1.39,P+Up*1.39,Glazing);
                        const auto V=Side*(S*.097);
                        if (I>0) Lights.Quad(P+V,Q+V,Q+V+Up*1.39,P+V+Up*1.39,{1.f,.651f,.287f,.405f});
                    }
                }
            }
            const auto Funnel=Point(-4.8,0.,0.);
            Drum(M,Funnel,17.5,21.5,3.82,3.55,Black);
            Drum(M,Funnel,21.5,28.69,3.55,3.55,Enamel);
            for (double Z:{22.1,25.91}) Drum(M,Funnel,Z,Z+1.67,3.63,3.63,Stripe);
            Drum(M,Funnel,28.69,30.7,3.56,3.56,Black);
            Drum(M,Funnel,30.7,30.74,3.56,.024,Black);
            for (double S:{-1.,1.})
            {
                const auto Mast=Point(48.*S,0.,0.);
                M.Beam(Mast+Up*6.47,Mast+Up*39.23,.53,.53,Core);
                M.Beam(Mast+Up*33.2-Side*3.6,Mast+Up*33.2+Side*3.6,.35,.36,Core);
                Flare(Lights,Mast+Up*39.32,Amber,.51);
                for (double K:{-1.,1.})
                {
                    M.Beam(Mast+Up*9.,Mast+Ax*(13.5*S)+Side*(K*5.66)+Up*18.25,.42,.41,Core);
                    M.Beam(Mast+Up*29.,Mast+Ax*(13.5*S)+Side*(K*5.66)+Up*18.25,.074,.06,Black);
                }
                for (int32 I=0;I<4;++I)
                {
                    const auto Boat=Point(-21.+I*10.3,S*8.32,16.04);
                    M.Beam(Boat-Ax*3.78,Boat+Ax*3.78,2.06,1.48,Enamel);
                    M.Beam(Boat-Ax*3.42+Up*.86,Boat+Ax*3.42+Up*.86,1.94,.34,Core);
                }
                const auto Stay=Rail(S,0.),Head=Mast+Up*39.;
                M.Beam(Stay,Head,.08,.08,Black);
                for (int32 K=1;K<12;++K) Flare(Lights,FMath::Lerp(Stay,Head,K/12.),Amber,.237);
            }
            M.Beam(Point(-48.,0.,39.),Point(48.,0.,39.),.087,.087,Black);
            for (int32 I=-12;I<=12;++I) Flare(Lights,Point(I*3.79,0.,39.1),Amber,.221);
            M.Beam({148.,487.,Sea+2.23},Point(-28.,-10.,7.3),3.45,.69,Silver);
        }
    }

    void OuterWharves(FSurface& M,FSurface& Lights)
    {
        using namespace Freight;
        // Distant working quays, with gaps for the harbour channel.
        FRandomStream R(4017);
        const double Deck=Sea+2.53;
        for (int32 Side:{-1,1})
        {
            const FVector In=North*double(Side);
            for (int32 Row=0;Row<3;++Row)
            {
                const auto P=East*(24.+Row*327.)+In*(948.+(Row==1?96.:-21.)+(Side<0?60.:0.))+Up*Deck;
                M.Beam(P-Up*8.,P,316.,182.,Steel*.66f);
                const auto Front=P-In*91.;
                M.Beam(Front-East*158.,Front+East*158.,2.1,1.04,Chalk*.72f);
                for (int32 J=-5;J<=5;++J)
                {
                    const auto Edge=Front+J*East*28.;
                    M.Beam(Edge+Up*.47,Edge-Up*2.5,1.7,3.14,Hinge);
                    if (J%2==0)
                    {
                        const auto Top=Edge+In*6.1+Up*11.5;
                        M.Beam(Top-Up*11.5,Top,.41,.41,Steel);
                        Flare(Lights,Top,J?Arc:Amber,.79);
                    }
                }
                for (int32 Block=0;Block<3;++Block)
                {
                    const auto Origin=P+East*(Row==2 && Block==0?-118.:(Block-1)*98.);
                    if ((Row+2*Block+Side+1)%5==2)
                    {
                        for (int32 TankId=0;TankId<3;++TankId)
                            Tank(M,Lights,Origin+East*((TankId-1)*29.)-In*26.,12.,14.+TankId*2.45,TankId);
                    }
                    else
                    {
                        const int32 Storeys=R.RandRange(2,5);
                        const auto Base=Origin-In*24.;
                        const FLinearColor Wall=FMath::Lerp(Steel,Chalk,R.FRandRange(.11f,.78f));
                        const double Height=5.7*Storeys;
                        M.Beam(Base,Base+Up*Height,85.,62.,Wall);
                        const auto Roof=Base+Up*Height;
                        M.Beam(Roof,Roof+Up*.94,87.,64.,Steel);
                        M.Beam(Roof+East*26.,Roof+East*26.+Up*4.6,18.,27.,Wall*.74f);
                        for (int32 Floor=0;Floor<Storeys;++Floor)
                        {
                            const auto Center=Base-In*31.+Up*(3.6+Floor*5.7);
                            M.Beam(Center-East*39.,Center+East*39.,.75,1.73,Hinge);
                            M.Beam(Center-East*42.-Up*1.52,Center+East*42.-Up*1.52,3.38,.48,Chalk);
                            for (int32 J=-3;J<=3;++J)
                            {
                                const auto Rib=Center+East*(J*11.3);
                                M.Beam(Rib-Up*1.6,Rib+Up*2.7,1.17,1.88,Wall);
                            }
                        }
                    }
                    const auto Back=Origin+In*49.;
                    const double H=R.FRandRange(11.,34.);
                    M.Beam(Back,Back+Up*H,69.,52.,Steel*.84f);
                    M.Beam(Back+Up*H,Back+Up*(H+3.63),28.,17.,Chalk*.78f);
                    if (Block==Row)
                    {
                        const auto Stack=Back+East*39.;
                        const double Span=R.FRandRange(6.,9.6);
                        for (int32 Band=0;Band<7;++Band)
                            M.Beam(Stack+Up*(Band*Span),Stack+Up*((Band+1)*Span),2.9,2.9,Band%2?Oxide:Chalk);
                        Flare(Lights,Stack+Up*(7.*Span),Beacon,.81);
                    }
                }
            }
        }
    }

    void Harbour(FSurface& Port,FSurface& Lights,FRandomStream& R)
    {
        const FLinearColor Rust(.57f,.129f,.055f),Blue(.054f,.144f,.217f),Concrete(.28f,.309f,.328f),Ivory(.745f,.746f,.706f);
        FRandomStream Seeded(8248);
        Yamashita::MarineTower(Port,Lights);
        Yamashita::HikawaMaru(Port,Lights);
        for (int32 Side : {-1,1})
        {
            Freight::Shoreline(Port,Lights,Side);
            const double Shore=Side*381.;
            Port.Beam({343,Shore,Sea-9},{343,Shore,Sea+2.2},458,152,Concrete);
            Port.Beam({636.5,Shore,Sea-9.},{636.5,Shore,Sea+2.2},129.,152.,Concrete);
            Port.Beam({634,Side*547.,Sea-9.},{634,Side*547.,Sea+2.2},134.,180.,Concrete);
            for (int32 I=0;I<6;++I)
            {
                const FVector A(170+I*57.,Shore-Side*68.,Sea+2.);
                const double H=R.FRandRange(31.f,38.f);
                if (Side>0) continue;
                const FVector Hinge=A+Up*H;
                const FVector Tip=Hinge-North*(Side*(I==1 || I==4?19.:42.))+Up*(I==1 || I==4?37.43:0.);
                for (int32 K=0;K<6;++K)
                {
                    const auto U=FMath::Lerp(Hinge,Tip,K/6.);
                    const auto V=FMath::Lerp(Hinge,Tip,(K+1.)/6.);
                    Port.Beam(U,V,3.78,1.95,K%2?Ivory:Rust);
                }
                for (int32 S : {-1,1})
                {
                    const FVector Base=A+East*(S*5.);
                    Port.Beam(Base,A+Up*H+East*(S*3.),1.3,1.7,Rust);
                    Port.Beam(Base+North*(Side*9.),A+Up*H+East*(S*3.),1.2,1.4,Ivory);
                }
                Port.Beam(A+Up*H+North*(Side*16.),Hinge,3.78,1.95,Rust);
                Port.Beam(Hinge+North*(Side*12.),Hinge+North*(Side*12.)+Up*3.64,6.53,7.55,Ivory);
                Port.Beam(A+Up*H,A+Up*(H+13.),2.,1.6,Ivory);
                Port.Beam(Tip,A+Up*(H+13.),.38,.38,Concrete);
                Port.Beam(A+Up*(H+13.),A+Up*H+North*(Side*16.),.4,.4,Rust);
                Port.Beam(A+Up*(H-1.),A+Up*(H+2.),7.,4.,Ivory);
                Flare(Lights,A+Up*(H+13.45),Beacon,.87);
                Flare(Lights,Tip-Up*.93,Arc,.61);
                const auto Trolley=I==1 || I==4?Hinge:FMath::Lerp(Hinge,Tip,.58);
                const auto Load=Trolley-Up*(H*.51);
                for (int32 S:{-1,1})
                {
                    const auto Cable=East*(S*.93);
                    Port.Beam(Trolley+Cable,Load+Cable,.092,.092,Freight::Hinge);
                }
                Port.Beam(Load-East*2.,Load+East*2.,2.24,.76,Freight::Paint);
            }
            for (int32 I=0;I<165;++I)
            {
                const FVector A(144.+(I%33)*12.5,Shore+Side*((I/33)*7.-48.),Sea+2.2);
                const int32 Count=R.RandRange(1,3);
                const float Value=R.FRand();
                if (Side>0 || I%33==7 || I%33==22 || I%33==32 || Value<.08f) continue;
                const FLinearColor Panels[]={Blue,Rust,Ivory*.72f,Freight::Asphalt,FLinearColor(.129f,.272f,.212f)};
                Pad(Port,A+Up*.059,12.15,3.56,Freight::Hinge);
                for (int32 K=0;K<Count;++K)
                {
                    const auto Base=A+Up*(K*2.61);
                    const auto Box=Panels[Seeded.RandRange(0,4)]*(.65f+Value*.35f);
                    Port.Beam(Base,Base+Up*2.53,11.93,2.46,Box);
                    const auto Top=Base+Up*2.55;
                    Pad(Port,Top,11.57,2.21,Box*.78f);
                }
            }
            for (int32 I=0;I<4;++I)
            {
                const FVector A(116+I*82.,Side*R.FRandRange(82,245),Sea+.08);
                const double L=R.FRandRange(13,24);
                const double Yaw=R.FRandRange(-.69,.69);
                const FVector Axis(FMath::Sin(Yaw),Side*FMath::Cos(Yaw),0);
                const FVector Beam=FVector::CrossProduct(Up,Axis);
                const FLinearColor Hull=FMath::Lerp(Blue*.39f,Rust*.49f,R.FRand());
                auto Frame=[=](double T,double S)
                {
                    const double HalfWidth=.191*L*(1.-.98*FMath::Pow(FMath::Max(0.,T),5.)-.36*FMath::Pow(FMath::Max(0.,-T),7.));
                    return A+Axis*(L*T)+Beam*(S*HalfWidth)+Up*(1.64+.78*FMath::Pow(FMath::Max(T,0.),4.));
                };
                for (int32 K=-6;K<6;++K)
                {
                    const double T=K/6.,U=(K+1)/6.;
                    Port.Quad(Frame(T,1),Frame(T,-1),Frame(U,-1),Frame(U,1),Concrete*.62f);
                    for (double S : {-1.,1.})
                    {
                        const FVector P=Frame(T,S),Q=Frame(U,S);
                        Port.Quad(P,Q,Q-Up*3.,P-Up*3.,Hull);
                        Port.Beam(P,Q,.11,.18,Ivory);
                    }
                }
                Port.Quad(Frame(-1,1),Frame(-1,-1),Frame(-1,-1)-Up*3.,Frame(-1,1)-Up*3.,Hull);
                const FVector Cabin=A-Axis*(L*.58);
                for (int32 Deck=0;Deck<2;++Deck)
                {
                    const FVector Mid=Cabin+Up*(2.62+Deck*1.87);
                    const FVector Span=Axis*(L*(.145-.036*Deck));
                    Port.Beam(Mid-Span,Mid+Span,L*.29,1.95,Ivory);
                    Port.Beam(Mid-Span+Up*.45,Mid+Span+Up*.45,L*.303,.66,Blue*.45f);
                }
                Port.Beam(Cabin+Up*5,Cabin+Up*10.7,.2,.2,Concrete);
                Flare(Lights,Cabin+Up*10.76,Arc,.46);
                Flare(Lights,Cabin+Beam*(L*.157)+Up*5.,Beacon,.33);
                Flare(Lights,Cabin-Beam*(L*.157)+Up*5.,{.043f,1.f,.238f},.33);
                Port.Beam(Cabin+Up*9.-Beam*1.35,Cabin+Up*9.+Beam*1.35,.25,.19,Ivory);
                for (int32 K=0;K<3;++K)
                {
                    const FVector Hold=A+Axis*(L*(K*.32-.19))+Up*1.96;
                    Port.Beam(Hold-Axis*(L*.134),Hold+Axis*(L*.134),L*.299,.86,Hull*1.35f);
                }
            }
        }
        for (int32 I=0;I<74;++I)
        {
            const double X=726.+(I%7)*37.+R.FRandRange(-2.f,2.f);
            const double Y=-519.+(I/7)*101.+R.FRandRange(-29.f,29.f);
            const double H=R.FRandRange(7,32)+68.*FMath::Exp(-FMath::Square((Y-247.)/116.))*R.FRand();
            const FVector A(X,Y,Sea+.7);
            const double W=R.FRandRange(12,29),D=R.FRandRange(13,31);
            const float Tone=R.FRand();
            const FLinearColor Facade=FMath::Lerp(Concrete*.64f,Ivory,Tone*.84f);
            const double Height=FMath::Max(6.35,H-3.7);
            const bool bSetback=Height>16. && I%3!=1;
            const double Step=bSetback?1.35:0.;
            const double TopW=W-2.*Step,TopD=D-2.*Step;
            Pad(Port,A+Up*.07,W+2.9,D+3.6,Freight::Asphalt);
            Port.Beam(A,A+Up*5.23,W,D,Facade*.69f);
            Port.Beam(A+Up*5.22,A+Up*Height,TopW,TopD,Facade);
            const auto Roof=A+Up*Height;
            Port.Beam(Roof,Roof+Up*.63,TopW+.94,TopD+.94,Facade*.8f);
            const auto Bulk=Roof+East*(TopW*(Tone-.5)*.45)+North*(TopD*((I%3)-1)*.183);
            Port.Beam(Bulk,Bulk+Up*(I%2?3.5:2.2),TopW*.43,TopD*.37,Facade*.69f);
            const auto Duct=Roof-North*(TopD*.36);
            Port.Beam(Duct,Duct+Up*1.62,TopW*.62,TopD*.123,Concrete*.5f);
            if (Height>27.)
            {
                Port.Beam(Bulk+Up*2.,Bulk+Up*10.1,.31,.31,Concrete);
                Flare(Lights,Bulk+Up*10.1,Beacon,.93);
            }
            for (int32 Face=0;Face<3;++Face)
            {
                const auto Out=Face==0?-East:(Face==1?North:-North);
                const auto Tangent=FVector::CrossProduct(Up,Out);
                const double Span=Face==0?TopD:TopW,Inset=Face==0?TopW:TopD;
                const auto Corner=A+Out*(Inset*.5+.08)-Tangent*(Span*.455);
                const int32 Count=I%4?3:2;
                const double Pitch=Span*.91/Count;
                for (int32 Row=0;Row*3.71+8.18<Height;++Row)
                {
                    const FVector L=Corner+Up*(6.25+Row*3.71);
                    for (int32 K=0;K<Count;++K)
                    {
                        const auto Base=L+Tangent*(Pitch*K);
                        const auto End=Base+Tangent*(Pitch*(I%2?.84:.96));
                        const FVector Sill=Up*(I%2?1.73:2.31);
                        Port.Quad(Base,End,End+Sill,Base+Sill,Blue*(.51f+.61f*Tone));
                        const uint32 Hash=uint32(Seeded.GetUnsignedInt());
                        if ((Hash%11)<4)
                        {
                            const auto C=Hash%3?Amber:Arc;
                            const auto Shift=Out*.12;
                            Lights.Quad(Base+Shift,End+Shift,End+Shift+Sill,Base+Shift+Sill,
                                FLinearColor(C.R,C.G,C.B,.127f+.31f*Seeded.FRand()));
                        }
                    }
                    if (I%4==0)
                    {
                        const auto Soffit=L-Up*.36+Out*.5;
                        Port.Beam(Soffit,Soffit+Tangent*(Span*.91),1.23,.53,Facade);
                    }
                }
                const auto Entrance=Corner+Out*Step+Up*1.24;
                const auto Exit=Entrance+Tangent*(Span*.91);
                Port.Quad(Entrance,Exit,Exit+Up*2.64,Entrance+Up*2.64,Blue*.59f);
            }
        }
        Port.Beam({847,0,Sea-7},{847,0,Sea+.7},292,1280,Concrete*.73f);
        for (int32 I=0;I<11;++I)
        {
            const auto Road=FVector(847.,-569.+I*101.,Sea+.75);
            Pad(Port,Road,291.,10.8,Freight::Asphalt);
            Pad(Port,Road+Up*.078,291.,.27,Ivory);
            for (int32 K=0;K<7;++K)
            {
                const auto Pole=Road+East*(K*39.-131.)+North*4.58;
                Port.Beam(Pole,Pole+Up*9.,.3,.3,Freight::Steel);
                Flare(Lights,Pole+Up*9.,K%3?Amber:Arc,.99);
                Glow(Lights,Pole-North*4.58+Up*.16,12.,4.9,{.92f,.58f,.28f,.123f});
            }
        }
        for (int32 I=0;I<8;++I)
        {
            const auto Link=FVector(707.+I*37.,0.,Sea+.73);
            Pad(Port,Link,3.97,1279.,Freight::Asphalt);
        }
    }
}

AAnzuHorizon::AAnzuHorizon()
{
    PrimaryActorTick.bCanEverTick=false;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Yamate bay")));
}

void AAnzuHorizon::Build(AAnzuDistrict* Map)
{
    using namespace AnzuBay;
    FRandomStream R(35218);
    FSurface Ground,SeaSurface,Port,Span,Lights;
    Relief(Ground,SeaSurface);
    Bridge(Span,Lights);
    Harbour(Port,Lights,R);
    OuterWharves(Port,Lights);
    Ground.Submit(this,Map->MaterialAt(179));
    BridgeFinish=UMaterialInstanceDynamic::Create(Map->MaterialAt(179),this);
    PortFinish=UMaterialInstanceDynamic::Create(Map->MaterialAt(179),this);
    Span.Submit(this,BridgeFinish);
    Port.Submit(this,PortFinish);
    auto* GlowMaterial=UMaterialInstanceDynamic::Create(
        LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Anzu/Materials/M_Petals.M_Petals")),this);
    GlowMaterial->SetScalarParameterValue(TEXT("Light"),2.8f);
    HarbourLights=Lights.Submit(this,GlowMaterial);
    SetNight(false);
    UE_LOG(LogTemp,Display,TEXT("Yamate harbour triangles: %d bridge, %d port, %d night"),
        Span.Triangles.Num()/3,Port.Triangles.Num()/3,Lights.Triangles.Num()/3);
    SeaSurface.Submit(this,Map->MaterialAt(196));
    TMap<int32,UInstancedStaticMeshComponent*> Groups;
    auto Plant=[&](int32 Id,double X,double Y,double Z,double Angle,FVector Scale)
    {
        auto& Batch=Groups.FindOrAdd(Id);
        if (!Batch)
        {
            Batch=NewObject<UInstancedStaticMeshComponent>(this);
            Batch->SetupAttachment(GetRootComponent());
            Batch->SetStaticMesh(Map->ShapeAt(Id));
            if (Id==144) { Batch->SetMaterial(0,Map->MaterialAt(167)); }
            Batch->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Batch->SetCanEverAffectNavigation(false);
            Batch->SetCastShadow(false);
            Batch->SetCullDistances(0,Id==144 || Id==148 || Id==140 ? 52500 : 89000);
            Batch->RegisterComponent();
        }
        Batch->AddInstance(FTransform(FRotator(0,Angle,0),UEPoint({X,Y,Z}),Scale));
    };
    FRandomStream Dockside(5147);
    const auto StreetTree=[&](double U,double V,double Size)
    {
        const double Angle=Dockside.FRandRange(0.f,360.f);
        const FVector Scale(Size,Size,Size*1.133);
        for (int32 Id:{140,144,148}) Plant(Id,U,V,Sea+2.24,Angle,Scale);
    };
    for (int32 I=0;I<16;++I)
    {
        StreetTree(9.+I*18.,480.+Dockside.FRandRange(-1.4f,1.4f),Dockside.FRandRange(.333f,.535f));
    }
    for (int32 I=0;I<5;++I)
    {
        StreetTree(14.3,399.+I*8.14,.361);
        StreetTree(34.6,398.88+I*8.22,.319);
    }
    for (int32 J=0;J<16;++J)
    {
        if (J==3 || J==4 || J==7 || J==12) continue;
        Plant(90,129.7,322.75+J*3.5,Sea+2.37,J%3?90.:270.,FVector(.97));
    }
    constexpr int32 Homes[]={66,70,74,78,172,176};
    int32 Houses=0,Trees=0;
    for (int32 Row=-36;Row<=12;++Row)
    {
        for (int32 Col=-31;Col<=0;++Col)
        {
            const double X=Col*16.+R.FRandRange(-1.8f,1.8f),Y=Row*15.+R.FRandRange(-2.f,2.f);
            const double Distance=Margin(X,Y);
            if (Distance<15. || Distance>183.) { continue; }
            const double Height=Land(X,Y);
            if (Height<Sea+4.3) { continue; }
            const double Slope=FMath::Abs(Land(X+4.,Y)-Land(X-4.,Y))+FMath::Abs(Land(X,Y+4.)-Land(X,Y-4.));
            const float Pick=R.FRand();
            if (Slope<3.4 && Pick<.58+Noise(X,Y,54)*.52 && Row%5!=0)
            {
                const double Angle=Row%2==0 ? 0. : 180.;
                Plant(Homes[R.RandRange(0,5)]-(Distance<45.?1:0),X,Y,Height-.48,Angle+R.FRandRange(-6,6),FVector(1.,1.,R.FRandRange(.91f,1.22f)));
                ++Houses;
            }
            else if (Trees<425 && Distance<119.)
            {
                const double Size=R.FRandRange(.35f,.77f);
                const double Angle=R.FRandRange(-180,180);
                const FVector Scale(Size,Size,Size*R.FRandRange(.86f,1.19f));
                for (const int32 Id : {140,144,148}) { Plant(Id,X,Y,Height-.58,Angle,Scale); }
                ++Trees;
            }
        }
    }
    UE_LOG(LogTemp,Display,TEXT("Anzu bay: %d hillside homes, %d tree crowns"),Houses,Trees);
}

void AAnzuHorizon::SetNight(bool bEnabled)
{
    if (!HarbourLights) return;
    HarbourLights->SetVisibility(bEnabled);
    BridgeFinish->SetVectorParameterValue(TEXT("Tint"),bEnabled?FLinearColor(.858f,.934f,1.f):FLinearColor::White);
    BridgeFinish->SetScalarParameterValue(TEXT("Fill"),bEnabled?6.3f:0.f);
    PortFinish->SetVectorParameterValue(TEXT("Tint"),bEnabled?FLinearColor(.498f,.64f,.905f):FLinearColor::White);
    PortFinish->SetScalarParameterValue(TEXT("Fill"),bEnabled?1.14f:0.f);
}
