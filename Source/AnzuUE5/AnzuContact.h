#pragma once
#include "CoreMinimal.h"

namespace AnzuContact
{
    template<int32 Rows=20,int32 Cols=16>
    struct TContour
    {
        float Radius[Rows][Cols]{};
        FVector3f Origin,Along,Front,Side;
        float Length=0.f,Limit=0.f;

        void Place(FVector3f A,FVector3f B,FVector3f Facing,float Bound)
        {
            Origin=A;
            Along=B-A;
            Length=FMath::Max(.01f,Along.Size());
            Along/=Length;
            Side=FVector3f::CrossProduct(Along,Facing).GetSafeNormal();
            if (Side.IsNearlyZero())
            {
                FVector3f Axis;
                Along.FindBestAxisVectors(Side,Axis);
            }
            Front=FVector3f::CrossProduct(Side,Along).GetSafeNormal();
            Limit=Bound;
        }

        float Sector(FVector3f Offset) const
        {
            return FMath::Atan2(Offset.Dot(Side),Offset.Dot(Front))*(Cols/UE_TWO_PI)+Cols;
        }

        void Include(FVector3f P)
        {
            const FVector3f V=P-Origin;
            const float D=V.Dot(Along);
            if (D<-.65f || D>Length+.65f)
            {
                return;
            }
            const FVector3f Offset=V-Along*D;
            const float R=Offset.Size();
            if (R>Limit)
            {
                return;
            }
            const int32 X=FMath::RoundToInt(Sector(Offset))%Cols;
            const int32 Y=FMath::Clamp(FMath::RoundToInt(D*(Rows-1)/Length),0,Rows-1);
            Radius[Y][X]=FMath::Max(Radius[Y][X],R);
        }

        void Complete()
        {
            for (int32 Y=0;Y<Rows;++Y)
            {
                float* Line=Radius[Y];
                for (int32 I=0;I<2*Cols;++I)
                {
                    const int32 X=I%Cols;
                    Line[X]=FMath::Max(Line[X],Line[(X+Cols-1)%Cols]*.85f);
                }
                for (int32 I=2*Cols-1;I>=0;--I)
                {
                    const int32 X=I%Cols;
                    Line[X]=FMath::Max(Line[X],Line[(X+1)%Cols]*.85f);
                }
            }
            const float Slope=Length/(Rows-1)*(Cols>16?.79f:.41f);
            for (int32 X=0;X<Cols;++X)
            {
                for (int32 Y=1;Y<Rows;++Y)
                {
                    Radius[Y][X]=FMath::Max(Radius[Y][X],Radius[Y-1][X]-Slope);
                }
                for (int32 Y=Rows-2;Y>=0;--Y)
                {
                    Radius[Y][X]=FMath::Max(Radius[Y][X],Radius[Y+1][X]-Slope);
                }
            }
        }

        void Separate(FVector3f& P,FVector3f& N,float Gap,bool bCap) const
        {
            const FVector3f V=P-Origin;
            const float D=V.Dot(Along);
            const float S=FMath::Clamp(D,0.f,Length);
            if (!bCap && (S!=D))
            {
                return;
            }
            const FVector3f Offset=V-Along*S;
            const float R2=Offset.SizeSquared();
            if (R2>FMath::Square(Limit+Gap) || R2<.00001f)
            {
                return;
            }
            const float U=Sector(Offset);
            const float T=S*(Rows-1)/Length;
            const int32 A=int32(U)%Cols,B=(A+1)%Cols;
            const int32 Y=FMath::Min(int32(T),Rows-2);
            const float Lo=FMath::Lerp(Radius[Y][A],Radius[Y][B],FMath::Frac(U));
            const float Hi=FMath::Lerp(Radius[Y+1][A],Radius[Y+1][B],FMath::Frac(U));
            const float Size=FMath::Lerp(Lo,Hi,T-Y)+Gap;
            if (R2>=Size*Size)
            {
                return;
            }
            const float R=FMath::Sqrt(R2);
            const FVector3f Out=Offset/R;
            P+=Out*(Size-R);
            const float Weight=FMath::Min(.54f,(Size-R)*.43f);
            N=FMath::Lerp(N,Out*(N.Dot(Out)<0.f?-1.f:1.f),Weight);
        }
    };



