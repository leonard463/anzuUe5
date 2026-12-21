#include "AnzuSurvey.h"
#include "AnzuData.h"
#include "AnzuDistrict.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include <initializer_list>

namespace AnzuSurvey
{
    namespace
    {
        using V=FVector;
        constexpr double Pi=UE_DOUBLE_PI;
        const V X(1,0,0),Y(0,1,0),Z(0,0,1);
        enum EFinish : int32
        {
            Chalk=48, Copper=51, Brass=67, Iron=70, Enamel=73, Concrete=79, Sill=80, Lamp=81,
            Vermilion=90, Pine=96, CastIron=99, Oak=109, Terra=113, Cream=121,
            Slate=139, ParkIron=159, Coping=161, Granite=163, Bark=166, Needles=167,
            Asphalt=105, WhitePaint=106, Amber=91, Cobalt=130,
            Cotton=110, Flax=111, Walnut=117, Chrome=118, Porcelain=120
        };

        V ToEngine(const V& P)
        {
            return V(P.Y,P.X,P.Z);
        }

        V Polar(double A)
        {
            return V(FMath::Cos(A),FMath::Sin(A),0.);
        }

        struct FSurface
        {
            TArray<V> Points,Normals;
            TArray<int32> Faces;
            TArray<FVector2D> UV;
            TArray<FProcMeshTangent> Tangents;
            TArray<FColor> Colors;

            int32 Add(const V& Point,const V& Normal,const V& Side,double U,double W,double Value)
            {
                Normals.Add(ToEngine(Normal));
                UV.Emplace(U,W);
                Tangents.Emplace(ToEngine(Side),true);
                const uint8 C=uint8(255.*FMath::Clamp(Value,0.,1.));
                Colors.Emplace(C,C,C,255);
                return Points.Add(ToEngine(Point)*100.);
            }

            void Tri(int32 A,int32 B,int32 C)
            {
                const V Direction=V::CrossProduct(Points[C]-Points[A],Points[B]-Points[A]);
                if (V::DotProduct(Direction,Normals[A]+Normals[B]+Normals[C])<0.) { Swap(B,C); }
                Faces.Add(A); Faces.Add(B); Faces.Add(C);
            }

            void Strip(int32 I,int32 Pitch)
            {
                Tri(I-Pitch-1,I-Pitch,I);
                Tri(I-Pitch-1,I,I-1);
            }
        };

        struct FJoinery
        {
            TMap<int32,FSurface> Sections;
            V Origin=V::ZeroVector;

            void Place(AAnzuDistrict* District,const FTransform& Parent,double Range,bool Cast=false)
            {
                auto* Part=NewObject<UProceduralMeshComponent>(District);
                Part->SetupAttachment(District->GetRootComponent());
                Part->SetRelativeTransform(FTransform(ToEngine(Origin)*100.)*Parent);
                Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                Part->SetCanEverAffectNavigation(false);
                Part->SetGenerateOverlapEvents(false);
                Part->SetCastShadow(Cast);
                Part->SetVisibleInRayTracing(true);
                Part->SetCullDistance(float(Range*100.));
                int32 Slot=0;
                for (const auto& Entry:Sections)
                {
                    const auto& S=Entry.Value;
                    Part->CreateMeshSection(Slot,S.Points,S.Faces,S.Normals,S.UV,S.Colors,S.Tangents,false);
                    Part->SetMaterial(Slot++,District->MaterialAt(Entry.Key));
                }
                Part->RegisterComponent();
            }

            void Pipe(EFinish Material,V A,V B,double Radius,int32 Sides=9,double Top=-1.,double Shade=1.,bool bCap=false)
            {
                auto& S=Sections.FindOrAdd(Material);
                A-=Origin; B-=Origin;
                if (Top<0.) { Top=Radius; }
                const V Axis=(B-A).GetSafeNormal();
                const double Length=(B-A).Size();
                V Ax,Ay;
                Axis.FindBestAxisVectors(Ax,Ay);
                const int32 Start=S.Points.Num();
                for (int32 I=0;I<=Sides;++I)
                {
                    const double Angle=I*2.*Pi/Sides;
                    const V D=Ax*FMath::Cos(Angle)+Ay*FMath::Sin(Angle);
                    const V Normal=(D*Length+Axis*(Radius-Top)).GetSafeNormal();
                    const V Tangent=V::CrossProduct(Axis,D);
                    S.Add(A+D*Radius,Normal,Tangent,Radius*Angle,0.,Shade);
                    const int32 End=S.Add(B+D*Top,Normal,Tangent,Radius*Angle,Length,Shade);
                    if (I) { S.Strip(End,2); }
                }
                if (bCap)
                {
                    for (int32 K=0;K<2;++K)
                    {
                        const V N=K?Axis:-Axis,C=K?B:A;
                        const int32 Centre=S.Add(C,N,Ax,0.,0.,Shade);
                        for (int32 I=0;I<=Sides;++I)
                        {
                            const V Delta=S.Points[Start+I*2+K];
                            const V P=ToEngine(Delta)*.01;
                            const int32 Edge=S.Add(P,N,Ax,V::DotProduct(P-C,Ax),V::DotProduct(P-C,Ay),Shade);
                            if (I) { S.Tri(Centre,Edge-1,Edge); }
                        }
                    }
                }
            }

            void Rail(EFinish Material,V A,V B,double Width,double Depth,V Face,double Shade=1.)
            {
                auto& S=Sections.FindOrAdd(Material);
                A-=Origin; B-=Origin;
                const V Axis=(B-A).GetSafeNormal();
                const V Along=V::CrossProduct(Axis,Face).GetSafeNormal();
                const V Out=V::CrossProduct(Along,Axis);
                const V W=Along*(Width*.5),D=Out*(Depth*.5);
                const double R=FMath::Min(.008,FMath::Min(Width,Depth)*.19);
                const V Ends[]={W+D-Out*R,W+D-Along*R,D-W+Along*R,D-W-Out*R,
                    -W-D+Out*R,-W-D+Along*R,W-D-Along*R,W-D+Out*R};
                const double Length=(B-A).Size();
                double U=0.;
                for (int32 I=0;I<8;++I)
                {
                    const V L=Ends[I],H=Ends[(I+1)%8];
                    const V Tangent=(H-L).GetSafeNormal();
                    const V N=V::CrossProduct(Tangent,Axis);
                    S.Add(A+L,N,Tangent,U,0.,Shade);
                    S.Add(B+L,N,Tangent,U,Length,Shade);
                    U+=(H-L).Size();
                    S.Add(A+H,N,Tangent,U,0.,Shade);
                    const int32 Last=S.Add(B+H,N,Tangent,U,Length,Shade);
                    S.Strip(Last,2);
                }
                for (int32 K=0;K<2;++K)
                {
                    const int32 Start=S.Points.Num();
                    for (const V& End:Ends)
                    {
                        S.Add((K?B:A)+End,K?Axis:-Axis,Along,V::DotProduct(End,Along),V::DotProduct(End,Out),Shade);
                    }
                    for (int32 I=1;I<7;++I) { S.Tri(Start,Start+I,Start+I+1); }
                }
            }

            template<class FPath>
            void Bend(EFinish Material,int32 Steps,double Gauge,FPath Path,int32 Sides=7,double Shade=1.)
            {
                V Previous=Path(0.);
                for (int32 I=1;I<=Steps;++I)
                {
                    const V Next=Path(double(I)/Steps);
                    Pipe(Material,Previous,Next,Gauge,Sides,-1.,Shade);
                    Previous=Next;
                }
            }

            void Hoop(EFinish Material,V Center,V U,V W,double Radius,int32 N=20)
            {
                Bend(Material,N,Radius,[&](double T){return Center+U*FMath::Cos(2.*Pi*T)+W*FMath::Sin(2.*Pi*T);});
            }
        };

        FTransform Resolve(const TArray<TSharedPtr<FJsonValue>>& Nodes,int32 Index)
        {
            FTransform Frame=FTransform::Identity;
            while (Index!=INDEX_NONE)
            {
                const auto Node=Nodes[Index]->AsObject();
                Frame=Frame*AnzuData::Transform(Node);
                Index=Node->GetIntegerField(TEXT("parent"));
            }
            return Frame;
        }

