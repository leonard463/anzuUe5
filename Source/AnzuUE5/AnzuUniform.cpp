#include "AnzuRig.h"

// Bind once in the authored pose. Weld UV splits for contact only so a change
// of texture chart or hard normal cannot pull a hole in the sailor collar.
void FAnzuRig::BindUniform(FPiece& Coat)
{
    const auto& Shape=Coat.Shape;
    auto& Fit=*Coat.Uniform;
    TMap<FIntVector,int32> Weld;
    auto Key=[](FVector3f V,float Scale)
    {
        return FIntVector(FMath::RoundToInt(V.X*Scale),FMath::RoundToInt(V.Y*Scale),FMath::RoundToInt(V.Z*Scale));
    };
    for (int32 I=0;I<Shape.Count;++I)
    {
        const FIntVector K=Key(FVector3f(Coat.P[I]),1000.f);
        int32& Index=Weld.FindOrAdd(K,INDEX_NONE);
        if (Index==INDEX_NONE)
        {
            Index=Fit.Points.AddDefaulted();
            Fit.Points[Index].Vertex=I;
        }
        Fit.Row.Add(Index);
    }
    for (int32 I=0;I<Shape.IndexCount;I+=3)
    {
        for (int32 E=0;E<3;++E)
        {
            const int32 A=Fit.Row[Shape.Indices[I+E]],B=Fit.Row[Shape.Indices[I+(E+1)%3]];
            if (A!=B)
            {
                Fit.Points[A].Adjacent.AddUnique(B);
                Fit.Points[B].Adjacent.AddUnique(A);
            }
        }
    }
    // The blouse, collar, woven stripes and bow are separate islands of one
    // section. Infer the stack from their spans, independently for both meshes.
    TArray<int32> Island;

    for (int32 I=0;I<Fit.Points.Num();++I)
    {
        if (Fit.Points[I].Layer>=0) continue;
        Island.Reset();
        Island.Add(I);
        Fit.Points[I].Layer=0;
        FBox3f Box(ForceInit);
        for (int32 Q=0;Q<Island.Num();++Q)
        {
            const auto& Pt=Fit.Points[Island[Q]];
            Box+=FVector3f(Coat.P[Pt.Vertex]);
            for (int32 Id:Pt.Adjacent)
            {
                if (Fit.Points[Id].Layer>=0) continue;
                Fit.Points[Id].Layer=0;
                Island.Add(Id);
            }
        }
        const bool bMain=Box.GetSize().Y>40.f;
        const bool bCollar=!bMain && Box.Max.Z>128.f && Box.Min.Z>107.f;
        const bool bButton=!bMain && Box.Max.X< -8.f && Box.GetSize().Y<1.6f && Box.GetSize().Z<1.6f;
        const bool bRibbon=!bMain && !bCollar && !bButton && Box.Max.X< -5.f && Box.Max.Z>121.f;
        const int32 Layer=bMain?0:(bRibbon || bButton)?2:1;
        int32 Detail=0;
        if (bButton)
        {
            Detail=4+Fit.Buttons.AddDefaulted();
            Fit.Buttons.Last().Center=Box.GetCenter();
        }
        else if (bRibbon) Detail=Box.Min.Z<115.f?3:Box.GetSize().Y>3.f?1:2;
        for (int32 Id:Island)
        {
            auto& Pt=Fit.Points[Id];
            Pt.Layer=Layer;
            FVector3f R(Coat.P[Pt.Vertex]);
            Pt.Detail=Detail;
            const float Y=FMath::Abs(R.Y),Sign=R.Y>=0.f?1.f:-1.f;
            const FVector3f Axis(0.f,Sign*.783f,-.622f);
            const FVector3f Delta=R-Joints[Sign>0?212:233].Rest;
            const FVector3f Sleeve=(Delta-Axis*Axis.Dot(Delta)).GetSafeNormal();
            const auto& Skin=Shape.Skin[Pt.Vertex];
            float Influence=0.f;
            for (int32 J=0;J<4;++J)
            {
                const int32 Bone=Skin.Joint[J];
                if ((Bone>=212 && Bone<=216) || (Bone>=233 && Bone<=237)) Influence+=Skin.Weight[J];
            }
            const float Arm=bCollar || R.Z<100.f?0.f:FMath::SmoothStep(.24f,.88f,Influence);
            FVector3f Out(R.X+1.42f,R.Y*.66f,FMath::Max(0.f,R.Z-123.9f)*.85f);
            if (bRibbon || (Box.GetSize().Y<2.f && Y<2.f)) Out=FVector3f(-1,0,0);
            if (bCollar) Out.Y*=.41f;
            Pt.Out=FMath::Lerp(Out.GetSafeNormal(),Sleeve,Arm).GetSafeNormal();
            Pt.Gap=bMain?(R.Z<101.f?.29f:Arm>.5f?.265f:.21f):bCollar?.235f:bRibbon?.205f:.105f;
            Pt.Arm=Arm;
            Pt.bCollar=bCollar;
            Pt.Side=FMath::SmoothStep(-5.f,5.f,R.Y);
            const float Upper=FMath::SmoothStep(103.f,112.f,R.Z)*(1.f-FMath::SmoothStep(126.f,130.f,R.Z));
            Pt.Back=Upper*FMath::SmoothStep(.8f,4.6f,R.X)*(1.f-FMath::SmoothStep(10.2f,14.2f,Y));
            Pt.Shoulder=bMain?Upper*FMath::SmoothStep(7.5f,11.7f,Y)*(1.f-FMath::SmoothStep(14.f,19.f,Y)):0.f;
        }
    }
    BindDetails(Coat);
    // The rear flap has relatively large triangles. Include their interiors
    // in the contact solve, especially along the moving shoulder blades.
    for (int32 I=0;I<Shape.IndexCount;I+=3)
    {
        const int32 A=Fit.Row[Shape.Indices[I]],B=Fit.Row[Shape.Indices[I+1]],C=Fit.Row[Shape.Indices[I+2]];
        const auto& Pt=Fit.Points[A];
        const auto& Q=Fit.Points[B];
        const auto& R=Fit.Points[C];
        const bool bShoulder=Pt.Shoulder+Q.Shoulder+R.Shoulder>.08f || Pt.Arm+Q.Arm+R.Arm>.25f;
        if (Pt.bCollar || (Pt.Layer==0 && (Pt.Back+Q.Back+R.Back>.20f || bShoulder)))
            Fit.BackFaces.Emplace(A,B,C);
    }
    // Contact samples are in rest-space neighbourhoods. Do not let a bent
    // forearm, a raised thigh or the opposite sleeve become the shirt lining.
    struct FSource { int32 Piece,Vertex,Layer; FVector3f Rest; float Arm; };
    TMultiMap<FIntVector,FSource> Grid;
    for (int32 K=0;K<Pieces.Num();++K)
    {
        const auto& Part=Pieces[K];
        if (Part.bAnriModel!=Coat.bAnriModel || Part.Outfit!=1 ||
            (Part.Tag!=21 && Part.Tag!=22 && Part.Tag!=23)) continue;
        TSet<FIntVector> Seen;
        for (int32 J=0;J<Part.Shape.Count;++J)
        {
            const FVector3f R(Part.P[J]);
            if (R.Z<84.f || FMath::Abs(R.Y)>30.f) continue;
            int32 Layer=-1;
            if (Part.Tag==22)
            {
                Layer=Fit.Points[Fit.Row[J]].Layer;
                if (Layer==2) continue;
            }
            const FIntVector Cell=Key(R,1000.f);
            if (Seen.Contains(Cell)) continue;
            Seen.Add(Cell);
            const auto& Skin=Part.Shape.Skin[J];
            float Influence=0.f;
            for (int32 L=0;L<4;++L)
            {
                const int32 Id=Skin.Joint[L];
                if ((Id>=212 && Id<=216) || (Id>=233 && Id<=237)) Influence+=Skin.Weight[L];
            }
            Grid.Add(Key(R,1.f/6.f),FSource{K,J,Layer,R,FMath::SmoothStep(.24f,.88f,Influence)});
        }
    }
    for (auto& Pt:Fit.Points)
    {
        if (Pt.Detail) continue;
        Pt.Begin=Fit.Links.Num();
        const FVector3f R(Coat.P[Pt.Vertex]);
        const FIntVector Cell=Key(R,1.f/6.f);
        for (int32 X=-1;X<=1;++X)
        for (int32 Y=-1;Y<=1;++Y)
        for (int32 Z=-1;Z<=1;++Z)
        {
            const FIntVector Neighbor=Cell+FIntVector(X,Y,Z);
            for (auto It=Grid.CreateConstKeyIterator(Neighbor);It;++It)
            {
                const auto& Src=It.Value();
                if (Src.Layer>=Pt.Layer) continue;
                if (FMath::Abs(Pt.Arm-Src.Arm)>(Pt.bCollar?.84f:.65f)) continue;
                const FVector3f Delta=R-Src.Rest;
                const float Depth=Delta.Dot(Pt.Out);
                const float Tangent=Delta.SizeSquared()-Depth*Depth;
                if (Depth< -1.15f || Depth>4.9f || Tangent>8.41f) continue;
                const bool bUpper=Src.Rest.Z>103.f;
                const float SideLimit=11.65f+2.35f*FMath::Max(Pt.Back,Pt.Shoulder);
                if (bUpper && Pt.Arm<.2f && FMath::Abs(Src.Rest.Y)>SideLimit) continue;
                if (bUpper && Pt.Arm>.8f && FMath::Abs(Src.Rest.Y)<8.8f) continue;
                Fit.Links.Add(FUniformLink{Src.Piece,Src.Vertex,FMath::Max(0.f,-Depth-.12f)});
            }
        }
        Pt.End=Fit.Links.Num();
    }
    BindSleeves(Coat);
}