    struct FBody
    {
        TContour<> Thigh[2],Calf[2],Upper[2],Lower[2],Trunk;
        TContour<38,40> Blouse;
        TContour<30,40> Pelvis;
        bool bOffice=false;

        void Add(int32 Tag,int32 Joint,FVector3f Rest,FVector3f P)
        {
            const int32 I=Rest.Y>0.f?0:1;
            if ((Tag==1 || Tag==25 || Tag==12) && Rest.Z>=69.f && Rest.Z<96.f && FMath::Abs(Rest.Y)<17.f)
            {
                Pelvis.Include(P);
            }
            if (Tag==1)
            {
                if ((Joint>=212 && Joint<=216) || (Joint>=233 && Joint<=237))
                {
                    Upper[I].Include(P);
                    Lower[I].Include(P);
                }
                if (FMath::Abs(Rest.Y)<17.f)
                {
                    if (Rest.Z>79.f && Rest.Z<127.f)
                    {
                        const bool bLimb=(Joint>=212 && Joint<=216) || (Joint>=233 && Joint<=237);
                        if (!bOffice)
                        {
                            if (!bLimb && Rest.Z<112.f) Trunk.Include(P);
                            if (!bLimb && Rest.Z>94.f && FMath::Abs(Rest.Y)<12.25f) Blouse.Include(P);
                        }
                        else if (!bLimb && (Rest.Z<111.f || FMath::Abs(Rest.Y)<11.9f)) Blouse.Include(P);
                    }
                    if (Rest.Z>45.f && Rest.Z<88.f) { Thigh[I].Include(P); }
                    if (Rest.Z>=25.f && Rest.Z<=53.f) { Calf[I].Include(P); }
                }
            }
            else if (Rest.Z>=25.f)
            {
                if (Rest.Z>=45.f)
                {
                    Thigh[I].Include(P);
                }
                if (Rest.Z<=53.f)
                {
                    Calf[I].Include(P);
                }
            }
        }

        void Complete()
        {
            for (int32 I=0;I<2;++I)
            {
                Thigh[I].Complete();
                Calf[I].Complete();
                Upper[I].Complete();
                Lower[I].Complete();
            }
            Pelvis.Complete();
            Blouse.Complete();
            if (!bOffice) { Trunk.Complete(); }
        }

        void Fit(FVector3f Rest,bool Sleeve,bool Skirt,float Margin,FVector3f& P,FVector3f& N) const
        {
            if (Sleeve)
            {
                const int32 I=Rest.Y>0.f?0:1;
                Upper[I].Separate(P,N,Margin,true);
                Lower[I].Separate(P,N,Margin+.34f,true);
                const float Cuff=FMath::SmoothStep(32.f,37.f,FMath::Abs(Rest.Y));
                const auto ToWrist=P-(Lower[I].Origin+Lower[I].Along*Lower[I].Length);
                if (Cuff>0.f && ToWrist.SizeSquared()<11.9f)
                {
                    P+=ToWrist.GetSafeNormal()*FMath::Max(0.f,3.26f-ToWrist.Size())*Cuff;
                }
                return;
            }
            if (Rest.Z>77.f)
            {
                if (bOffice) Blouse.Separate(P,N,Margin,false);
                else
                {
                    const float ChestWeight=FMath::SmoothStep(99.f,107.f,Rest.Z);
                    FVector3f A=P,B=P,NA=N,NB=N;
                    if (ChestWeight<1.f) Trunk.Separate(A,NA,Margin,false);
                    if (ChestWeight>0.f) Blouse.Separate(B,NB,Margin,false);
                    P=FMath::Lerp(A,B,ChestWeight);
                    N=FMath::Lerp(NA,NB,ChestWeight).GetSafeNormal();
                }
            }
            if (Skirt && Rest.Z<(bOffice?88.f:95.f))
            {
                for (int32 I=0;I<2;++I)
                {
                    Thigh[I].Separate(P,N,Margin,true);
                    Calf[I].Separate(P,N,Margin,true);
                    if (Rest.Z>55.f)
                    {
                        Lower[I].Separate(P,N,.46f,true);
                    }
                }
            }
            if (Skirt && Rest.Z>71.f && Rest.Z<96.f)
            {
                const FVector3f Before=P;
                Pelvis.Separate(P,N,Margin+(bOffice?0.f:.17f),false);
                P=FMath::Lerp(Before,P,FMath::SmoothStep(71.f,78.f,Rest.Z));
            }
        }
    };
}