        void Chapel(AAnzuDistrict* Map,const FTransform& Frame)
        {
            for (int32 S:{-1,1})
            {
                FJoinery Side;
                Side.Origin=V(S*7.51,-13.4,3.9);
                const V Face=X*double(S);
                auto Point=[&](double Radius,double Along,double Height)
                {
                    return Face*Radius-Y*Along+Z*Height;
                };
                const V Gutter=Point(7.718,-.25,5.984);
                Side.Pipe(Copper,Gutter,Gutter-Y*27.45,.092,14,-1.,.86,true);
                Side.Pipe(Chalk,Gutter+Face*.093+Z*.048,Gutter+Face*.093+Z*.048-Y*27.45,.024);
                for (int32 Bay=0;Bay<7;++Bay)
                {
                    const double D=3.3+Bay*3.4;
                    if (S<0 && Bay<=1) { continue; }
                    for (int32 J:{-1,1})
                    {
                        const double Edge=D+.712*J;
                        Side.Rail(Chalk,Point(7.486,Edge,1.5),Point(7.486,Edge,4.166),.126,.194,Face);
                        Side.Pipe(Sill,Point(7.598,Edge,1.51),Point(7.598,Edge,4.16),.026);
                        Side.Bend(Chalk,13,.022,[&](double T)
                        {
                            const double A=T*Pi/3.;
                            return Point(7.56,D+J*(.31+.307*(2.*FMath::Cos(A)-1.)),3.855+.86*FMath::Sin(A));
                        });
                    }
                    Side.Rail(Sill,Point(7.555,D-.91,1.491),Point(7.555,D+.91,1.491),.138,.35,Face);
                    Side.Pipe(Chalk,Point(7.726,D-.92,1.546),Point(7.726,D+.92,1.546),.032);
                    Side.Rail(Chalk,Point(7.562,D,1.527),Point(7.562,D,4.603),.066,.086,Face);
                    Side.Hoop(Chalk,Point(7.568,D,4.657),Y*.216,Z*.216,.029,22);
                    for (int32 J=1;J<=4;++J)
                    {
                        const double H=1.54+J*.539;
                        Side.Pipe(Iron,Point(7.531,D-.677,H),Point(7.531,D+.677,H),.0145,7);
                    }
                }
                for (int32 J=0;J<=8;++J)
                {
                    const double D=.34+J*3.25;
                    if (S<0 && J>0 && J<3) { continue; }
                    const V Base=Point(7.777,D,0.);
                    Side.Rail(Sill,Base+Z*.915-Y*.37,Base+Z*.915+Y*.37,.083,.183,Face);
                    Side.Rail(Chalk,Base+Z*5.48-Y*.316,Base+Z*5.48+Y*.316,.063,.108,Face);
                    if (J%4) { continue; }
                    const V Foot=Base+Face*.139;
                    Side.Pipe(Copper,Foot+Z*.163,Foot+Z*5.376,.057,12);
                    Side.Pipe(Copper,Foot+Z*5.376,Foot-Face*.177+Z*5.86,.059,12);
                    Side.Pipe(Copper,Foot-Face*.177+Z*5.76,Foot-Face*.177+Z*5.95,.087,12,.14);
                    Side.Pipe(Copper,Foot+Z*.165,Foot+Face*.197+Z*.075,.071,12);
                    for (double H:{.26,1.285,3.284,5.246})
                    {
                        Side.Pipe(Iron,Foot+Z*H,Foot+Z*(H+.046),.066,12);
                        Side.Pipe(Iron,Foot+Z*H,Base+Z*H,.023,6);
                    }
                }
                Side.Place(Map,Frame,65.);
            }

            FJoinery Front;
            for (int32 S:{-1,1})
            {
                for (int32 I=0;I<5;++I)
                {
                    const V A(S*2.95,3.6-I*.37,(I+1)*.144-.722);
                    Front.Pipe(Sill,A-X*.86,A+X*.86,.012,6,-1.,.87);
                }
                for (double R:{1.86,2.011})
                {
                    const V Base=V(S*R,.58,0.);
                    for (int32 I=0;I<4;++I)
                    {
                        const double H=2.622+.043*I;
                        Front.Pipe(Sill,Base+Z*H,Base+Z*(H+.039),.097+I*.01,16,.113+I*.01);
                    }
                }
                for (double DX:{5.38,6.03})
                {
                    for (int32 J=0;J<3;++J)
                    {
                        const V C=V(S*DX,.364,2.008+.781*J);
                        Front.Hoop(Brass,C,X*.111,Z*.205,.011,14);
                    }
                }
                Front.Bend(Chalk,21,.04,[&](double T)
                {
                    const double A=Pi*T/3.;
                    return V(S*1.894*(2.*FMath::Cos(A)-1.),.66,7.648+2.879*FMath::Sin(A));
                });
            }
            const V Belfry(-7.52,-4.74,0.);
            for (int32 I=0;I<4;++I)
            {
                const V D=Polar(I*Pi*.5),U=V::CrossProduct(Z,D);
                for (int32 J:{-1,1})
                {
                    const V C=Belfry+D*1.981+U*(J*.631);
                    for (int32 K:{-1,1})
                    {
                        Front.Pipe(Chalk,C+U*(K*.447)+Z*11.87,C+U*(K*.447)+Z*13.53,.045);
                    }
                    Front.Rail(Sill,C-U*.552+Z*11.884,C+U*.552+Z*11.884,.104,.199,D);
                }
                for (int32 J=-5;J<=5;++J)
                {
                    const V P=Belfry+D*1.947+U*(J*.311);
                    Front.Rail(Chalk,P+Z*14.301,P+Z*14.45,.129,.153,D,.92);
                }
            }
            Front.Place(Map,Frame,86.);
        }

        void Belvedere(AAnzuDistrict* Map)
        {
            FJoinery Supports;
            Supports.Origin=V(-4.,8.,1.7);
            const V Center(-33.08,0,0);
            for (int32 I=0;I<9;++I)
            {
                const double A=(-6.79+4.15*I)/31.;
                const V D=Polar(A),U=V::CrossProduct(Z,D);
                auto P=[&](double R,double Side,double H){return Center+D*(31.+R)+U*Side+Z*H;};
                for (const double H:{.108,2.405,2.69})
                {
                    const double L=-.496-H*.048,R=.805-H*.303;
                    for (int32 S:{-1,1})
                    {
                        Supports.Rail(H>2.5?Iron:Enamel,P(L-.023,S*.334,H),P(R+.023,S*.334,H),.052,.039,U);
                        for (double R0:{L+.104,R-.104})
                        {
                            Supports.Pipe(Iron,P(R0,S*.342,H),P(R0,S*.368,H),.021,6,-1.,1.,true);
                        }
                    }
                    for (double Edge:{L-.016,R+.016})
                    {
                        Supports.Rail(H>2.5?Iron:Enamel,P(Edge,-.35,H),P(Edge,.35,H),.051,.043,D);
                    }
                }
                for (int32 S:{-1,1})
                {
                    Supports.Rail(Iron,P(-.628,.341*S,2.738),P(-.053,.341*S,2.738),.092,.045,U);
                    for (int32 J:{-1,1})
                    {
                        Supports.Pipe(Copper,P(-.33+J*.212,.233*S,2.77),P(-.33+J*.873,.233*S,3.199),.039);
                    }
                }
            }
            for (int32 S:{-1,1})
            {
                const double R=S<0?28.186:34.108;
                Supports.Bend(Copper,65,.028,[&](double T)
                {
                    return Center+Polar(-.288+T*1.088)*R+Z*3.304;
                });
            }
            Supports.Place(Map,FTransform::Identity,73.);
        }

        void Plaza(AAnzuDistrict* Map,const FTransform& Fountain)
        {
            FJoinery Edge;
            auto Rim=[](double A)
            {
                return 3.56+.27*FMath::Cos(4.*A)-.11*FMath::Cos(8.*A)+.043*FMath::Cos(12.*A);
            };
            for (int32 I=0;I<48;++I)
            {
                const double A=2.*Pi*I/48.,B=2.*Pi*(I+1)/48.;
                const V D=Polar(A);
                Edge.Pipe(CastIron,D*(Rim(A)+.009)+Z*.055,D*(Rim(A)+.007)+Z*.312,.0062,5,-1.,.69);
                for (double H:{.073,.286})
                {
                    Edge.Bend(Coping,6,.013,[&](double T)
                    {
                        const double Q=A+(B-A)*T;
                        return Polar(Q)*(Rim(Q)+.009)+Z*H;
                    },6,.86);
                }
                if (I%3!=1) { continue; }
                const V Foot=D*(Rim(A)+.29);
                Edge.Pipe(ParkIron,Foot+Z*.001,Foot+Z*.006,.09,20,-1.,1.,true);
                Edge.Hoop(CastIron,Foot+Z*.007,X*.089,Y*.089,.009,16);
                for (int32 J=-2;J<=2;++J)
                {
                    const V Line=Foot+X*(J*.028)+Z*.007;
                    const V Span=Y*FMath::Sqrt(.074*.074-FMath::Square(.028*J));
                    Edge.Pipe(CastIron,Line-Span,Line+Span,.006,5);
                }
            }
            Edge.Place(Map,Fountain,31.);
        }

