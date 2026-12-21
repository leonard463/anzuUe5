#include "AnzuRest.h"
#include "AnzuDistrict.h"
#include "AnzuRig.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "Math/RotationMatrix.h"

namespace AnzuRooms
{
    FVector At(double X,double H,double Depth);
}

namespace AnzuHome
{
    using namespace AnzuRooms;
    using FProp=TWeakObjectPtr<UProceduralMeshComponent>;
    const FVector X=FVector::ForwardVector,Y=FVector::RightVector,Z=FVector::UpVector;
    const FVector Burner=At(-14.365,.993,3.443);
    const FVector Plate=At(-14.342,.954,3.991);
    const FVector Page=At(-.503,5.1396,3.061);
    constexpr int32 LastRow=10;
    constexpr float LineTime=3.35f;
    constexpr float Served=8.38f;

    struct FSurface
    {
        TArray<FVector> V,N;
        TArray<FVector2D> UV;
        TArray<int32> Tri;
        void Add(FVector P,FVector Normal)
        {
            V.Add(P);
            N.Add(Normal);
            UV.Emplace((P.X+P.Z)*.043,(P.Y+P.Z*.33)*.043);
        }
        void Build(UProceduralMeshComponent* Part,int32 Id,UMaterialInterface* Finish) const
        {
            Part->CreateMeshSection(Id,V,Tri,N,UV,TArray<FColor>(),TArray<FProcMeshTangent>(),false);
            Part->SetMaterial(Id,Finish);
        }
    };

    // A small lathe and strip batch. Each utensil is built once on first use,
    // then moved as a whole rather than resubmitting sections during a toss.
    struct FForm
    {
        TMap<UMaterialInterface*,FSurface> Batches;
        void Turn(UMaterialInterface* M,FVector P,FVector Up,
                  std::initializer_list<FVector2D> Path,int32 Count=20,double Irregular=0.)
        {
            Up.Normalize();
            const FQuat Q=FRotationMatrix::MakeFromZ(Up).ToQuat();
            FSurface& S=Batches.FindOrAdd(M);
            const FVector2D* Profile=Path.begin();
            const int32 Length=int32(Path.size());
            for (int32 K=0;K<Length;++K)
            {
                const auto Delta=Profile[FMath::Min(K+1,Length-1)]-Profile[FMath::Max(K-1,0)];
                const int32 Base=S.V.Num();
                for (int32 J=0;J<Count;++J)
                {
                    const double Angle=J*UE_TWO_PI/Count;
                    const FVector D=Q.RotateVector({FMath::Cos(Angle),FMath::Sin(Angle),0});
                    const double Ripple=Irregular*(.53*FMath::Sin(Angle*7.)+.28*FMath::Sin(Angle*3.)+.19*FMath::Sin(Angle*13.));
                    S.Add(P+D*(Profile[K].X*(1.+Ripple*.055))+Up*(Profile[K].Y+Ripple*.054*Profile[K].X),
                          (D*Delta.Y-Up*Delta.X).GetSafeNormal());
                    if (K)
                    {
                        const int32 A=Base+J,B=Base+(J+1)%Count;
                        S.Tri.Append({A-Count,A,B,B,B-Count,A-Count});
                    }
                }
            }
        }
        void Rod(UMaterialInterface* M,FVector A,FVector B,double R,int32 Count=10)
        {
            const double Length=(B-A).Size();
            if (Length<.0001) return;
            Turn(M,A,B-A,{{.001,0},{R,0},{R,Length},{.001,Length}},Count);
        }
        void Slat(UMaterialInterface* M,FVector A,FVector B,double R0,double R1,double Half)
        {
            const FVector U=(B-A).GetSafeNormal();
            const FVector V=FVector::CrossProduct(Z,U).GetSafeNormal();
            const FVector H=FVector::CrossProduct(U,V)*Half;
            auto& S=Batches.FindOrAdd(M);
            auto Face=[&](FVector P,FVector L,FVector R,FVector O)
            {
                const FVector Normal=FVector::CrossProduct(L-P,O-P).GetSafeNormal();
                const int32 I=S.V.Num();
                for (const FVector& Pt:{P,L,R,O}) S.Add(Pt,Normal);
                S.Tri.Append({I,I+2,I+1,I,I+3,I+2});
            };
            for (double T:{-1.,1.})
            {
                Face(A+T*(H-V*R0),B+T*(H-V*R1),B+T*(H+V*R1),A+T*(H+V*R0));
                Face(A+T*(H+V*R0),B+T*(H+V*R1),B+T*(V*R1-H),A+T*(V*R0-H));
            }
            Face(A+V*R0-H,A-V*R0-H,A-V*R0+H,A+V*R0+H);
            Face(B-V*R1-H,B+V*R1-H,B+V*R1+H,B-V*R1+H);
        }
        void Build(UProceduralMeshComponent* Mesh)
        {
            int32 Section=0;
            for (const auto& Entry:Batches) Entry.Value.Build(Mesh,Section++,Entry.Key);
            Batches.Reset();
        }
    };
    static UProceduralMeshComponent* NewProp(AAnzuDistrict* Host)
    {
        auto* Part=NewObject<UProceduralMeshComponent>(Host);
        Part->SetupAttachment(Host->GetRootComponent());
        Part->SetMobility(EComponentMobility::Movable);
        Part->SetCanEverAffectNavigation(false);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetVisibleInRayTracing(false);
        Part->SetVisibility(false);
        Part->SetCastShadow(true);
        Part->RegisterComponent();
        return Part;
    }
    static void PlaceProp(FProp Part,FVector Where,FQuat Q=FQuat::Identity,FVector Scale=FVector::OneVector)
    {
        if (!Part.IsValid()) return;
        const bool bShow=Scale.GetMin()>.005;
        if (bShow) Part->SetWorldTransform(FTransform(Q,Where,Scale));
        if (bShow!=Part->IsVisible()) Part->SetVisibility(bShow);
    }

