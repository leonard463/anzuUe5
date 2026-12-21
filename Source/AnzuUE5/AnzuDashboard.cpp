#include "AnzuDrive.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

namespace AnzuDashboard
{
    struct FDisplay
    {
        FVector Origin;
        TArray<FVector> Points;
        TArray<int32> Faces;

        void Stroke(FVector2D A,FVector2D B,double Width,double Lift=0.)
        {
            const FVector2D D=(B-A).GetSafeNormal();
            if (D.IsNearlyZero()) { return; }
            const FVector2D Edge(-D.Y*Width*.5,D.X*Width*.5);
            const int32 J=Points.Num();
            for (const auto Q:{A-Edge,B-Edge,B+Edge,A+Edge})
            {
                Points.Add(Origin+FVector(-Lift,Q.X,Q.Y));
            }
            Faces.Append({J,J+1,J+2,J,J+2,J+3});
        }

        void Digit(int32 N,double X,double Z,double H)
        {
            static const uint8 FacesForNumber[]={63,6,91,79,102,109,125,7,127,111,80};
            const double R=H*.27,V=H*.48;
            const FVector2D A(X-R,Z+V),B(X+R,Z+V),C(X+R,Z),D(X+R,Z-V),E(X-R,Z-V),F(X-R,Z);
            const FVector2D Lines[][2]={{A,B},{B,C},{C,D},{D,E},{E,F},{F,A},{F,C}};
            for (int32 K=0;K<7;++K)
            {
                if (FacesForNumber[N]&(1<<K)) { Stroke(Lines[K][0],Lines[K][1],H*.093); }
            }
        }

        void Section(UProceduralMeshComponent& Mesh,int32 Id)
        {
            if (Points.IsEmpty()) { Mesh.ClearMeshSection(Id); return; }
            TArray<FVector> Normals;
            Normals.Init(-FVector::ForwardVector,Points.Num());
            Mesh.CreateMeshSection(Id,Points,Faces,Normals,TArray<FVector2D>(),TArray<FColor>(),TArray<FProcMeshTangent>(),false);
        }

        void MapLine(FVector2D A,FVector2D B,double Width,double Lift)
        {
            const FVector2D D=B-A;
            double L=0.,R=1.;
            for (int32 J=0;J<=1;++J)
            {
                const double Lo=J==0?-11.1:-4.,Hi=J==0?11.1:6.;
                if (FMath::Abs(D[J])<.00001)
                {
                    if (A[J]<Lo || A[J]>Hi) { return; }
                    continue;
                }
                const double U=(Lo-A[J])/D[J],V=(Hi-A[J])/D[J];
                L=FMath::Max(L,FMath::Min(U,V));
                R=FMath::Min(R,FMath::Max(U,V));
                if (L>=R) { return; }
            }
            Stroke(A+D*L,A+D*R,Width,Lift);
        }
    };
}

void FAnzuDrive::Dashboard()
{
    using namespace AnzuDashboard;
    if (Age<NextRefresh && Instruments.IsValid()) { return; }
    auto& V=Car();
    const bool bFormula=V.Kind==EAnzuVehicle::Formula;
    auto* Panel=Instruments.Get();
    if (!Panel)
    {
        Panel=NewObject<UProceduralMeshComponent>(V.Frame->GetOwner());
        Panel->SetMobility(EComponentMobility::Movable);
        Panel->SetupAttachment(bFormula?static_cast<USceneComponent*>(V.Steering.Get()):V.Frame.Get());
        Panel->SetCastShadow(false);
        Panel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Panel->SetGenerateOverlapEvents(false);
        Panel->SetCanEverAffectNavigation(false);
        Panel->RegisterComponent();
        int32 Index=0;
        for (const TCHAR* Name:{TEXT("LEDIce"),TEXT("LEDRear"),TEXT("Daylight")})
        {
            const FString Key=FString(TEXT("MI_Bluff_"))+Name;
            Panel->SetMaterial(Index++,LoadObject<UMaterialInterface>(nullptr,*(TEXT("/Game/Anzu/Architecture/")+Key+TEXT(".")+Key)));
        }
        Instruments=Panel;
    }
    NextRefresh=Age+(View==EAnzuView::Cockpit?.066:.19);
    FDisplay Cyan,Red,White;
    const int32 Kph=FMath::RoundToInt32(FMath::Abs(Speed)*.036);
    const int32 Shift=Gear();
    if (bFormula)
    {
        Cyan.Origin=Red.Origin=White.Origin=V.Helm+FVector(-3.19,0.,0.);
        Cyan.Digit(Shift<0?10:Shift,-3.49,-.16,3.74);
        White.Digit(Kph/100,-.35,.15,2.14);
        White.Digit((Kph/10)%10,1.64,.15,2.14);
        White.Digit(Kph%10,3.63,.15,2.14);
        for (int32 I=0;I<18;++I)
        {
            const double Y=-4.94+.583*I;
            (I<Revs()*18.?(I<13?Cyan:Red):White).Stroke({Y,2.32},{Y,2.32+(I<Revs()*18.?.61:.12)},.39);
        }
        Red.Stroke({-1.65,-2.02},{4.91,-2.02},.145);
        for (int32 J=0;J<7;++J)
        {
            White.Stroke({-1.65+J*.945,-2.63},{-1.+J*.945,-2.63},.158);
        }
    }
    else
    {
        Cyan.Origin=Red.Origin=White.Origin=FVector(V.Helm.X+6.42,0.,V.Helm.Z+3.2);
        const auto Project=[&](FVector P)
        {
            P.Z=V.Pose.GetLocation().Z;
            const auto L=V.Pose.InverseTransformPositionNoScale(P);
            return FVector2D(L.Y*.00145,L.X*.00145-.8);
        };
        for (const auto& Lane:Lanes)
        {
            for (int32 J=1;J<Lane.Points.Num();++J)
            {
                White.MapLine(Project(Lane.Points[J-1]),Project(Lane.Points[J]),Lane.HalfWidth>300.?.24:.13,0.);
            }
        }
        if (bAuto)
        {
            for (int32 J=Waypoint+1;J<FMath::Min(Path.Num(),Waypoint+60);++J)
            {
                Cyan.MapLine(Project(Path[J-1]),Project(Path[J]),.34,.031);
            }
        }
        for (double S:{-1.,1.}) { Red.Stroke({S*.687,-1.33},{0.,.062},.36,.092); }
        const double Centre=V.Model==TEXT("GTB")?8.51:0.;
        Cyan.Origin=White.Origin=Red.Origin=V.Helm+FVector(5.37,Centre,2.35);
        White.Digit(Kph/100,-2.51,0.,2.38);
        White.Digit((Kph/10)%10,-.38,0.,2.38);
        White.Digit(Kph%10,1.75,0.,2.38);
        Cyan.Digit(Shift<0?10:Shift,4.05,-.22,1.45);
        Red.Origin=V.Helm+FVector(5.23,0.,2.3);
        for (int32 J=0;J<2;++J)
        {
            if (J && Centre>0.) { break; }
            const double T=J==0?Revs():FMath::Clamp(Kph/220.,0.,1.);
            const double Y=Centre>0.?0.:J?7.8:-7.8;
            const double A=UE_DOUBLE_PI*(1.17-T*1.34);
            Red.Stroke({Y,0.},{Y+3.67*FMath::Cos(A),3.67*FMath::Sin(A)},.29);
        }
    }
    Cyan.Section(*Panel,0);
    Red.Section(*Panel,1);
    White.Section(*Panel,2);
}