        void Turn(FJoinery& Work,EFinish Finish,V P,std::initializer_list<FVector2D> Profile,int32 Segments=24)
        {
            auto& S=Work.Sections.FindOrAdd(Finish);
            const auto ProfileStart=Profile.begin();
            double Length=0.;
            for (int32 K=0;K<int32(Profile.size());++K)
            {
                const auto U=ProfileStart[K];
                const auto Previous=ProfileStart[FMath::Max(0,K-1)];
                const auto Next=ProfileStart[FMath::Min(int32(Profile.size())-1,K+1)];
                const auto Slope=(Next-Previous).GetSafeNormal();
                Length+=(U-Previous).Size();
                for (int32 I=0;I<=Segments;++I)
                {
                    const double A=I*2.*Pi/Segments;
                    const auto D=Polar(A);
                    const auto Point=P-Work.Origin+D*U.X+Z*U.Y;
                    const int32 J=S.Add(Point,D*Slope.Y-Z*Slope.X,V::CrossProduct(Z,D),
                        A*U.X,Length,.88+.12*Slope.Y);
                    if (I && K) S.Strip(J,Segments+1);
                }
            }
        }

        void Teacup(FJoinery& Work,V Center,double Facing)
        {
            Turn(Work,Porcelain,Center,{{.029,0.},{.073,.006},{.078,.01},{.077,.013},{.058,.012},{.022,.008},{.001,.008}});
            Turn(Work,Porcelain,Center,{{.024,.008},{.026,.014},{.031,.018},{.044,.035},{.049,.063},{.048,.067},
                {.045,.067},{.043,.061},{.04,.04},{.028,.022},{.001,.021}});
            Turn(Work,Brass,Center,{{.0482,.056},{.0493,.057},{.0495,.059},{.0486,.06}});
            Work.Pipe(Walnut,Center+Z*.047,Center+Z*.05,.042,24,.042,.74,true);
            Work.Bend(Porcelain,12,.0046,[&](double T)
            {
                return Center+Y*(Facing*(.037+.034*FMath::Sin(T*Pi)+.007*T))+Z*(.027+.034*T);
            });
        }

        void MantelClock(FJoinery& Work,V P)
        {
            const auto Dial=P+Z*.165-Y*.052;
            Work.Rail(Walnut,P-X*.164+Z*.013,P+X*.164+Z*.013,.111,.028,Z);
            Work.Rail(Oak,P-X*.145+Z*.039,P+X*.145+Z*.039,.101,.034,Z);
            Work.Rail(Walnut,P-X*.108+Z*.099,P+X*.108+Z*.099,.093,.119,Z);
            Work.Pipe(Walnut,Dial+Y*.003,Dial+Y*.096,.117,32,-1.,1.,true);
            Work.Pipe(Brass,Dial+Y*.008,Dial-Y*.006,.11,32,.102,1.,true);
            Work.Pipe(Porcelain,Dial-Y*.006,Dial-Y*.009,.087,36,-1.,1.,true);
            Work.Hoop(Brass,Dial-Y*.01,X*.091,Z*.091,.0043,32);
            for (int32 J=0;J<12;++J)
            {
                const double A=J*Pi/6.;
                const auto Ray=X*FMath::Cos(A)+Z*FMath::Sin(A);
                const auto Center=Dial-Y*.01;
                Work.Rail(Walnut,Center+Ray*(J%3?.071:.063),Center+Ray*.079,.004,.002,Y);
            }
            const auto Pin=Dial-Y*.013;
            Work.Rail(Iron,Pin,Pin+Z*.026-X*.042,.006,.002,Y);
            Work.Rail(Iron,Pin-Y*.002,Pin-Y*.002+Z*.037+X*.054,.004,.002,Y);
            Work.Pipe(Brass,Pin,Pin-Y*.007,.007,12,-1.,1.,true);
        }

        void Linen(FJoinery& Work,V P,EFinish Trim)
        {
            auto Fabric=[P](double U,double T,double Fraction,bool Fold)
            {
                const double Sine=FMath::Sin(T*Pi*.5);
                const double Edge=FMath::Max(0.,(FMath::Abs(T)-.57)/.43);
                const double Wrinkle=FMath::Sin(U*15.+Sine*2.7)+.57*FMath::Sin(23.*U-Sine*4.1)+.32*FMath::Sin(35.*U+Sine);
                const double Width=(Fold?.763:.755)+.019*Wrinkle*Edge-.023*Edge*FMath::Pow(1.-Fraction,4.);
                double H=(Fold?.713:.678)+.012*FMath::Sin(7.*U+3.*Sine)+.007*FMath::Sin(11.*Sine-U*4.)+.008*FMath::Cos(16.*Sine+U);
                H+=.006*Wrinkle+.014*(1.-Sine*Sine)-.027*FMath::Exp(-FMath::Square((U+.96)*10.));
                H-=.246*FMath::Pow(Edge,1.85)*(.94+.105*Wrinkle);
                if (Fold) H+=.021*FMath::Sin(Pi*Fraction)+.01*FMath::Sin(Sine*14.);
                return P+V(U+.014*FMath::Sin(Sine*7.+U)*Fraction,Sine*Width,H);
            };
            for (int32 J:{1,8})
            {
                const double T=J/9.;
                Work.Bend(Trim,38,.0037,[&](double A)
                {
                    return Fabric(.26+.229*T,A*2.-1.,T,true)+Z*.001;
                },6,.94);
            }
            for (int32 K:{-19,-8,8,19})
            {
                Work.Bend(Trim,27,.0029,[&](double A)
                {
                    const double T=27.*A/32.;
                    const auto Bias=FMath::Abs(K)==19?Y*(K*.00006):Z*.001;
                    return Fabric(-.999+1.475*T,K/19.,T,false)+Bias;
                },6,.96);
            }
            for (double S:{-1.,1.})
            {
                const auto Side=P+Y*(S*.684);
                for (double K:{-1.,1.})
                {
                    auto Plate=Side+X*(K*1.049)+Z*.297;
                    Work.Pipe(Brass,Plate+Y*(S*.039),Plate+Y*(S*.053),.018,12,.012,.93,true);
                }
            }
        }