void FAnzuRig::FitUniform(FPiece& Coat,float Dt)
{
    auto& Fit=*Coat.Uniform;
    const FQuat4f& Chest=Joints[126].Rotation;
    const FVector3f Rear=Chest.GetForwardVector();
    auto Raised=[&](int32 Arm)
    {
        const FVector3f Local=Chest.UnrotateVector((Joints[Arm+2].Position-Joints[Arm].Position).GetSafeNormal());
        return FMath::SmoothStep(-.95f,-.33f,Local.Z);
    };
    const float Left=Raised(212),Right=Raised(233);

    // Resolve inside out, after the animated undershirt and the pleats have
    // both been skinned. Only the outer garment receives a displacement.
    for (int32 Layer=0;Layer<2;++Layer)
    {
        for (auto& Pt:Fit.Points)
        {
            if (Pt.Layer!=Layer) continue;
            const auto& Skin=Coat.Shape.Skin[Pt.Vertex];
            FVector3f Out=FVector3f::ZeroVector;
            for (int32 K=0;K<4;++K)
            {
                if (Skin.Weight[K]>0.f)
                    Out+=Joints[Skin.Joint[K]].Rotation.RotateVector(Pt.Out)*Skin.Weight[K];
            }
            const float Raise=FMath::Lerp(Right,Left,Pt.Side);
            const float Ease=Raise*((Pt.bCollar?.23f:.14f)*Pt.Back+.17f*Pt.Shoulder);
            Pt.Normal=FMath::Lerp(Out.GetSafeNormal(),Rear,Pt.Back*(Pt.bCollar?.78f:.37f)).GetSafeNormal();
            const FVector3f P(Coat.P[Pt.Vertex]);
            float Lift=0.f;
            for (int32 K=Pt.Begin;K<Pt.End;++K)
            {
                const auto& Link=Fit.Links[K];
                const FVector3f Delta=FVector3f(Pieces[Link.Piece].P[Link.Vertex])-P;
                const float Depth=Delta.Dot(Pt.Normal);
                const float Tangent=FMath::Max(0.f,Delta.SizeSquared()-Depth*Depth);
                if (Tangent>8.41f) continue;
                const float Gap=Pt.Gap+Ease+Depth-FMath::Lerp(.228f,.145f,Raise)*Tangent-Link.Recess;
                Lift=FMath::Max(Lift,Gap*(1.f-FMath::SmoothStep(3.f,8.41f,Tangent)));
            }
            const float Limit=Layer==0?FMath::Lerp(2.25f,1.18f,Pt.Arm):2.55f;
            Pt.Lift=FMath::Min(Lift,Limit+Ease);
        }
        if (Layer<2)
        {
            for (const FIntVector& Face:Fit.BackFaces)
            {
                auto& A=Fit.Points[Face.X];
                if (A.Layer!=Layer) continue;
                auto& B=Fit.Points[Face.Y];
                auto& C=Fit.Points[Face.Z];
                const float Raise=FMath::Lerp(Right,Left,(A.Side+B.Side+C.Side)/3.f);
                const FVector3f Ray=(A.Normal+B.Normal+C.Normal).GetSafeNormal();
                const FVector3f P(Coat.P[A.Vertex]);
                const FVector3f E=FVector3f(Coat.P[B.Vertex])-P,F=FVector3f(Coat.P[C.Vertex])-P;
                const FVector3f U=FVector3f::CrossProduct(F,Ray),V=FVector3f::CrossProduct(Ray,E);
                const float Area=E.Dot(U);
                if (FMath::Abs(Area)<.015f || Area*Area<.04f*FVector3f::CrossProduct(E,F).SizeSquared()) continue;
                const float InvArea=1.f/Area;
                float Need=0.f;
                for (const auto* Corner:{&A,&B,&C})
                {
                    for (int32 K=Corner->Begin;K<Corner->End;++K)
                    {
                        const auto& Link=Fit.Links[K];
                        const FVector3f D=FVector3f(Pieces[Link.Piece].P[Link.Vertex])-P;
                        const float S=D.Dot(U)*InvArea,T=D.Dot(V)*InvArea;
                        if (S<-.025f || T<-.025f || S+T>1.025f) continue;
                        const float Depth=(D-E*S-F*T).Dot(Ray);
                        if (Depth>3.f) continue;
                        Need=FMath::Max(Need,Depth+.225f+.095f*Raise-.35f*Link.Recess);
                    }
                }
                if (Need>0.f)
                {
                    for (auto* Corner:{&A,&B,&C})
                    {
                        const float Amount=Need/FMath::Max(.62f,Corner->Normal.Dot(Ray));
                        const float Limit=Layer==0?FMath::Lerp(2.45f,1.35f,Corner->Arm):2.85f;
                        Corner->Lift=FMath::Max(Corner->Lift,FMath::Min(Limit,Amount));
                    }
                }
            }
        }
        // Spread contact pressure along the actual topology without relaxing
        // a constrained vertex back inside the layer beneath it.
        for (int32 Pass=0;Pass<3;++Pass)
        {
            for (auto& Pt:Fit.Points)
            {
                if (Pt.Layer!=Layer) continue;
                float Sum=0.f,Peak=0.f;
                for (int32 Other:Pt.Adjacent)
                {
                    const float V=Fit.Points[Other].Lift;
                    Sum+=V;
                    Peak=FMath::Max(Peak,V);
                }
                const float Spread=FMath::Lerp(.42f,.58f,FMath::Lerp(Right,Left,Pt.Side));
                Pt.Next=FMath::Max3(Pt.Lift,Peak*Spread,Sum/FMath::Max(1,Pt.Adjacent.Num()));
            }
            for (auto& Pt:Fit.Points) if (Pt.Layer==Layer) Pt.Lift=Pt.Next;
        }
        for (int32 Row=0;Row<Fit.Row.Num();++Row)
        {
            const auto& Pt=Fit.Points[Fit.Row[Row]];
            if (Pt.Layer!=Layer) continue;
            Coat.P[Row]+=FVector(Pt.Normal*Pt.Lift);
            const FVector N(Pt.Normal);
            Coat.N[Row]=FMath::Lerp(Coat.N[Row],N.Dot(Coat.N[Row])<0.?-N:N,
                FMath::Min(.30f,Pt.Lift*.19f)).GetSafeNormal();
        }
        if (Layer==0) { SolveSleeves(Coat,Dt); }
        SeatUniformPanels(Coat,Layer);
    }
    DressFront(Coat);
}

