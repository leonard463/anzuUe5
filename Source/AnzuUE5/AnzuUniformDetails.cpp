#include "AnzuRig.h"

void FAnzuRig::BindDetails(FPiece& Coat)
{
    auto& Fit=*Coat.Uniform;
    for (auto& Button:Fit.Buttons)
    {
        float Best=MAX_flt;
        Button.Face=FIntVector(INDEX_NONE);
        for (int32 I=0;I<Coat.Shape.IndexCount;I+=3)
        {
            const int32* T=Coat.Shape.Indices+I;
            if (Fit.Points[Fit.Row[T[0]]].Layer!=0) continue;
            const FVector A=Coat.P[T[0]],B=Coat.P[T[1]],C=Coat.P[T[2]];
            if (FVector::CrossProduct(B-A,C-A).SizeSquared()<.00001) continue;
            const FVector Center(Button.Center);
            const FVector Foot=FMath::ClosestPointOnTriangleToPoint(Center,A,B,C);
            const float Dist=(Foot-Center).SizeSquared();
            if (Dist>=Best) continue;
            Best=Dist;
            Button.Face=FIntVector(T[0],T[1],T[2]);
            Button.Barycentric=FVector3f(FMath::ComputeBaryCentric2D(Foot,A,B,C));
        }
    }
}

void FAnzuRig::DressFront(FPiece& Coat)
{
    const auto& Fit=*Coat.Uniform;
    const auto& Chest=Joints[126];
    auto Local=[&](FVector P)
    {
        return Chest.Rest+Chest.Rotation.UnrotateVector(FVector3f(P)-Chest.Position);
    };
    auto Posed=[&](FVector3f R)
    {
        return FVector(Chest.Position+Chest.Rotation.RotateVector(R-Chest.Rest));
    };
    auto Rest=[&](int32 I){ return FVector3f(Coat.Shape.Vertices[I].Position()); };
    TArray<FTransform3f,TInlineAllocator<6>> Pins;
    for (const auto& Button:Fit.Buttons)
    {
        const FIntVector T=Button.Face;
        if (T.X==INDEX_NONE) { Pins.Add(FTransform3f::Identity); continue; }
        const FVector3f A(Coat.P[T.X]),B(Coat.P[T.Y]),C(Coat.P[T.Z]);
        const auto W=Button.Barycentric;
        const FVector3f P=A*W.X+B*W.Y+C*W.Z;
        const FVector3f Before=FVector3f::CrossProduct(Rest(T.Y)-Rest(T.X),Rest(T.Z)-Rest(T.X)).GetSafeNormal();
        FVector3f After=FVector3f::CrossProduct(B-A,C-A).GetSafeNormal();
        if (Before.X>0.f) After=-After;
        const FQuat4f Q=FQuat4f::FindBetweenNormals(Before.X>0.f?-Before:Before,After);
        Pins.Emplace(Q,P+After*.155f);
    }

    constexpr int32 Rows=92;
    float Front[Rows],Lift[Rows]{};
    for (float& X:Front) X=0.f;
    auto Row=[](float Z){return FMath::Clamp(FMath::RoundToInt((Z-86.f)*2.f),0,Rows-1);};
    auto Add=[&](FVector3f P)
    {
        if (P.X>=-3.f || FMath::Abs(P.Y)>9.6f || P.Z<85.f || P.Z>132.f) return;
        const int32 K=Row(P.Z);
        Front[K]=FMath::Min(Front[K],P.X);
    };
    for (int32 I=0;I<Coat.Shape.IndexCount;I+=3)
    {
        const int32* Tri=Coat.Shape.Indices+I;
        const auto& Pt=Fit.Points[Fit.Row[Tri[0]]];
        if (Pt.Detail || Pt.Arm>.15f || Rest(Tri[0]).X>0.f) continue;
        const FVector3f A=Local(Coat.P[Tri[0]]),B=Local(Coat.P[Tri[1]]),C=Local(Coat.P[Tri[2]]);
        Add(A); Add(B); Add(C);
        Add(.5f*(A+B)); Add(.5f*(B+C)); Add(.5f*(A+C)); Add((A+B+C)/3.f);
    }
    for (int32 K=1;K<Rows;++K) Front[K]=FMath::Min(Front[K],Front[K-1]+.39f);
    for (int32 K=Rows-2;K>=0;--K) Front[K]=FMath::Min(Front[K],Front[K+1]+.39f);
    auto Cut=[&](int32 Id,int32 I)
    {
        const FVector3f R=Rest(I);
        const FVector3f Flutter=Local(Coat.P[I])-R;
        if (Id==1)
        {
            const float Z=123.45f+1.47f*(R.Z-123.8f);
            const float Fold=R.X+7.3f-.42f*(R.Z-123.8f);
            return FVector3f(-9.58f+.49f*(Z-123.45f)+.72f*Fold,R.Y*1.305f,Z);
        }
        if (Id==2)
        {
            return FVector3f(-10.29f+(R.X+7.21f)*1.05f,(R.Y-.07f)*1.23f,123.55f+1.21f*(R.Z-124.f));
        }
        const float Free=1.f-FMath::SmoothStep(106.f,123.65f,R.Z);
        const float Flare=1.f-FMath::SmoothStep(92.f,117.f,R.Z);
        const float Root=FMath::SmoothStep(112.f,124.f,R.Z);
        const float Y=R.Y*(1.07f+.11f*Flare);
        const float X=R.X-1.68f*Root+.67f*Flare;
        return FVector3f(X,Y,123.45f+.942f*(R.Z-124.f))+Flutter*Free;
    };
    float BowLift=0.f;
    for (const auto& Pt:Fit.Points)
    {
        if (Pt.Detail<=0 || Pt.Detail>=4) continue;
        const FVector3f P=Cut(Pt.Detail,Pt.Vertex);
        const int32 K=Row(P.Z);
        const float Pressure=P.X-Front[K]+.18f;
        if (Pt.Detail<=2) BowLift=FMath::Max(BowLift,Pressure);
        else Lift[K]=FMath::Max(Lift[K],Pressure);
    }
    BowLift=FMath::Min(BowLift,3.45f);
    for (int32 I=0;I<Rows;++I)
    {
        const float Root=FMath::SmoothStep(115.f,123.25f,86.f+I*.5f);
        Lift[I]=FMath::Max(Lift[I],BowLift*Root);
    }
    for (int32 I=1;I<Rows;++I) Lift[I]=FMath::Max(Lift[I],Lift[I-1]-.19f);
    for (int32 I=Rows-2;I>=0;--I) Lift[I]=FMath::Max(Lift[I],Lift[I+1]-.19f);
    auto Band=[&](float Z)
    {
        const float Address=FMath::Clamp((Z-86.f)*2.f,0.f,float(Rows-1));
        const int32 I=FMath::Min(int32(Address),Rows-2);
        return FMath::Lerp(Lift[I],Lift[I+1],Address-I);
    };
    for (int32 I=0;I<Fit.Row.Num();++I)
    {
        const int32 Id=Fit.Points[Fit.Row[I]].Detail;
        if (!Id) continue;
        const auto& V=Coat.Shape.Vertices[I];
        FVector3f N(V.Nz,V.Nx,V.Ny);
        if (Id>=4)
        {
            const int32 Index=Id-4;
            if (Fit.Buttons[Index].Face.X==INDEX_NONE) continue;
            Coat.P[I]=FVector(Pins[Index].TransformPosition(Rest(I)-Fit.Buttons[Index].Center));
            Coat.N[I]=FVector(Pins[Index].TransformVector(N));
            continue;
        }
        FVector3f P=Cut(Id,I);
        if (Id==3)
        {
            P.X-=Band(P.Z);
            N.Z+=N.X*(Band(P.Z+.5f)-Band(P.Z-.5f));
        }
        else
        {
            P.X-=BowLift;
            if (Id==1)
            {
                N.X/=.72f;
                N.Y/=1.305f;
                N.Z=(N.Z-.418f*N.X)/1.47f;
            }
        }
        Coat.P[I]=Posed(P);
        Coat.N[I]=FVector(Chest.Rotation.RotateVector(N.GetSafeNormal()));
    }
}