        void Interiors(AAnzuDistrict* Map,const FTransform& Frame,int32 Model)
        {
            FJoinery Room;
            if (Model==105 || Model==107)
            {
                const bool bBedroom=Model==105;
                const double X0=bBedroom?-6.201:-7.22;
                const auto Mantel=V(X0,bBedroom?7.892:7.88,0.);
                MantelClock(Room,Mantel+V(bBedroom?.316:.0,-.383,1.305));
                for (int32 I=-6;I<=6;++I)
                {
                    const auto Stud=Mantel+V(I*.121,-.548,1.068);
                    Room.Pipe(Brass,Stud,Stud-Y*.014,.011,10,.006,1.,true);
                }
                for (double S:{-1.,1.})
                {
                    const auto Edge=Mantel+V(S*.609,-.514,.095);
                    Room.Rail(CastIron,Edge,Edge+Z*.861,.039,.028,Y);
                }
                if (bBedroom)
                {
                    for (double D:{2.6,5.}) Linen(Room,V(-4.74,D,0.),Flax);
                    const auto Shade=V(-4.209,3.805,.99);
                    for (int32 I=0;I<20;++I)
                    {
                        const auto R=Polar(I*Pi*.1);
                        Room.Pipe(Flax,Shade+R*.197+Z*.014,Shade+R*.138+Z*.292,.003,6);
                    }
                    for (double S:{-1.,1.})
                    {
                        const auto Pin=V(-4.703,3.823+.19*S,.29);
                        Room.Pipe(Brass,Pin,Pin-X*.012,.013,12,.011,1.,true);
                    }
                }
                else
                {
                    for (double S:{-1.,1.})
                    {
                        for (int32 J=0;J<4;++J)
                        {
                            const auto Dish=V(-7.19+.536*S,2.437+.989*J,.862);
                            Turn(Room,Brass,Dish,{{.144,.029},{.143,.0318},{.138,.0315},{.137,.03}});
                            if (J==0 || J==3) Teacup(Room,Dish-X*(.271*S)-Y*.101,S);
                            const auto Fork=Dish+X*(.058*S)+Y*.178;
                            for (int32 K=-1;K<=1;++K)
                            {
                                const auto A=Fork+Y*(K*.008)+Z*.01;
                                Room.Pipe(Chrome,A,A-X*(.054*S)+Z*.004,.0024,6);
                            }
                        }
                        for (double F:{-1.,1.})
                        {
                            const auto Leg=V(-7.19+.647*S,3.92+1.86*F,0.);
                            Turn(Room,Oak,Leg,{{.071,.038},{.088,.042},{.094,.062},{.08,.094},{.076,.108}});
                            Turn(Room,Brass,Leg,{{.093,.356},{.102,.361},{.102,.384},{.094,.389}});
                        }
                    }
                }
            }
            else if (Model==111)
            {
                for (double U:{-12.21,7.86})
                {
                    Linen(Room,V(U+1.51,11.429,0.),U<0?Cream:Flax);
                    const auto Valve=V(U+.972,13.581,.59);
                    Room.Pipe(Brass,Valve-X*.035,Valve+X*.05,.018,12,-1.,1.,true);
                    Room.Pipe(Chrome,Valve+X*.024-Z*.59,Valve+X*.024+Z*.052,.013,10);
                    Room.Hoop(Brass,Valve+X*.024+Z*.052,X*.036,Y*.036,.0046,14);
                    const auto Ledge=V(U,13.716,3.141);
                    Room.Rail(Cream,Ledge-X*2.66,Ledge+X*2.66,.039,.035,Y);
                }
            }
            else if (Model==119)
            {
                for (V C:{V(3.32,10.91,0.),V(-5.624,3.107,0.)})
                {
                    for (double S:{-1.,1.})
                    {
                        const auto Line=C+Y*(S*.434)+Z*.562;
                        Room.Rail(Brass,Line-X*.848,Line+X*.848,.007,.009,Z);
                        Teacup(Room,C+V(.586*S,.128*S,.577),S);
                        for (double K:{-1.,1.})
                        {
                            const auto Foot=C+V(K*.721,S*.321,0.);
                            Turn(Room,Oak,Foot,{{.057,.029},{.063,.045},{.063,.063},{.052,.087},{.05,.098}});
                            Turn(Room,Brass,Foot,{{.051,.36},{.057,.371},{.056,.388},{.05,.391}});
                        }
                    }
                }
            }
            else if (Model==115)
            {
                const auto Page=V(-1.376,3.022,.810);
                for (double K:{-1.,1.})
                {
                    const auto A=Page+X*(K*.113);
                    Room.Rail(Cotton,A-Y*.146,A+Y*.146,.212,.007,Z);
                    for (int32 I=0;I<11;++I)
                    {
                        const auto Row=A+Y*(I*.02-.103)+Z*.004;
                        Room.Rail(Flax,Row-X*.085,Row+X*(I%5?.072:.038),.0024,.0009,Z,.71);
                    }
                }
                Teacup(Room,V(-.681,3.23,.792),1.);
            }
            else if (Model==104)
            {
                const V Deck(-6.16,13.088,.85);
                for (int32 J=0;J<5;++J)
                {
                    for (int32 I=-6;I<=6;++I)
                    {
                        const auto A=Deck+V(I*.034,J*.036,0.);
                        Room.Rail(Iron,A-X*.014,A+X*.014,.024,.004,Z,.61);
                    }
                }
                Room.Rail(Chrome,Deck-X*.059-Y*.063-Z*.0075,Deck+X*.059-Y*.063-Z*.0075,.087,.001,Z);
                const V Pen(-6.593,12.9,.813);
                Room.Pipe(Oak,Pen,Pen+V(.098,.116,0.),.005,12);
                Room.Pipe(Brass,Pen,Pen-V(.008,.011,0.),.005,12,.001);
            }
            Room.Place(Map,Frame,18.);
        }

        void Casements(FJoinery& Work,V Base,V Along,V Out)
        {
            const auto Head=Base+Z*2.997+Out*.195;
            Work.Rail(Cream,Head-Along*.969,Head+Along*.969,.034,.033,Out);
            const auto Ledge=Base+Z*.742+Out*.231;
            Work.Rail(Cream,Ledge-Along*.941,Ledge+Along*.941,.025,.029,Out,.933);
            for (double S:{-1.,1.})
            {
                const auto Jamb=Base+Along*(S*.763)+Out*.147;
                Work.Rail(Cream,Jamb+Z*.836,Jamb+Z*2.786,.027,.039,Out);
                const auto Support=Base+Along*(S*.703)+Out*.174;
                Work.Rail(Cream,Support+Z*.531,Support+Z*.722,.098,.097,Out);
                Work.Rail(Cream,Support+Z*.577-Out*.04,Support+Z*.73+Out*.054,.066,.04,Out);
                for (double H:{1.17,2.341})
                {
                    const auto Pin=Jamb+Along*(S*.049)+Out*.014+Z*H;
                    Work.Pipe(Copper,Pin-Z*.047,Pin+Z*.047,.011,8,-1.,1.,true);
                }
            }
        }

        void Residence(AAnzuDistrict* Map,const FTransform& Rooms,const FTransform& Tower)
        {
            FJoinery Porch;
            for (int32 S:{-1,1})
            {
                for (double U:{1.55,2.32})
                {
                    const V Post(U*S,-.84,0.);
                    for (double H:{.513,2.727})
                    {
                        Porch.Pipe(Cream,Post+Z*H,Post+Z*(H+.064),.15,8,.121);
                    }
                    Porch.Pipe(Pine,Post-Y*.108+Z*.505,Post-Y*.108+Z*2.719,.025,10);
                    for (int32 I=0;I<7;++I)
                    {
                        const double T=(I+.5)*Pi/14.;
                        const V P(U*S,-2.232+1.34*FMath::Cos(T),1.834+1.31*FMath::Sin(T));
                        Porch.Pipe(Brass,P-X*.09,P+X*.09,.021,8,-1.,1.,true);
                    }
                }
                for (int32 I=0;I<8;++I)
                {
                    const V P((.113+.226*I)*S,-3.015,3.18);
                    Porch.Pipe(Cream,P,P-Z*.122,.019,8,.036);
                    Porch.Pipe(Cream,P-Z*.12,P-Z*.17,.036,8,.008);
                }
                Porch.Rail(Pine,V(S*1.931,-2.123,4.24),V(0.,-2.123,5.69),.089,.084,Y);
                Porch.Rail(Cream,V(S*2.904,-3.056,3.184),V(0.,-3.056,3.184),.063,.069,Y);
                for (int32 I=0;I<6;++I)
                {
                    const double U=(I+.55)*.296;
                    Porch.Rail(Pine,V(U*S,-2.086,4.172),V(U*S,-2.086,5.543-U*.745),.038,.067,Y);
                }
            }
            const V Hanger(0.,-1.62,2.605);
            Porch.Pipe(Brass,Hanger-Z*.053,Hanger+Z*.011,.062,12,.139);
            Porch.Pipe(Brass,Hanger+Z*.279,Hanger+Z*.361,.186,12,.064);
            for (int32 I=0;I<8;++I)
            {
                const V D=Polar(Pi*I/4.);
                Porch.Pipe(Brass,Hanger+D*.133,Hanger+D*.177+Z*.283,.009,6);
            }
            Porch.Place(Map,Rooms,38.,true);

            FJoinery Frames;
            Frames.Origin=V(-2.,7.,3.9);
            for (double A:{-13.48,-11.2,-9.1,-6.95,-4.81,6.66,9.28})
                Casements(Frames,V(A,0.,0.),X,-Y);
            for (double A:{-8.961,-4.03,-1.65,1.65,6.66,9.28})
                Casements(Frames,V(A,0.,4.32),X,-Y);
            for (double A:{-8.51,-6.29,-4.12,-1.23,1.34,3.49})
            {
                Casements(Frames,V(A,14.,0.),X,Y);
                Casements(Frames,V(A,14.,4.32),X,Y);
            }
            for (double A:{-13.31,-11.31}) Casements(Frames,V(A,14.,0.),X,Y);
            for (double A:{1.69,4.18,8.14,12.49}) Casements(Frames,V(-15.,A,0.),Y,-X);
            for (double A:{7.353,10.246,12.616}) Casements(Frames,V(-15.,A,4.32),Y,-X);
            for (double A:{1.03,8.86,11.94}) Casements(Frames,V(11.,A,0.),Y,X);
            for (double A:{1.03,10.32,12.58}) Casements(Frames,V(11.,A,4.32),Y,X);
            for (double Side:{-1.,1.})
            {
                for (double Front:{-1.,1.})
                {
                    const V Root(-2.+Side*13.2,7.+Front*7.136,0.);
                    Frames.Pipe(Copper,Root-Z*.285,Root+Z*7.735,.045,14);
                    Frames.Pipe(Copper,Root+Z*7.735,Root+Z*7.918,.046,16,.109);
                    for (double H:{.121,1.921,3.698,5.558,7.306})
                    {
                        const auto Collar=Root+Z*H;
                        Frames.Pipe(Pine,Collar-Z*.019,Collar+Z*.019,.051,12);
                        Frames.Pipe(Copper,Collar,Collar-X*(Side*.121),.016,8);
                    }
                }
            }
            Frames.Place(Map,Rooms,54.,true);

            FJoinery Eaves;
            Eaves.Origin=V(-2.,6.,8.);
            for (double U:{-8.65,3.68})
            {
                for (int32 S:{-1,1})
                {
                    const V Stack(U,6.+.241*S,12.011);
                    Eaves.Pipe(Terra,Stack+Z*.3,Stack+Z*.405,.162,16,.206);
                    Eaves.Pipe(Terra,Stack+Z*.405,Stack+Z*.512,.206,16,.197,true);
                    Eaves.Pipe(Pine,Stack+Z*.511,Stack+Z*.515,.146,16,-1.,.5,true);
                }
            }
            const V Turret(7.52,12.4,0.);
            for (int32 I=0;I<8;++I)
            {
                const double A=(I+.5)*Pi/4.-Pi*.5;
                const V D=Polar(A),U=V::CrossProduct(Z,D);
                const V Center=Turret+D*2.113+Z*9.623;
                Eaves.Rail(Cream,Center-U*.872,Center+U*.872,.062,.137,D);
                for (int32 K=-3;K<=3;++K)
                {
                    const V P=Center+U*(K*.245);
                    Eaves.Rail(Pine,P-Z*.055-D*.145,P-Z*.07+D*.052,.094,.086,Z,.93);
                }
                for (int32 J=1;J<=11;++J)
                {
                    const double T=J/13.;
                    const double R=2.332-2.227*T+.022;
                    const double H=9.69+3.99*T;
                    Eaves.Pipe(Slate,Turret+Polar(A-Pi/8.)*R+Z*H,Turret+Polar(A+Pi/8.)*R+Z*H,.018,6,-1.,.85);
                }
            }
            for (int32 J:{-1,1})
            {
                const V Edge(-6.94+4.38*J,-1.016,7.965);
                const V Peak(-6.94,-1.016,11.522);
                Eaves.Rail(Pine,Edge,Peak,.113,.176,Y);
                Eaves.Rail(Cream,Edge-Z*.098,Peak-Z*.098,.046,.149,Y);
                for (int32 K=1;K<=16;++K)
                {
                    const V P=FMath::Lerp(Edge,Peak,K/17.)-Z*.133;
                    Eaves.Rail(Pine,P,P-Z*.138,.086,.108,Y);
                }
            }
            for (const double H:{11.42,11.51})
            {
                Eaves.Pipe(Slate,V(-15.773,7.,H),V(11.77,7.,H),.082,10);
            }
            Eaves.Place(Map,Tower,81.,true);
        }