    static UMaterialInstanceDynamic* Enamel(AAnzuDistrict* Host,FLinearColor Color,float Roughness=.44f,int32 Base=183)
    {
        auto* Finish=UMaterialInstanceDynamic::Create(Host->MaterialAt(Base),Host);
        Finish->SetVectorParameterValue(TEXT("Tint"),Color);
        Finish->SetScalarParameterValue(TEXT("Rough"),Roughness);
        return Finish;
    }

    // A page is written one expression at a time. Pen and ink share the
    // very same polyline, including the lifts between letters.
    struct FStroke
    {
        FVector From,To;
    };
    struct FNotebook
    {
        FSurface Lines[LastRow+1];
        TArray<FStroke> Strokes[LastRow+1];
        int32 Line=-1,Last=-1;
        void Draw(UProceduralMeshComponent* Sheet,UMaterialInterface* Ink)
        {
            static const TCHAR* Problems[]={
                TEXT("120+60=180"),TEXT("180+180=360"),TEXT("90+90=180"),TEXT("180-45=135"),
                TEXT("3x45=135"),TEXT("4x90=360"),TEXT("360-90=270"),TEXT("270+45=315"),
                TEXT("180-30=150"),TEXT("150+60=210"),TEXT("210+150=360")};
            static_assert(UE_ARRAY_COUNT(Problems)==LastRow+1);
            for (int32 R=0;R<=LastRow;++R)
            {
                auto& S=Lines[R];
                auto& Moves=Strokes[R];
                const TCHAR* Sum=Problems[R];
                double D=3.67;
                for (int32 Char=0;Sum[Char];++Char)
                {
                    const TCHAR Glyph=Sum[Char];
                    const FVector Root=X*(-9.97+1.6352*(3+R))-Y*D;
                    auto Point=[&](double U,double V){return Root-X*(.27+.80*V)-Y*(.582*U+.072*V);};
                    auto Stroke=[&](double U0,double V0,double U1,double V1)
                    {
                        const FVector A=Point(U0,V0),B=Point(U1,V1);
                        const FVector Normal=FVector::CrossProduct(Z,B-A).GetSafeNormal()*.034;
                        const int32 Id=S.V.Num();
                        S.Add(A+Normal,Z); S.Add(A-Normal,Z);
                        S.Add(B-Normal,Z); S.Add(B+Normal,Z);
                        S.Tri.Append({Id,Id+2,Id+1,Id,Id+3,Id+2});
                        Moves.Add({A,B});
                    };
                    if (Glyph>='0' && Glyph<='9')
                    {
                        static constexpr uint8 Segments[]={63,6,91,79,102,109,125,7,127,111};
                        const uint8 Digit=Segments[Glyph-'0'];
                        if (Digit&1)  Stroke(0,1,1,1);
                        if (Digit&2)  Stroke(1,1,1,.5);
                        if (Digit&4)  Stroke(1,.5,1,0);
                        if (Digit&8)  Stroke(1,0,0,0);
                        if (Digit&16) Stroke(0,0,0,.5);
                        if (Digit&32) Stroke(0,.5,0,1);
                        if (Digit&64) Stroke(0,.5,1,.5);
                    }
                    else if (Glyph=='x')
                    {
                        Stroke(0,.8,1,.2); Stroke(1,.8,0,.2);
                    }
                    else if (Glyph=='=')
                    {
                        Stroke(0,.64,1,.64); Stroke(0,.36,1,.36);
                    }
                    else
                    {
                        Stroke(0,.5,1,.5);
                        if (Glyph=='+') Stroke(.5,.88,.5,.12);
                    }
                    D+=1.197+.038*FMath::Sin(R*3.+Char*5.);
                }
                S.Build(Sheet,R,Ink);
                Sheet->SetMeshSectionVisible(R,false);
            }
            Sheet->SetCastShadow(false);
        }
        void Reset(UProceduralMeshComponent* Sheet)
        {
            Line=Last=-1;
            for (int32 R=0;R<=LastRow;++R) Sheet->SetMeshSectionVisible(R,false);
        }
        FVector Trace(UProceduralMeshComponent* Sheet,float Time)
        {
            const float Units=FMath::Max(0.f,(Time-.883f)/LineTime);
            const int32 R=FMath::Min(LastRow,FMath::FloorToInt(Units));
            const bool bReview=Units>=LastRow+1;
            const float T=bReview?1.f:FMath::Frac(Units);
            auto& Moves=Strokes[R];
            auto& S=Lines[R];
            const float Step=FMath::Min(T/.784f,1.f)*Moves.Num();
            const int32 J=FMath::Min(Moves.Num()-1,FMath::FloorToInt(Step));
            // The travelling stroke is occluded by the nib. Only submit a
            // change when it is finished. Previous rows keep their buffers.
            if (Line!=R || Last!=int32(Step))
            {
                if (Line!=R)
                {
                    for (int32 I=FMath::Max(0,Line);I<R;++I)
                    {
                        Sheet->UpdateMeshSection(I,Lines[I].V,Lines[I].N,Lines[I].UV,TArray<FColor>(),TArray<FProcMeshTangent>());
                        Sheet->SetMeshSectionVisible(I,true);
                    }
                    Line=R;
                }
                Last=int32(Step);
                TArray<FVector> Points=S.V;
                for (int32 I=4*Last;I<Points.Num();++I) Points[I]=Moves[J].From;
                Sheet->UpdateMeshSection(R,Points,S.N,S.UV,TArray<FColor>(),TArray<FProcMeshTangent>());
                Sheet->SetMeshSectionVisible(R,true);
            }
            const float U=FMath::Frac(Step);
            FVector Tip=FMath::Lerp(Moves[J].From,Moves[J].To,FMath::Min(1.f,U/.744f));
            if (U>.744f && J+1<Moves.Num())
            {
                const float Next=(U-.744f)/.256f;
                Tip=FMath::Lerp(Tip,Moves[J+1].From,Next)+Z*.19*FMath::Sin(Next*UE_PI);
            }
            if (T>=.784f)
            {
                const float Next=FMath::SmoothStep(.784f,1.f,T);
                const FVector Target=R==LastRow?FVector(6.5,-11.,3.5):Strokes[R+1][0].From;
                Tip=FMath::Lerp(Moves.Last().To,Target,Next)+Z*2.4*FMath::Sin(Next*UE_PI);
            }
            return Page+Tip;
        }
    };
}