void FAnzuRig::PlaceAliceBow(FPiece& Bow)
{
    const auto& Chest=Joints[126];
    auto Local=[&](FVector P)
    {
        return Chest.Rest+Chest.Rotation.UnrotateVector(FVector3f(P)-Chest.Position);
    };
    constexpr int32 Rows=30;
    float Surface[Rows]{};
    auto Step=[](float Z){return FMath::Clamp(FMath::RoundToInt((Z-117.f)*2.f),0,Rows-1);};
    for (const auto& Part:Pieces)
    {
        if (Part.bAnriModel || Part.Outfit!=0 || (Part.Tag!=6 && Part.Tag!=8 && Part.Tag!=9)) continue;
        for (int32 I=0;I<Part.P.Num();++I)
        {
            const auto& V=Part.Shape.Vertices[Part.Original(I)];
            if (V.Y<1.155f || V.Z>-.035f || FMath::Abs(V.X)>.08f) continue;
            const FVector3f P=Local(Part.P[I]);
            if (P.Z<116.f || P.Z>132.f || FMath::Abs(P.Y)>7.35f) continue;
            const int32 K=Step(P.Z);
            Surface[K]=FMath::Min(Surface[K],P.X);
        }
    }
    for (int32 I=1;I<Rows;++I) Surface[I]=FMath::Min(Surface[I],Surface[I-1]+.54f);
    for (int32 I=Rows-2;I>=0;--I) Surface[I]=FMath::Min(Surface[I],Surface[I+1]+.54f);
    float Lift=0.f;
    for (const FVector& V:Bow.P)
    {
        const FVector3f P=Local(V);
        const float Address=FMath::Clamp((P.Z-117.f)*2.f,0.f,float(Rows-1));
        const int32 K=FMath::Min(int32(Address),Rows-2);
        const float Limit=FMath::Lerp(Surface[K],Surface[K+1],Address-K);
        Lift=FMath::Max(Lift,P.X-Limit+.115f);
    }
    const FVector Offset(Chest.Rotation.GetForwardVector()*FMath::Min(3.2f,Lift));
    for (FVector& V:Bow.P) V-=Offset;
}