        void Parterre(AAnzuDistrict* Map,const FTransform& Garden)
        {
            FJoinery Rill;
            Rill.Origin=V(-7.,32.,0.);
            for (int32 S:{-1,1})
            {
                for (int32 I=0;I<6;++I)
                {
                    const V P(-7.+S*(1.88+I*.339),41.87+I*.69,-.269);
                    Rill.Pipe(Brass,P,P+V(-S*.018,0,.064),.046,10,.03);
                    Rill.Pipe(ParkIron,P-Z*.003,P+Z*.015,.071,12,-1.,1.,true);
                }
                for (int32 I=0;I<26;++I)
                {
                    const V P(-7.+S*1.302,30.78+I*.608,-.243);
                    for (int32 J=0;J<4;++J)
                    {
                        const V A=P+X*(S*.027*(J%2))+Y*(J*.139);
                        Rill.Pipe(J%3?Coping:Granite,A-Z*.021,A+Z*.016,.062,7,.048,.72+.07*(I%4),true);
                    }
                }
                for (int32 I=0;I<3;++I)
                {
                    const V Center(-7.+S*4.468,44.067+.847*I,2.157);
                    for (int32 J:{-1,1})
                    {
                        const V Post=Center+X*(J*1.786);
                        Rill.Pipe(Brass,Post-Z*.088,Post+Z*.011,.099,12,.117);
                        Rill.Bend(Pine,9,.026,[&](double T)
                        {
                            return Post-X*(J*.564*(1.-FMath::Cos(Pi*.5*T)))+Z*(-.578+.962*FMath::Sin(Pi*.5*T));
                        },6);
                    }
                    Rill.Bend(Cream,24,.021,[&](double T)
                    {
                        return Center+X*(1.786*FMath::Cos(Pi*T))+Z*(.943*FMath::Sin(Pi*T)-.139);
                    });
                    for (int32 K=0;K<=12;++K)
                    {
                        const V P=Center+X*(1.786*FMath::Cos(Pi*K/12.))+Z*(.943*FMath::Sin(Pi*K/12.));
                        Rill.Pipe(Pine,P,P-Z*.139,.014,6);
                    }
                }
            }
            for (int32 I=0;I<12;++I)
            {
                const V Pier(-17.006,15.02+I*2.816,-.363);
                Rill.Rail(Coping,Pier+X*.245+Z*.483-Y*.161,Pier+X*.245+Z*.483+Y*.161,.139,.036,X);
                for (int32 J=0;J<3;++J)
                {
                    const V Edge=Pier+X*.266+Z*(.451+.033*J);
                    Rill.Rail(ParkIron,Edge-Y*.122,Edge+Y*.122,.014,.011,X,.81);
                }
                Rill.Rail(Granite,Pier+Z*1.212-Y*.288,Pier+Z*1.212+Y*.288,.579,.063,Z);
            }
            Rill.Place(Map,Garden,57.);
        }

        void Cover(FJoinery& Street,V C)
        {
            Street.Pipe(ParkIron,C-Z*.011,C+Z*.005,.336,42,-1.,1.,true);
            Street.Pipe(CastIron,C+Z*.005,C+Z*.009,.301,40,-1.,.67,true);
            Street.Hoop(CastIron,C+Z*.007,X*.322,Y*.322,.007,36);
            Street.Hoop(Iron,C+Z*.009,X*.248,Y*.248,.005,36);
            const V Face=C+Z*.011;
            Street.Pipe(CastIron,Face-X*.232-Y*.023,Face+X*.232-Y*.023,.011,7);
            for (int32 S:{-1,1})
            {
                const V P=Face+X*(S*.094);
                Street.Pipe(CastIron,P-Y*.062,P+Y*.133,.009);
                for (int32 J=-2;J<=2;++J)
                {
                    Street.Pipe(CastIron,P+Y*(.127-.009*FMath::Abs(J)),P+X*(.047*J)-Y*.023,.003,5);
                }
                for (int32 K=0;K<3;++K)
                {
                    Street.Bend(CastIron,9,.0036,[&](double T)
                    {
                        return Face+X*(S*.174*T)-Y*(.083+.031*K+.009*FMath::Sin(3.*Pi*T));
                    },5);
                }
            }
            for (int32 J=0;J<32;++J)
            {
                const V D=Polar(J*Pi/16.);
                Street.Pipe(ParkIron,Face+D*.269,Face+D*.29,.005,5);
            }
        }

        void Drain(FJoinery& Road,V Center,V Axis)
        {
            const V Across=V::CrossProduct(Z,Axis);
            Road.Rail(ParkIron,Center-Axis*.324,Center+Axis*.324,.277,.005,Z);
            for (int32 S:{-1,1})
            {
                const V L=Center+Across*(S*.134)+Z*.003;
                Road.Rail(CastIron,L-Axis*.333,L+Axis*.333,.021,.011,Z);
            }
            for (int32 I=-9;I<=9;++I)
            {
                const V Middle=Center+Axis*(I*.0349)+Z*.004;
                Road.Pipe(CastIron,Middle-Across*.126,Middle+Across*.126,.0072,6);
            }
        }