struct FAnzuHomeKit
{
    AnzuHome::FProp Pen,Ink,Pan,Turner,Cake,Finish,Stack,Bottle,Drizzle;
    TUniquePtr<AnzuHome::FNotebook> Notebook;
    bool bPlated=false;
    bool bSuspended=false;
};

void FAnzuRest::PrepareHome()
{
    using namespace AnzuHome;
    if (!Home.IsValid()) Home=MakeShared<FAnzuHomeKit>();
    FAnzuHomeKit& Kit=*Home;
    Kit.bSuspended=false;
    AAnzuDistrict* Host=Map.Get();
    FForm Form;
    if (Action==TEXT("study"))
    {
        if (!Kit.Pen.IsValid())
        {
            Kit.Pen=NewProp(Host);
            Kit.Ink=NewProp(Host);
            auto* Black=Enamel(Host,{.016f,.023f,.034f},.24f);
            auto* Gold=Enamel(Host,{.84f,.47f,.127f},.291f,118);
            auto* Blue=Enamel(Host,{.017f,.042f,.107f},.511f);
            Form.Turn(Black,FVector::ZeroVector,Z,{{.01,0},{.042,.15},{.085,.6},{.314,1.19},{.392,1.38},{.416,11.73},{.387,13.49},{.201,13.7},{0.,13.71}},20);
            Form.Turn(Gold,FVector::ZeroVector,Z,{{.04,.066},{.162,.616},{.317,1.207},{.397,1.289},{.397,1.488}},16);
            for (double Height:{4.7,9.16,9.47,13.11})
                Form.Turn(Gold,FVector::ZeroVector,Z,{{.421,Height},{.427,Height+.14}},20);
            Form.Rod(Gold,{0,.352,13.22},{0,.58,13.1},.074);
            Form.Rod(Gold,{0,.58,13.1},{0,.469,10.1},.078);
            Form.Build(Kit.Pen.Get());
            Kit.Notebook=MakeUnique<FNotebook>();
            Kit.Notebook->Draw(Kit.Ink.Get(),Blue);
        }
        Kit.Notebook->Reset(Kit.Ink.Get());
        PlaceProp(Kit.Ink,Page);
        return;
    }

    Kit.bPlated=false;
    if (Kit.Pan.IsValid())
    {
        Kit.Stack->SetVisibility(false);
        Kit.Finish->SetVisibility(false);
        Kit.Cake->SetVisibility(false);
    }
    else
    {
        Kit.Pan=NewProp(Host);
        Kit.Turner=NewProp(Host);
        Kit.Cake=NewProp(Host);
        Kit.Finish=NewProp(Host);
        Kit.Stack=NewProp(Host);
        Kit.Bottle=NewProp(Host);
        Kit.Drizzle=NewProp(Host);
        auto* Steel=Host->MaterialAt(118);
        auto* Black=Enamel(Host,{.018f,.022f,.026f},.388f);
        auto* Copper=Enamel(Host,{.61f,.182f,.084f},.251f,118);
        auto* Wood=Host->MaterialAt(109);
        auto* Honey=Enamel(Host,{.904f,.445f,.106f},.65f);
        auto* Toast=Enamel(Host,{.488f,.147f,.049f},.561f);
        auto* Milk=Enamel(Host,{1.f,.886f,.714f},.324f);
        auto* Pink=Enamel(Host,{.963f,.254f,.337f},.48f);
        Form.Turn(Copper,FVector::ZeroVector,Z,{{.01,0},{11.5,0},{13.1,.163},{14.03,.65},
                     {14.62,1.39},{15.77,3.59},{15.93,3.85}},52);
        Form.Turn(Steel,FVector::ZeroVector,Z,{{15.75,3.56},{16.,3.77},{16.,3.98},{15.75,4.08},{15.41,3.82}},52);
        Form.Turn(Black,FVector::ZeroVector,Z,{{15.54,3.94},{14.22,1.873},{13.62,1.37},
                    {12.68,1.145},{12.,1.125},{.01,1.125}},52);
        Form.Slat(Steel,{14.63,0,2.82},{23.,0,5.41},2.16,1.42,.461);
        Form.Turn(Wood,{20.9,0,4.933},{1,0,.168},{{.01,.0},{1.634,.1},{1.68,1.1},
                   {1.31,6.47},{1.626,18.37},{1.511,19.48},{.372,20.246},{.01,20.26}},24);
        for (double S:{-1.,1.})
            Form.Rod(Steel,{14.493,1.23*S,2.844},{15.21,1.23*S,2.844},.35,16);
        Form.Turn(Steel,{21,0,4.98},{1,0,.168},{{1.73,.1},{1.73,2.03}},24);
        Form.Build(Kit.Pan.Get());

        // Slotted blade with a shallow crank in the shank to clear the rim.
        Form.Slat(Steel,{-6.,0,0},{-4.93,0,.06},3.27,4.27,.083);
        for (int32 J=-2;J<=2;++J)
            Form.Slat(Steel,{-4.95,J*1.88,.061},{5.26,J*1.78,.227},.592,.614,.095);
        Form.Slat(Steel,{5.19,0,.225},{7.65,0,.433},4.15,2.27,.131);
        Form.Slat(Steel,{7.61,0,.415},{13.44,0,3.64},2.25,.891,.176);
        Form.Rod(Steel,{12.88,0,3.41},{27.77,0,10.92},.612,12);
        Form.Turn(Black,{24.422,0,9.128},{1,0,.458},{{.52,0},{1.238,.78},{1.13,6.14},
                    {1.41,14.7},{1.215,16.12},{.01,16.58}},20);
        Form.Turn(Copper,{24.422,0,9.128},{1,0,.458},{{1.258,.697},{1.257,1.96}},20);
        Form.Build(Kit.Turner.Get());

        FRandomStream Grain(9523);
        auto Bake=[&](FVector P)
        {
            Form.Turn(Honey,P,Z,{{.004,-.291},{9.67,-.304},{10.69,-.235},{11.34,-.109},
                      {11.56,.116},{11.26,.234},{10.41,.287},{8.12,.343},{.003,.368}},48,.177);
            Form.Turn(Toast,P,Z,{{10.96,-.203},{11.42,-.107},{11.599,.099},{11.4,.20}},48,.18);
            for (int32 K=0;K<82;++K)
            {
                const double R=FMath::Sqrt(Grain.FRand())*10.549;
                const double A=Grain.FRand()*UE_TWO_PI;
                const double Radius=.044+.218*FMath::Square(Grain.FRand());
                const FVector Spot=P+X*(R*FMath::Cos(A))+Y*(R*FMath::Sin(A));
                Form.Turn(Toast,Spot,Z,{{Radius,.272},{Radius,.379},{.009,.382}},6,.1);
            }
        };
        auto Icing=[&](FVector P)
        {
            for (int32 I=-3;I<=3;++I)
            {
                const double V=I*2.947;
                const double Span=FMath::Sqrt(104.-V*V);
                for (int32 K:{-1,1})
                {
                    const FVector U=(X+K*Y)*.707106781;
                    const FVector B=(Y-K*X)*.707106781;
                    const FVector H=P+V*B+Z*(K==1?.631:.501);
                    Form.Rod(Milk,H-Span*U,H+Span*U,.153,7);
                }
            }
            for (int32 K=0;K<5;++K)
            {
                const FVector Out=X*FMath::Sin(K*UE_TWO_PI/5.)+Y*FMath::Cos(K*UE_TWO_PI/5.);
                Form.Turn(Pink,P+Z*1.1,Out+Z*.102,{{.06,.0},{.625,.773},{.646,1.167},{.14,1.702}},12);
            }
            Form.Turn(Milk,P,Z,{{1.01,.52},{.928,.881},{.702,1.38},{.432,1.786},{0.,1.991}},12);
        };
        Bake(FVector::ZeroVector);
        Form.Build(Kit.Cake.Get());
        for (double Side:{1.,-1.})
        {
            const FVector Base(6.43*Side,-2.73,Side>0.?1.21:2.117);
            Bake(Base);
            Icing(Base);
        }
        Form.Build(Kit.Stack.Get());
        Icing(FVector::ZeroVector);
        Form.Build(Kit.Finish.Get());

        // A fine piping nozzle, brass collar and fluted pastry bag.
        Form.Turn(Steel,FVector::ZeroVector,Z,{{.088,0},{.176,.06},{.889,3.758},{.995,4.491}},16);
        Form.Turn(Milk,FVector::ZeroVector,Z,{{.97,4.29},{1.37,5.56},{2.431,11.21},{2.534,14.38},
                     {.85,16.55},{.54,17.69},{2.104,21.4},{.1,21.4}},14,.396);
        Form.Turn(Pink,FVector::ZeroVector,Z,{{.88,16.68},{.93,17.68}},16);
        Form.Build(Kit.Bottle.Get());
        Form.Rod(Milk,FVector::ZeroVector,Z,.129,8);
        Form.Build(Kit.Drizzle.Get());
    }
    PlaceProp(Kit.Pan,Burner,FQuat(Z,.394));
    PlaceProp(Kit.Stack,Plate);
}