void FAnzuRig::SeatUniformPanels(FPiece& Coat,int32 Layer)
{
    auto& Fit=*Coat.Uniform;
    const auto& Chest=Joints[126];
    const FVector3f Rear=Chest.Rotation.GetForwardVector();
    auto Local=[&](FVector P)
    {
        return Chest.Rest+Chest.Rotation.UnrotateVector(FVector3f(P)-Chest.Position);
    };
    constexpr int32 Width=51,Height=61;
    float Depth[2][Height][Width]{};
    auto Include=[&](FVector3f P)
    {
        const float U=P.Y*1.65f+25.f,V=(P.Z-99.f)*1.8f;
        const float Offset=P.X+1.45f;
        const int32 X=FMath::RoundToInt(U),Y=FMath::RoundToInt(V);
        if (X<0 || X>=Width || Y<0 || Y>=Height || FMath::Abs(Offset)>14.f) return;
        auto& Field=Depth[Offset>=0.f?1:0];
        for (int32 J=FMath::Max(0,Y-2);J<=FMath::Min(Height-1,Y+2);++J)
        for (int32 I=FMath::Max(0,X-2);I<=FMath::Min(Width-1,X+2);++I)
        {
            const float Falloff=.117f*FMath::Square(U-I)+.088f*FMath::Square(V-J);
            Field[J][I]=FMath::Max(Field[J][I],FMath::Abs(Offset)-Falloff);
        }
    };
    for (const auto& Part:Pieces)
    {
        if (Part.Outfit!=1 || Part.bAnriModel!=Coat.bAnriModel) continue;
        if (Part.Tag!=21 && !(Layer==1 && &Part==&Coat)) continue;
        for (int32 I=0;I<Part.Shape.IndexCount;I+=3)
        {
            const auto* T=Part.Shape.Indices+I;
            const auto& R=Part.Shape.Vertices[T[0]];
            if (R.Y<.985f || R.Y>1.31f || FMath::Abs(R.X)>.152f) continue;
            if (Part.Tag==22 && Fit.Points[Fit.Row[T[0]]].Layer!=0) continue;
            const auto& Skin=Part.Shape.Skin[T[0]];
            float Arm=0.f;
            for (int32 K=0;K<4;++K)
            {
                const int32 Joint=Skin.Joint[K];
                if ((Joint>=212 && Joint<=216) || (Joint>=233 && Joint<=237)) Arm+=Skin.Weight[K];
            }
            if (Arm>.78f) continue;
            const FVector3f A=Local(Part.P[T[0]]),B=Local(Part.P[T[1]]),C=Local(Part.P[T[2]]);
            Include(A);
            Include((A+B)*.5f);
            Include((A+B+C)/3.f);
        }
    }
    for (auto& Pt:Fit.Points)
    {
        if (Pt.Layer!=Layer) continue;
        Pt.Lift=0.f;
        const auto& R=Coat.Shape.Vertices[Pt.Vertex];
        if ((Layer && !Pt.bCollar) || Pt.Arm>.85f || R.Y<1.01f || FMath::Abs(R.X)>.144f) continue;
        const FVector3f P=Local(Coat.P[Pt.Vertex]);
        const float U=P.Y*1.65f+25.f,V=(P.Z-99.f)*1.8f;
        if (U<0.f || U>=Width-1 || V<0.f || V>=Height-1) continue;
        const int32 X=int32(U),Y=int32(V);
        const float Sign=Pt.Normal.Dot(Rear)>0.f?1.f:-1.f;
        const float Face=FMath::SmoothStep(.18f,.57f,FMath::Abs(Pt.Normal.Dot(Rear)));
        const float Side=1.f-FMath::SmoothStep(.34f,.85f,Pt.Arm);
        const auto& Field=Depth[Sign>0.f?1:0];
        const float Lo=FMath::Lerp(Field[Y][X],Field[Y][X+1],U-X);
        const float Hi=FMath::Lerp(Field[Y+1][X],Field[Y+1][X+1],U-X);
        const float Gap=FMath::Lerp(Lo,Hi,V-Y)+(Layer?.185f:.26f)-Sign*(P.X+1.45f);
        if (Gap>0.f && Gap<3.8f)
            Pt.Lift=Face*Side*FMath::Min(1.95f,Gap)*FMath::SmoothStep(1.01f,1.07f,R.Y);
    }
    for (int32 Pass=0;Pass<2;++Pass)
    {
        for (auto& Pt:Fit.Points)
        {
            if (Pt.Layer!=Layer) continue;
            float Sum=Pt.Lift,Weight=1.f;
            for (int32 Other:Pt.Adjacent)
            {
                const auto& Q=Fit.Points[Other];
                const float W=FMath::Max(0.f,Pt.Normal.Dot(Q.Normal));
                Sum+=W*Q.Lift;
                Weight+=W;
            }
            Pt.Next=FMath::Max(Pt.Lift,Sum/Weight);
        }
        for (auto& Pt:Fit.Points) if (Pt.Layer==Layer) Pt.Lift=Pt.Next;
    }
    for (int32 I=0;I<Fit.Row.Num();++I)
    {
        const auto& Pt=Fit.Points[Fit.Row[I]];
        if (Pt.Layer!=Layer || Pt.Lift<=0.f) continue;
        Coat.P[I]+=FVector(Rear*(Pt.Normal.Dot(Rear)>0.f?Pt.Lift:-Pt.Lift));
    }
}