        void Transformer(FJoinery& Kit,V Pole)
        {
            // Street-side pole mount, support shoes, ribbed tank and glazed bushings.
            const V C=Pole+Y*.456+Z*5.273;
            Kit.Pipe(CastIron,C,C+Z*.892,.284,36,.283,.9,true);
            for (double H:{.035,.81})
            {
                const V Collar=C+Z*H;
                Kit.Pipe(Iron,Collar-Z*.017,Collar+Z*.019,.302,36,-1.,1.,true);
                const V Staple=Pole+Z*(5.273+H);
                Kit.Pipe(Iron,Staple-Z*.061,Staple+Z*.033,.151,20,-1.,1.,true);
                for (int32 Sign:{-1,1})
                {
                    const V Stem=Staple+X*(.123*Sign);
                    Kit.Rail(CastIron,Stem,Stem+Y*.254,.038,.055,X);
                    Kit.Pipe(Iron,Stem-Y*.022,Stem-Y*.044,.023,6,-1.,1.,true);
                }
            }
            for (int32 I=0;I<26;++I)
            {
                const V Radial=Polar((.5+I)*Pi/13.);
                const V Fin=C+Radial*.303;
                Kit.Rail(Iron,Fin+Z*.123,Fin+Z*.741,.015,.061,Radial,.82);
            }
            Kit.Pipe(Iron,C+Z*.884,C+Z*.932,.332,40,.287,1.,true);
            Kit.Hoop(Chrome,C+Z*.89,X*.332,Y*.332,.007,32);
            for (int32 Sign:{-1,1})
            {
                const V Bushing=C+X*(.162*Sign)+Z*.921;
                Kit.Pipe(Porcelain,Bushing,Bushing+Z*.249,.044,16,.027,1.,true);
                for (int32 J=0;J<4;++J)
                {
                    const V Disk=Bushing+Z*(.049+.046*J);
                    Kit.Pipe(Porcelain,Disk,Disk+Z*.025,.073-.005*J,16,.035,1.,true);
                }
                Kit.Pipe(Brass,Bushing+Z*.244,Bushing+Z*.295,.018,12,-1.,1.,true);
                Kit.Bend(ParkIron,16,.012,[&](double T)
                {
                    const V Insulator=Pole+Y*(Sign>0?.259:.181)+Z*(Sign>0?7.523:7.08);
                    return FMath::Lerp(Bushing+Z*.284,Insulator,T)
                        +(X*(.34*Sign)+Y*.184+Z*.167)*FMath::Sin(T*Pi);
                },8);
            }
            // Service cable coils, retaining clips and riser conduits.
            for (int32 K=0;K<3;++K)
                Kit.Hoop(ParkIron,Pole-Y*(.166+K*.022)+Z*4.23,X*.276,Z*.319,.011,32);
            for (double H:{3.929,4.514})
            {
                const V A=Pole+Z*H;
                Kit.Rail(CastIron,A-Y*.243,A-Y*.072,.042,.021,Z);
            }
            for (int32 K=0;K<2;++K)
            {
                const V P=Pole-X*.139+Y*(K*.061-.024);
                Kit.Pipe(Iron,P+Z*.022,P+Z*4.65,.021,12);
                for (int32 I=0;I<5;++I)
                {
                    const V Clamp=P+Z*(.38+.987*I);
                    Kit.Pipe(CastIron,Clamp,Clamp+Z*.031,.027,12,-1.,1.,true);
                }
            }
        }

        void Slope(AAnzuDistrict* Map,const FTransform& Crossing)
        {
            FJoinery Utility;
            const V Poles[]={{2.32,2.236,.316},{11.6,2.293,1.461},{28.27,2.211,3.648}};
            Transformer(Utility,Poles[1]);
            for (const V& Pole:Poles)
            {
                for (int32 K=0;K<4;++K)
                {
                    const V P=Pole+Z*(7.08+.443*K);
                    Utility.Pipe(Iron,P-Y*.181-Z*.135,P+Y*.514-Z*.135,.026,8);
                    const V Insulator=P+Y*(.181+.078*K);
                    Utility.Pipe(Enamel,Insulator-Z*.145,Insulator+Z*.032,.036,8,.055,1.,true);
                    for (int32 T=0;T<3;++T)
                    {
                        const V Neck=Insulator-Z*(.026+.034*T);
                        Utility.Pipe(Enamel,Neck,Neck+Z*.018,.069,9,.043);
                    }
                    Utility.Pipe(Iron,P-Z*.189,P-Z*.099,.143,12);
                }
                const V Body=Pole+X*.209+Z*5.561;
                Utility.Rail(CastIron,Body,Body+Z*.591,.394,.22,X);
                for (int32 K=0;K<7;++K)
                {
                    const V A=Body+X*.117+Z*(.093+.046*K);
                    Utility.Rail(Iron,A-Y*.134,A+Y*.134,.015,.017,X);
                }
                Utility.Bend(Iron,11,.017,[&](double T)
                {
                    return Body-Z*(.52*FMath::Sin(Pi*.63*T))-X*(.213*T)+Y*(.143*T);
                });
            }
            for (int32 J=0;J<2;++J)
            {
                for (int32 K=0;K<4;++K)
                {
                    Utility.Bend(Iron,16,.0095,[&](double T)
                    {
                        const V P=FMath::Lerp(Poles[J],Poles[J+1],T);
                        return P+Y*(.181+.078*K)+Z*(7.08+.443*K-(J?1.97:.95)*T*(1.-T));
                    },6,.78);
                }
            }
            const V Post(-.63,4.437,0.);
            for (int32 K=0;K<2;++K)
            {
                Utility.Bend(ParkIron,18,.012,[&](double T)
                {
                    return FMath::Lerp(Post+Z*6.58,Poles[0]+Z*6.59,T)+Z*(K*.13-1.051*T*(1.-T));
                });
            }
            Utility.Place(Map,Crossing,68.,true);

            FJoinery Road;
            Cover(Road,V(-2.228,-2.014,0.));
            Cover(Road,V(-3.214,8.936,0.));
            for (double D:{-3.868,-9.469,-14.167})
            {
                Drain(Road,V(-.289,D,.004),Y);
            }
            Drain(Road,V(-3.375,6.087,.004),Y);
            for (int32 K=0;K<2;++K)
            {
                const V Bottom=V(2.457,4.005,.76+K*.697);
                Road.Pipe(Iron,Bottom-Y*.019,Bottom-Y*.026,.18,22,-1.,.5,true);
                for (int32 J=1;J<=5;++J)
                {
                    Road.Hoop(CastIron,Bottom-Y*.04,X*(J*.034),Z*(J*.034),.004,18);
                }
                for (int32 J=0;J<5;++J)
                {
                    const V End=Bottom-Y*.045;
                    Road.Pipe(CastIron,End,End+(X*FMath::Cos(J*2.*Pi/5.)+Z*FMath::Sin(J*2.*Pi/5.))*.183,.005);
                }
            }
            Road.Place(Map,Crossing,34.);
        }

        void DressedFace(FJoinery& Work,const V& Base,const V& U,const V& Up,const V& Out,
            double Width,double Height,double Relief,double Offset,double Value)
        {
            auto& S=Work.Sections.FindOrAdd(Granite);
            const V C=Base-Work.Origin;
            const double Bevel=FMath::Min(.009,Width*.12);
            const int32 Start=S.Points.Num();
            for (int32 Ring=0;Ring<2;++Ring)
            {
                const double Pad=Ring?Bevel:0.;
                for (int32 I=0;I<4;++I)
                {
                    const double A=(I==1 || I==2)?Width-Pad:Pad;
                    const double B=I>=2?Height-Pad:Pad;
                    const V Rim=U*(A>Width*.5?1.:-1.)+Up*(B>Height*.5?1.:-1.);
                    const V N=Ring?Out:(Out+Rim*.73).GetSafeNormal();
                    S.Add(C+U*A+Up*B+Out*(Ring?Relief:.0),N,(U-N*V::DotProduct(U,N)).GetSafeNormal(),
                          A*.61+Offset,B*.61+Offset*.63,Ring?Value:Value*.62);
                }
            }
            for (int32 I=0;I<4;++I)
            {
                const int32 A=Start+I,B=Start+((I+1)%4);
                S.Tri(A,B,A+4);
                S.Tri(B,B+4,A+4);
            }
            S.Tri(Start+4,Start+5,Start+6);
            S.Tri(Start+6,Start+7,Start+4);
        }

        void Paving(FJoinery& Work,V A,V Along,V Across,double Length,double Width,int32 Rows)
        {
            const double Depth=Width/Rows;
            for (int32 J=0;J<Rows;++J)
            {
                for (double Step=-(J%2)*.39;Step<Length;Step+=.78)
                {
                    const double Low=FMath::Max(0.,Step),High=FMath::Min(Step+.78,Length);
                    if (High-Low<.04) continue;
                    DressedFace(Work,A+Along*(Low+.003)+Across*(J*Depth+.003),Along,Across,Z,
                        High-Low-.006,Depth-.006,.005,.38*Step+.13*J,.90+.08*FMath::Cos(Step+J));
                }
            }
        }