void FAnzuRest::ShowHome(bool bVisible)
{
    if (!Home.IsValid()) return;
    Home->bSuspended=!bVisible;
    if (!bVisible)
    {
        for (auto P:{Home->Pan,Home->Turner,Home->Cake,Home->Stack,Home->Finish,Home->Ink,
                     Home->Pen,Home->Bottle,Home->Drizzle})
            if (P.IsValid()) P->SetVisibility(false);
    }
    else
    {
        if (Home->Ink.IsValid()) Home->Ink->SetVisibility(true);
        if (Home->bPlated) for (auto P:{Home->Cake,Home->Stack,Home->Finish}) P->SetVisibility(true);
    }
}

void FAnzuRest::EndHome()
{
    if (!Home.IsValid()) return;
    if (Action==TEXT("study"))
    {
        if (Home->Pen.IsValid()) Home->Pen->SetVisibility(false);
        if (Home->Ink.IsValid()) Home->Ink->SetVisibility(true);
    }
    else
    {
        // A completed serving stays on the tray. Never leave a loose utensil
        // hovering after a map transfer or a switch to the other resident.
        for (auto P:{Home->Pan,Home->Turner,Home->Bottle,Home->Drizzle})
            if (P.IsValid()) P->SetVisibility(false);
        for (auto P:{Home->Finish,Home->Cake,Home->Stack})
            if (P.IsValid()) P->SetVisibility(Home->bPlated);
    }
}

void FAnzuRest::HomePose(FAnzuRig& Rig)
{
    using namespace AnzuHome;
    if (!Home.IsValid() || Home->bSuspended) return;
    auto& Kit=*Home;
    auto& J=Rig.Joints;
    const bool bStudy=Action==TEXT("study");
    const float T=HomeAge;
    const float Return=FMath::SmoothStep(Duration-(bStudy?.086f:.277f),Duration,Phase);
    const float W=Return*FMath::SmoothStep(0.f,.755f,T);
    auto Ease=[T](float A,float B){return FMath::SmoothStep(A,B,T);};
    const FVector3f Down=FVector3f::DownVector;
    auto Hand=[&](int32 Arm,FVector3f Goal,FVector3f Along,FVector3f Palm,float Curl,float Weight)
    {
        const float Side=Arm==212?1.f:-1.f;
        if (Weight<.001f) return;
        const FVector3f Shoulder=J[Arm].Position-J[Arm-1].Position;
        const float More=FMath::SmoothStep(35.f,45.f,(Goal-J[Arm].Position).Size());
        Rig.Aim(Arm-1,Arm,Shoulder+FVector3f(-4.7f,0,-1.36f)*More,Weight);
        Rig.Reach(Arm,Arm+2,Arm+4,Goal,FVector3f(.56f,.714f*Side,-.78f),Weight);
        const int32 Wrist=Arm+4;
        const FQuat4f Before=J[Wrist].Rotation;
        Rig.RelaxHand(Arm,Along,Palm,Curl);
        if (Weight<.999f)
        {
            const FQuat4f Target=J[Wrist].Rotation;
            Rig.Rotate(Wrist,FQuat4f::Slerp(Before,Target,Weight)*Target.Inverse());
        }
    };
    if (bStudy)
    {
        const float Lift=1.f-FMath::SmoothStep(.02f,.854f,T);
        const float Breath=FMath::Sin(T*2.07f);
        const float Scan=FMath::Sin(T*UE_TWO_PI/LineTime);
        const float Read=Ease((LastRow+1)*LineTime+.76f,(LastRow+1)*LineTime+1.38f);
        Rig.Bend(125,(-18.7f+.92f*Breath+Read*6.f)*W,3.74f*W);
        Rig.Bend(126,-6.2f*W,2.f*W);
        Rig.Bend(127,(-19.84f+1.06f*Breath)*W,(5.2f-5.f*Scan-9.7f*Read)*W);

        // Brace the free edge of the page and keep both wrists clear of the lip.
        const auto Left=Rig.BodyPoint(At(-.369,5.174,2.917));
        Hand(212,Left+FVector3f(1,2,6.4f*Lift),{-.96f,-.18f,-.207f},Down,.049f,W);
        const FVector Tip=Kit.Notebook->Trace(Kit.Ink.Get(),T)+Z*(6.6*Lift+6.*(1.-Return));
        const FVector Stem=FVector(.505+.062*Scan,-.467+.032*Breath,.778).GetSafeNormal();
        const FVector3f Grip=Rig.BodyPoint(Tip+Stem*3.75);
        const FVector3f Axis(-.782f,.54f,-.217f);
        const FVector3f Palm(-.12f,.44f,-.887f);
        const FVector3f Goal=Grip-Axis*7.61f+FVector3f(0,-.8f,.62f);
        Hand(233,Goal,Axis,Palm,.71f,W);
        const FVector3f Correction=J[237].Position-Goal;
        const FVector3f Center=Grip+Correction;
        for (int32 Finger:{238,241,244})
        {
            const FVector3f Offset=Finger==238?FVector3f(-.91f,.51f,.26f):
                Finger==241?FVector3f(.26f,-.643f,.54f):FVector3f(.4f,-.21f,-.992f);
            const FVector3f Aim=Center+Offset;
            Rig.Aim(Finger,Finger+1,Aim-J[Finger].Position+FVector3f(0,.1f,.83f),W);
            Rig.Aim(Finger+1,Finger+2,Aim-J[Finger+1].Position,W);
        }
        const float Visible=Return*Ease(.398f,.705f);
        PlaceProp(Kit.Pen,Tip+Figure->GetComponentTransform().TransformVector(FVector(Correction)),
                  FRotationMatrix::MakeFromZ(Stem).ToQuat(),FVector(Visible));
        return;
    }

    // Step to the serving slab, then step back. Each foot plants in world
    // space for half the transfer, while the root travels the same 29 cm.
    const float Travel=Ease(6.8f,7.98f)*(1.f-Ease(10.61f,11.62f));
    const float Walk=FMath::Square(FMath::Sin(UE_PI*FMath::Clamp(Phase/Duration,0.f,1.f)));
    const float WalkBeat=Phase*11.98f;
    const float Lift=FMath::Sin(UE_PI*Travel);
    const FVector3f Mid=(J[5].Position+J[9].Position)*.5f;
    const FVector3f Desired(-3.f,1.72f*Lift,(bBare?80.23f:83.55f)-1.57f*Lift-.72f*Walk);
    for (auto& Joint:J) Joint.Position+=Desired-Mid;
    for (int32 Leg:{5,9})
    {
        const float Side=Leg==5?1.f:-1.f;
        const float Step=Leg==5?Ease(7.28f,7.98f)*(1.f-Ease(10.61f,11.18f)):
                                 Ease(6.8f,7.477f)*(1.f-Ease(11.038f,11.62f));
        FVector3f Foot(-4.f+Side*3.92f+8.f*Walk*Side*FMath::Sin(WalkBeat),
                       11.53f*Side+29.f*(Travel-Step)*Return,
                       (bBare?10.56f:13.97f)+3.23f*FMath::Sin(UE_PI*Step)*Return+
                       4.34f*Walk*FMath::Max(0.f,Side*FMath::Cos(WalkBeat)));
        Rig.Reach(Leg,Leg+1,Leg+2,Foot,{-1,.183f*Side,.059f},1.f);
        Rig.Rotate(Leg+2,FQuat4f(FVector3f::UpVector,-.127f*Side)*J[Leg+2].Rotation.Inverse());
    }

    const float Circle=Ease(.773f,1.393f)*(1.f-Ease(2.82f,3.43f));
    const float Toss=Ease(3.16f,3.765f)*(1.f-Ease(3.864f,4.45f));
    const float Catch=Ease(3.82f,4.07f)*(1.f-Ease(4.07f,4.64f));
    const float Slide=Ease(5.47f,6.35f)*(1.f-Ease(8.34f,8.92f));
    const float Carry=Ease(6.72f,8.15f);
    const float LiftBlade=Ease(6.28f,6.83f)*(1.f-Ease(7.914f,8.385f));
    const float Piping=Ease(8.624f,9.055f)*(1.f-Ease(10.39f,10.775f));
    const float Finish=Ease(10.55f,11.25f);
    const float Roll=Circle*FMath::Sin(T*5.79f);
    const float Rock=Circle*FMath::Cos(T*5.79f);
    Rig.Bend(125,W*(-12.72f-3.12f*Slide-10.62f*Piping+8.11f*Finish),W*(2.37f+9.323f*Travel));
    Rig.Bend(126,W*(-5.69f+4.73f*Toss+3.62f*Finish),W*(4.173f*Travel-1.72f*Roll));
    Rig.Bend(127,W*(-10.18f+13.4f*Toss-8.f*Catch+4.f*Finish),W*(13.68f*Travel-4.76f*Roll));
    const FQuat Q=FQuat(Z,.394+.066*Roll)*FQuat(Y,.081*Rock-.254*Toss+.126*Catch)*
                  FQuat(X,.089*Roll+.109*Slide*(1.f-Carry));
    const FVector PanBase=Burner+Z*(2.214*Circle+9.332*Toss+2.1*Catch+2.733*Slide*(1.-Carry))+
        X*(2.43*Rock-2.31*Toss+2.83*Catch)+Y*(2.88*Roll);
    PlaceProp(Kit.Pan,PanBase,Q);
    PlaceProp(Kit.Stack,Plate);

    const FVector3f LeftHandle=Rig.BodyPoint(PanBase+Q.RotateVector({34.91,0,7.44}));
    const FVector3f LeftAxis(-.992f,-.117f,-.051f);
    Hand(212,LeftHandle-LeftAxis*4.45f+FVector3f(0,.22f,2.377f),LeftAxis,Down,
        1.368f,W*(1.f-Ease(6.453f,7.32f)));
    // Toss by the pan, then catch on the copper pan and slip the blade
    // under the near edge. Flight uses gravity in centimetres per second.
    const float Flight=FMath::Clamp((T-3.74f)/.515f,0.f,1.f);
    const float Arc=Flight*(1.f-Flight);
    const float Warm=Ease(.714f,1.923f);
    const FVector Center=PanBase+Q.RotateVector({0,0,1.496})+Z*(.5*981.*.515*.515*Arc);
    const FVector Dish=Plate+FVector(.42,3.,4.248);
    const FVector CakePos=FMath::Lerp(Center,Dish,Carry)+Z*(1.348*Slide*(1.-Carry)+13.5*LiftBlade);
    const FQuat CakeQ=FQuat::Slerp(Q,FQuat::Identity,Carry)*FQuat(Y,UE_PI*Flight);
    PlaceProp(Kit.Cake,CakePos,CakeQ,FVector(Warm,Warm,.53+.47*Warm));
    const float Stir=Ease(.55f,1.56f)*(1.f-Ease(2.83f,3.35f));
    const float Avoid=Ease(2.953f,3.478f)*(1.f-Ease(4.57f,5.21f));
    const float Withdraw=Ease(8.24f,8.769f);
    const FVector Work=PanBase+FVector(12.+Roll*2.-6.32*Stir+11.73*Avoid,
                                      -11.-20.33*Avoid-Rock*4.+3.7*Stir,
                                      10.67+2.23*Avoid-5.31*Stir);
    const FVector Under=FMath::Lerp(PanBase+Z*2.191,Dish-Z*.64,Carry)+
        Z*(.358+13.5*LiftBlade)+X*(1.82+20.*Withdraw)+Y*(-.41-2.26*Withdraw);
    const FVector Blade=FMath::Lerp(Work,Under,Ease(5.47f,6.3f));
    const double Yaw=-.453-.097*Stir*FMath::Cos(T*5.7)+.55*Avoid+.295*Carry;
    const FQuat Turn=FQuat(Z,Yaw)*FQuat(Y,.225*Stir-.196*Avoid-.132*Slide);
    auto Hold=[&](FVector CenterPoint,FVector3f Direction,FVector3f Palm,float Amount)
    {
        const FVector3f Offset=Direction*5.58f+Palm*2.06f;
        const FVector3f Wrist=Rig.BodyPoint(CenterPoint)-Offset;
        Hand(233,Wrist,Direction,Palm,1.26f,Amount);
        return Figure->GetComponentTransform().TransformVector(FVector(J[237].Position-Wrist));
    };
    const float Spatula=W*(1.f-Ease(8.534f,8.859f));
    const FVector Follow=Hold(Blade+Turn.RotateVector({33.615,0,13.287}),
                        FVector3f(Turn.RotateVector({-.958,.04,-.28})),Down,Spatula);
    const float Show=Return*Ease(.355f,.699f)*(1.f-Ease(8.54f,8.814f));
    PlaceProp(Kit.Turner,Blade+Follow,Turn,FVector(Show));
    const float Glaze=Ease(9.036f,10.396f);
    const double Radius=7.63*(1.-Glaze);
    const FVector Tip=Dish+X*(2.3+Radius*.766*FMath::Cos(Glaze*UE_TWO_PI*2.))+
        Y*(Radius*FMath::Sin(Glaze*UE_TWO_PI*2.))+Z*(4.57+2.155*Glaze);
    const FVector ConeAxis=FVector(.867,-.115,.566).GetSafeNormal();
    const FVector3f Palm(-.18f,.948f,-.26f);
    const FVector Shift=Hold(Tip+ConeAxis*14.711,{-.91f,.351f,-.27f},Palm,W*Piping);
    const double Size=Ease(8.76f,9.09f)*(1.f-Ease(10.429f,10.724f))*Return;
    PlaceProp(Kit.Bottle,Tip+Shift,FRotationMatrix::MakeFromZ(ConeAxis).ToQuat(),FVector(Size));
    const FVector Drip=Tip+Shift-Z*(Tip.Z+Shift.Z-Dish.Z-1.028);
    PlaceProp(Kit.Drizzle,Drip,FQuat::Identity,FVector(1.,1.,
        (T>9.02f && T<10.407f && W>.997f)?FMath::Max(.0,Tip.Z+Shift.Z-Drip.Z):0.));
    PlaceProp(Kit.Finish,Dish+Z*.016,FQuat::Identity,FVector(Glaze,Glaze,Glaze));
    if (T>=10.397f) Kit.bPlated=true;
}