        void Bluff(FJoinery& Work,const V& A,const V& Along,const V& Out,double Length,int32 Courses,bool AtEnd,bool HasPost)
        {
            const V B=A+Along*Length;
            const double Height=Courses*.22;
            Work.Rail(Coping,A+Z*(Height*.5-.02),B+Z*(Height*.5-.02),Height+.04,.246,Out,.66);
            for (int32 Course=0;Course<Courses;++Course)
            {
                for (double T=Course%2?-.535:0.;T<Length;T+=1.07)
                {
                    for (int32 Face=0;Face<2;++Face)
                    {
                        const double Low=FMath::Max(0.,T+(Face?.82:0.)),High=FMath::Min(Length,T+(Face?1.07:.82));
                        if (High-Low<.035) continue;
                        const double Seed=Low*4.63+Course*1.68+A.X*.68+A.Y*.52;
                        const double Noise=FMath::Sin(Seed*2.19);
                        DressedFace(Work,A+Z*(.005+.22*Course)+Along*(Low+.005)+Out*.122,
                            Along,Z,Out,High-Low-.01,.21,.015+.005*Noise,Seed,.85+Noise*.11);
                    }
                }
            }
            const int32 Caps=FMath::Max(1,FMath::RoundToInt(Length/.86));
            for (int32 I=0;I<Caps;++I)
            {
                const V P=A+Z*(Height+.042)+Along*(Length*I/Caps+.003);
                Work.Rail(Granite,P,P+Along*(Length/Caps-.006),.09,.313,Out,.97);
            }
            const V Gate=AtEnd?B-Along*.13:A+Along*.13;
            const double Top=FMath::Max(1.02,Height+.27);
            Work.Rail(Granite,Gate-Z*.04,Gate+Z*Top,.278,.302,Out);
            Work.Rail(Coping,Gate+Z*Top,Gate+Z*(Top+.058),.325,.349,Out);
            if (HasPost)
            {
                const V Slot=Gate+Z*(Top-.21)+Out*.178;
                Work.Rail(ParkIron,Slot-Along*.12,Slot+Along*.12,.153,.072,Out);
                Work.Rail(Brass,Slot-Along*.099+Out*.041,Slot+Along*.099+Out*.041,.027,.015,Out);
                Work.Pipe(ParkIron,Gate+Z*(Top-.36)+Out*.145,Gate+Z*(Top-.36)+Out*.173,.035,12,-1.,1.,true);
            }
        }

        void ParkLot(AAnzuDistrict* Map)
        {
            FJoinery Lot;
            const V Base(-64.70,26.9,-.734);
            Lot.Origin=Base;
            auto P=[&](double D,double W,double H=0.){return Base-X*D+Y*W+Z*H;};
            auto& Top=Lot.Sections.FindOrAdd(Asphalt);
            for (const auto& Tex:{FVector2D(0,-8.48),FVector2D(0,8.48),FVector2D(20.91,8.48),FVector2D(20.91,-8.48)})
                Top.Add(P(Tex.X,Tex.Y)-Base,Z,X,-Tex.X*.22,Tex.Y*.22,1.);
            Top.Tri(0,1,2); Top.Tri(2,3,0);
            for (int32 S:{-1,1})
            {
                Lot.Rail(Granite,P(.03,8.49*S,-.106),P(20.91,8.49*S,-.106),.39,.18,Y);
                Lot.Rail(Granite,P(.026,3.62*S,-.083),P(.026,8.44*S,-.083),.235,.13,X);
                const int32 Start=S<0?1:0;
                for (int32 I=Start;I<=9;++I)
                {
                    const double D=.14+2.29*I;
                    Lot.Rail(WhitePaint,P(D,S*3.24,.004),P(D,S*8.24,.004),.086,.009,Z);
                    if (I==9) continue;
                    for (double Side:{-.65,.65})
                    {
                        const V Stop=P(D+1.145+Side,S*7.39,.049);
                        Lot.Rail(Granite,Stop-X*.275,Stop+X*.275,.098,.166,Y);
                        Lot.Rail(Amber,Stop-X*.098-Y*S*.085,Stop+X*.098-Y*S*.085,.044,.009,Y);
                    }
                }
                for (int32 K=0;K<=9;++K)
                {
                    const V Post=P(.19+K*2.28,8.48*S,.088);
                    Lot.Pipe(ParkIron,Post,Post+Z*.68,.03,8,-1.,1.,true);
                }
                Lot.Pipe(ParkIron,P(.19,8.48*S,.714),P(20.71,8.48*S,.714),.032);
                Lot.Pipe(ParkIron,P(.19,8.48*S,.337),P(20.71,8.48*S,.337),.019);
            }
            Lot.Rail(Granite,P(20.88,-8.46,-.105),P(20.88,8.46,-.105),.40,.17,X);
            const V Sign=P(.49,-3.91,.0);
            Lot.Pipe(ParkIron,Sign,Sign+Z*3.1,.064);
            Lot.Rail(Cobalt,Sign+Z*2.37,Sign+Z*3.26,.88,.136,X);
            for (int32 S:{-1,1})
            {
                const V Letter=Sign+X*(.076*S)+Z*2.81;
                Lot.Rail(Enamel,Letter-Y*.17*S-Z*.293,Letter-Y*.17*S+Z*.297,.085,.016,X);
                Lot.Rail(Enamel,Letter-Y*.18*S+Z*.258,Letter+Y*.047*S+Z*.258,.08,.016,X);
                Lot.Rail(Enamel,Letter-Y*.18*S-Z*.027,Letter+Y*.047*S-Z*.027,.08,.016,X);
                Lot.Bend(Enamel,11,.038,[&](double T)
                {
                    return Letter+Y*(S*(.047+.15*FMath::Sin(Pi*T)))+Z*(.115+.143*FMath::Cos(Pi*T));
                });
            }
            const V Meter=P(1.15,-5.18);
            Lot.Rail(Enamel,Meter,Meter+Z*1.71,.76,.65,X);
            Lot.Rail(Cobalt,Meter+Z*1.71,Meter+Z*1.84,.83,.86,X);
            Lot.Rail(ParkIron,Meter+Z*.92+Y*.338,Meter+Z*1.55+Y*.338,.57,.066,Y);
            Lot.Rail(Lamp,Meter+Z*1.27+Y*.381,Meter+Z*1.45+Y*.381,.379,.025,Y);
            for (int32 K=-1;K<=1;++K)
            {
                const V Key=Meter+X*(K*.124)+Y*.364+Z*1.11;
                Lot.Pipe(K==0?Vermilion:Enamel,Key,Key+Y*.034,.039,9,-1.,1.,true);
            }
            for (int32 I=0;I<7;++I)
            {
                const V M=P(1.21+I*.96,0.,.006);
                Lot.Rail(Amber,M-X*.26,M+X*.26,.086,.01,Z);
            }
            Lot.Place(Map,FTransform::Identity,214.);
        }

        void YamatePaving(AAnzuDistrict* Map,const FTransform& Frame)
        {
            for (int32 I=0;I<5;++I)
            {
                const double Start=-91.42+I*35.76;
                FJoinery Walk;
                Walk.Origin=V(-55.1,Start+17.88,-.738);
                Paving(Walk,V(-55.876,Start,-.739),Y,X,35.76,1.599,4);
                Walk.Place(Map,Frame,61.);
            }
        }

        void Gate(AAnzuDistrict* Map,const FTransform& Entrance)
        {
            YamatePaving(Map,Entrance);
            FJoinery Corner;
            Corner.Origin=V(-59.4,11.,-.8);
            Cover(Corner,V(-58.28,11.24,-.8));
            Cover(Corner,V(-61.5,2.382,-.8));
            for (double D:{1.02,7.063,14.957,21.691})
            {
                Drain(Corner,V(-56.205,D,-.796),Y);
            }
            for (double D:{2.31,17.29})
            {
                Drain(Corner,V(-62.611,D,-.796),Y);
            }
            Corner.Place(Map,Entrance,38.);
        }
    }

    // The local X axis in FJoinery is the street tangent, Y is across the kerb.
    // Split long runs for distance and frustum culling. The covers sit flush with driveways.
    void RainChannels(AAnzuDistrict* Map,const FVector& A,const FVector& B)
    {
        const double Length=(B-A).Length();
        const int32 Count=FMath::Max(1,FMath::RoundToInt(Length/.60));
        const double Pitch=Length/Count;
        const FVector Along=(B-A)/Length;
        const FRotator Facing(0.,Along.Rotation().Yaw-90.,0.);
        for (int32 Start=0;Start<Count;Start+=48)
        {
            const int32 End=FMath::Min(Start+48,Count);
            FJoinery Strip;
            const double Run=(End-Start)*Pitch;
            Strip.Rail(ParkIron,V(0.,0.,-.004),V(Run,0.,-.004),.285,.014,Z,.61);
            for (int32 S:{-1,1})
            {
                const V Edge(0.,S*.147,.001);
                Strip.Rail(Concrete,Edge,Edge+X*Run,.019,.022,Z);
            }
            for (int32 K=Start;K<End;++K)
            {
                const V P=X*(Pitch*(K-Start+.5));
                const V Span=X*(Pitch*.5-.004);
                if ((K+3)%19==0)
                {
                    for (int32 S:{-1,1})
                    {
                        const V Lip=P+Z*.009+Y*(S*.124);
                        Strip.Rail(CastIron,Lip-Span,Lip+Span,.022,.014,Z);
                    }
                    for (int32 I=0;I<16;++I)
                    {
                        const V Bar=P+Z*.009+X*(Pitch*((I+.5)/16.-.5));
                        Strip.Rail(CastIron,Bar-Y*.12,Bar+Y*.12,.014,.012,Z);
                    }
                }
                else
                {
                    const V Top=P+Z*.006;
                    const double Variation=.83+.165*FMath::Abs(FMath::Sin(7.93*K+A.X));
                    Strip.Rail(Concrete,Top-Span,Top+Span,.270,.018,Z,Variation);
                    for (int32 S:{-1,1})
                    {
                        const V Slot=P+X*(S*(Pitch*.5-.029))+Z*.0153;
                        Strip.Rail(ParkIron,Slot-Y*.041,Slot+Y*.041,.018,.0017,Z,.48);
                    }
                }
            }
            Strip.Place(Map,FTransform(Facing,(A+Along*(Pitch*Start))*100.),51.);
        }
    }

    void Cedars(AAnzuDistrict* Map,const TArray<FVector>& Roots)
    {
        FRandomStream Seed(1895);
        for (const FVector& Root:Roots)
        {
            FJoinery Plant;
            const V Base=ToEngine(Root);
            Plant.Origin=Base;
            const double Height=Seed.FRandRange(10.2f,15.4f);
            const V Lean=Polar(Seed.FRand()*2.*Pi)*Height*.045;
            auto Stem=[&](double T){return Base+Z*(T*Height)+Lean*T*T;};
            for (int32 I=0;I<9;++I)
            {
                const double L=I/9.,H=(I+1)/9.;
                Plant.Pipe(Bark,Stem(L),Stem(H),.021*Height*(1.03-L),10,.021*Height*(1.03-H));
            }
            auto& Crown=Plant.Sections.FindOrAdd(Needles);
            for (int32 I=0;I<62;++I)
            {
                const double T=.205+.78*(I+Seed.FRand()*.8)/62.;
                const double Size=FMath::Pow(1.-T,.73);
                const double Span=(.018+.31*Size)*Height*Seed.FRandRange(.68f,1.14f);
                const V Axis=Polar(2.399963*I+Seed.FRand()*.58),Side=V::CrossProduct(Z,Axis);
                const V P=Stem(T);
                const double Hook=Seed.FRandRange(.03f,.15f);
                auto Bough=[&](double U)
                {
                    return P+Axis*(U*Span)+Side*(Hook*Span*U*U)+Z*(Span*(.25*U-.31*U*U)+U*(T*T)*.72);
                };
                for (int32 J=0;J<4;++J)
                {
                    const double U=J*.25;
                    Plant.Pipe(Bark,Bough(U),Bough(U+.25),.019*Span*(1.04-U),6,.019*Span*(.79-U),.79);
                }
                for (int32 J=0;J<15;++J)
                {
                    const double U=.17+.82*(J+Seed.FRand())/15.;
                    const double L=(.37+.78*Size)*(1.15-.22*U)*Seed.FRandRange(.7f,1.2f);
                    const V Start=Bough(U);
                    const V D=(Axis*.55+Side*((J%2?1.:-1.)*(1.22-U))+Z*Seed.FRandRange(-.43f,.35f)).GetSafeNormal();
                    const V W=V::CrossProduct(Z,D).GetSafeNormal();
                    const double Twist=Seed.FRandRange(-.93f,.93f);
                    const V Edge=(W*FMath::Cos(Twist)+V::CrossProduct(D,W)*FMath::Sin(Twist))*(L*.39);
                    const V Normal=(V::CrossProduct(D,Edge).GetSafeNormal()+Z*.6).GetSafeNormal();
                    for (int32 K=0;K<3;++K)
                    {
                        const double F=K*.5;
                        const V Q=Start+D*L*F-Z*(L*F*F*.26)-Plant.Origin;
                        const V N=(Normal+D*F*.37).GetSafeNormal();
                        const double Shade=.47+.37*T+.1*F;
                        Crown.Add(Q-Edge,N,D,F,0.,Shade);
                        const int32 End=Crown.Add(Q+Edge,N,D,F,1.,Shade);
                        if (K) Crown.Strip(End,2);
                    }
                }
            }
            Plant.Place(Map,FTransform::Identity,225.,true);
        }
    }

    void Frontages(AAnzuDistrict* Map,const TArray<FFrontage>& Walls)
    {
        TMap<FIntPoint,FJoinery> Blocks;
        for (const auto& W:Walls)
        {
            const V A=ToEngine(W.Start),B=ToEngine(W.End),Out=ToEngine(W.Facing);
            const V Along=(B-A).GetSafeNormal();
            const double Length=(B-A).Size();
            const FIntPoint Key(FMath::FloorToInt(A.X/32.),FMath::FloorToInt(A.Y/32.));
            auto& Work=Blocks.FindOrAdd(Key);
            Work.Origin=V(32.*Key.X+16.,32.*Key.Y+16.,0.);
            Bluff(Work,A,Along,Out,Length,W.Courses,W.bEnd,W.bMailbox);
            if (W.bPave) Paving(Work,A+Out*.17+Z*.013,Along,Out,Length,.294,1);
        }
        for (auto& Pair:Blocks) Pair.Value.Place(Map,FTransform::Identity,108.,true);
        UE_LOG(LogTemp,Display,TEXT("Anzu Yamate: %d dressed wall spans in %d street blocks"),Walls.Num(),Blocks.Num());
    }

    void Dress(AAnzuDistrict* Map,const TSharedPtr<FJsonObject>& Scene)
    {
        const auto& Nodes=Scene->GetArrayField(TEXT("nodes"));
        for (int32 I=0;I<Nodes.Num();++I)
        {
            const auto Node=Nodes[I]->AsObject();
            const FString Name=Node->GetStringField(TEXT("label"));
            const int32 Model=Node->GetIntegerField(TEXT("mesh"));
            if (Model==104 || Model==105 || Model==107 || Model==111 || Model==115 || Model==119)
            {
                auto Frame=Resolve(Nodes,I);
                Frame.SetScale3D(Frame.GetScale3D().GetAbs());
                Interiors(Map,Frame,Model);
            }
            else if (Name==TEXT("ChapelTrim"))
            {
                auto Frame=Resolve(Nodes,Node->GetIntegerField(TEXT("parent")));
                Frame.SetTranslation(Resolve(Nodes,I).GetTranslation());
                Chapel(Map,Frame);
            }
            else if (Name==TEXT("Bronze cascade"))
            {
                Plaza(Map,Resolve(Nodes,I));
            }
            else if (Name==TEXT("BGTower"))
            {
                const auto Rooms=Resolve(Nodes,Node->GetIntegerField(TEXT("parent")));
                auto Tower=Rooms;
                Tower.SetTranslation(Resolve(Nodes,I).GetTranslation());
                Residence(Map,Rooms,Tower);
            }
            else if (Name==TEXT("Italian garden"))
            {
                Parterre(Map,Resolve(Nodes,I));
            }
            else if (Name==TEXT("Ishikawa"))
            {
                auto Frame=Resolve(Nodes,Node->GetIntegerField(TEXT("parent")));
                Frame.SetTranslation(Resolve(Nodes,I).GetTranslation());
                Slope(Map,Frame);
            }
            else if (Name==TEXT("Park approach"))
            {
                Gate(Map,Resolve(Nodes,I));
            }
        }
        Belvedere(Map);
        ParkLot(Map);
    }
}
