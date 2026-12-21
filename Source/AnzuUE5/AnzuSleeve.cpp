#include "AnzuRig.h"

struct FAnzuRig::FSleeveCloth
{
    struct FNode
    {
        int32 Point=0;
        float Mobility=0.f;
        FVector3f Rest,Base,Axis,X,Start,Raw,Radial;
        float Clearance=-1.f,Shift=0.f,Filtered=0.f;
        FVector3f Drift=FVector3f::ZeroVector,Speed=FVector3f::ZeroVector,Offset=FVector3f::ZeroVector;
        FVector3f Original,Deformed;
    };
    struct FThread
    {
        int32 A,B;
        float Length,Flex,Target=0.f,Lambda=0.f;
    };
    struct FTrim
    {
        int32 Point,A,B;
        float Blend,Strength;
    };
    struct FPlane
    {
        FVector3f A,B,C,Min,Max,Normal;
        float Arm;
        int32 Stamp;
    };
    struct FCell
    {
        TArray<int32,TInlineAllocator<16>> Faces;
        TArray<int32,TInlineAllocator<6>> Sleeve;
    };
    struct FContact
    {
        FIntVector Id;
        FVector3f W,Dir;
        float Depth;
        int32 Other;
    };
    TArray<FNode> Nodes;
    TArray<int32> Map;
    TArray<FThread> Threads;
    TArray<FIntVector> Faces,Lining;
    TArray<float> Influence;
    TArray<FTrim> Trim;
    TArray<FPlane> Planes;
    TArray<FContact> Contacts;
    TArray<FCell> Grid;
    TArray<int32> Used;
    int32 Inner=INDEX_NONE;
    uint64 Last=MAX_uint64;

    static FIntVector Cell(FVector3f V)
    {
        return FIntVector(FMath::FloorToInt(V.X*.25f),FMath::FloorToInt(V.Y*.25f),FMath::FloorToInt(V.Z*.25f));
    }

    static int32 Key(int32 X,int32 Y,int32 Z)
    {
        return (X&15)|((Y&15)<<4)|((Z&15)<<8);
    }

    template<class Func>
    static void Visit(FVector3f Min,FVector3f Max,Func Op)
    {
        const FIntVector Lo=Cell(Min),Hi=Cell(Max);
        for (int32 Z=Lo.Z;Z<=Hi.Z;++Z)
        for (int32 Y=Lo.Y;Y<=Hi.Y;++Y)
        for (int32 X=Lo.X;X<=Hi.X;++X)
            Op(Key(X,Y,Z));
    }

    FCell& Use(int32 Index)
    {
        auto& Entry=Grid[Index];
        if (Entry.Faces.IsEmpty() && Entry.Sleeve.IsEmpty()) Used.Add(Index);
        return Entry;
    }

    struct FArmSurface
    {
        static constexpr int32 Rows=25,Cols=32;
        FVector3f Root,Long,Front,Side;
        float R[Rows][Cols]{};

        void Place(const FJoint& Shoulder,const FJoint& Elbow)
        {
            Root=Shoulder.Position;
            Long=(Elbow.Position-Root).GetSafeNormal();
            Side=FVector3f::CrossProduct(Long,Shoulder.Rotation.GetForwardVector()).GetSafeNormal();
            Front=FVector3f::CrossProduct(Side,Long);
        }

        float U(FVector3f D) const
        {
            return Cols+FMath::Atan2(D.Dot(Side),D.Dot(Front))*(Cols/UE_TWO_PI);
        }

        void Add(FVector3f P)
        {
            const FVector3f D=P-Root;
            const float H=Long.Dot(D);
            if (H<-.9f || H>23.f) return;
            const FVector3f V=D-H*Long;
            const float Radius=V.Size();
            if (Radius<1.f || Radius>6.45f) return;
            const float S=U(V),T=H+1.f;
            const int32 A=FMath::RoundToInt(S),B=FMath::RoundToInt(T);
            for (int32 J=FMath::Max(0,B-2);J<=FMath::Min(Rows-1,B+2);++J)
            for (int32 K=A-3;K<=A+3;++K)
            {
                const float Penalty=.088f*FMath::Square(T-J)+.062f*FMath::Square(S-K);
                float& Size=R[J][K%Cols];
                Size=FMath::Max(Size,Radius-Penalty);
            }
        }

        void FitPoint(FNode& Node,float Arm) const
        {
            if (Arm<.16f) return;
            const FVector3f D=Node.Base-Root;
            const float H=Long.Dot(D);
            if (H<-.85f || H>22.f) return;
            const FVector3f Radial=D-H*Long;
            const float Radius=Radial.Size();
            if (Radius<.15f || Radius>9.f) return;
            const float S=U(Radial),T=H+1.f;
            const int32 X=int32(S)%Cols,Y=int32(T),Next=(X+1)%Cols;
            const float Lo=FMath::Lerp(R[Y][X],R[Y][Next],FMath::Frac(S));
            const float Hi=FMath::Lerp(R[Y+1][X],R[Y+1][Next],FMath::Frac(S));
            const float Weight=FMath::SmoothStep(.16f,.76f,Arm)*FMath::SmoothStep(-.85f,2.85f,H);
            Node.Radial=Radial/Radius;
            const float Target=FMath::Lerp(Lo,Hi,FMath::Frac(T))+.405f;
            Node.Clearance=FMath::Lerp(-1.f,FMath::Min(2.65f,Target-Radius),Weight);
            const float Sleeve=FMath::SmoothStep(5.f,11.f,H)*Weight;
            const float Excess=FMath::Max(0.f,Radius-FMath::Max(5.55f,Target+.36f));
            Node.Shift=FMath::Max(Node.Clearance,-.37f*Sleeve*Excess);
        }
    };

    void ShapeSleeves(const FPiece& Under,const FUniformBinding& Fit,const TArray<FJoint>& Bones)
    {
        FArmSurface Arms[2];
        Arms[0].Place(Bones[212],Bones[214]);
        Arms[1].Place(Bones[233],Bones[235]);
        for (const auto& Face:Lining)
        {
            const float Weight=(Influence[Face.X]+Influence[Face.Y]+Influence[Face.Z])/3.f;
            if (Weight<.46f) continue;
            const int32 Side=Under.Shape.Vertices[Face.X].X>0.f?0:1;
            auto& Profile=Arms[Side];
            const FVector3f A(Under.P[Face.X]),B(Under.P[Face.Y]),C(Under.P[Face.Z]);
            Profile.Add(A);
            Profile.Add(B);
            Profile.Add(C);
            Profile.Add((A+B)*.5f);
            Profile.Add((B+C)*.5f);
            Profile.Add((A+C)*.5f);
            Profile.Add((A+B+C)/3.f);
        }
        for (auto& Node:Nodes)
        {
            Node.Radial=FVector3f::ZeroVector;
            Node.Clearance=-1.f;
            Node.Shift=0.f;
            Arms[Node.Rest.Y>0.f?0:1].FitPoint(Node,Fit.Points[Node.Point].Arm);
        }
        for (int32 Pass=0;Pass<3;++Pass)
        {
            for (auto& Node:Nodes)
            {
                if (Node.Radial.IsNearlyZero()) { Node.Filtered=0.f; continue; }
                float Total=2.f*Node.Shift,Count=2.f;
                for (int32 P:Fit.Points[Node.Point].Adjacent)
                {
                    if (Map[P]==INDEX_NONE) continue;
                    const auto& Neighbour=Nodes[Map[P]];
                    const float W=FMath::Max(0.f,Node.Radial.Dot(Neighbour.Radial));
                    Total+=Neighbour.Shift*W;
                    Count+=W;
                }
                Node.Filtered=FMath::Max(Node.Clearance,Total/Count);
            }
            for (auto& Node:Nodes) Node.Shift=Node.Filtered;
        }
        for (auto& Node:Nodes)
        {
            Node.Base+=Node.Radial*Node.Shift;
            Node.X+=Node.Radial*Node.Shift;
            Node.Clearance-=Node.Shift;
        }
    }

    void Bin(const FPiece& Part,const FUniformBinding& Fit)
    {
        for (int32 Index:Used)
        {
            Grid[Index].Faces.Reset();
            Grid[Index].Sleeve.Reset();
        }
        Used.Reset();
        for (int32 I=0;I<Nodes.Num();++I)
        {
            const auto& Node=Nodes[I];
            if (Fit.Points[Node.Point].Arm<.68f || FMath::Abs(Node.Rest.Y)>24.f) continue;
            const FIntVector K=Cell(Node.Base);
            Use(Key(K.X,K.Y,K.Z)).Sleeve.Add(I);
        }
        Planes.Reset();
        for (const auto& Tri:Lining)
        {
            const FVector3f A(Part.P[Tri.X]),B(Part.P[Tri.Y]),C(Part.P[Tri.Z]);
            const FVector3f Lo=A.ComponentMin(B).ComponentMin(C);
            const FVector3f Hi=A.ComponentMax(B).ComponentMax(C);
            if ((Hi-Lo).GetMax()>10.f) continue;
            const FVector3f N=FVector3f(Part.N[Tri.X]+Part.N[Tri.Y]+Part.N[Tri.Z]).GetSafeNormal();
            const float Arm=(Influence[Tri.X]+Influence[Tri.Y]+Influence[Tri.Z])/3.f;
            const int32 Id=Planes.Add(FPlane{A,B,C,Lo,Hi,N,Arm,-1});
            Visit(Lo,Hi,[&](int32 Index){ Use(Index).Faces.Add(Id); });
        }
    }

    static int32 Clip(const FVector3f* In,int32 Count,FVector3f* Out,int32 Side)
    {
        auto Distance=[Side](FVector3f P){return Side==0?P.X:Side==1?P.Y:1.f-P.X-P.Y;};
        if (!Count) return 0;
        FVector3f Prev=In[Count-1];
        float D=Distance(Prev);
        int32 M=0;
        for (int32 I=0;I<Count;++I)
        {
            const FVector3f Curr=In[I];
            const float Next=Distance(Curr);
            if ((Next>=0.f)!=(D>=0.f))
                Out[M++]=Prev+(Curr-Prev)*(D/(D-Next));
            if (Next>=0.f) Out[M++]=Curr;
            Prev=Curr;
            D=Next;
        }
        return M;
    }

    void ContactFaces(const FPiece& Part,const FUniformBinding& Fit)
    {
        Bin(Part,Fit);
        Contacts.Reset();
        int32 Stamp=0;
        for (const auto& Id:Faces)
        {
            ++Stamp;
            const auto& A=Nodes[Id.X];
            const auto& B=Nodes[Id.Y];
            const auto& C=Nodes[Id.Z];
            const float Arm=(Fit.Points[A.Point].Arm+Fit.Points[B.Point].Arm+Fit.Points[C.Point].Arm)/3.f;
            const bool Side=Arm<.24f && FMath::Abs(A.Rest.Y)>5.4f;
            const FVector3f E=B.Base-A.Base,F=C.Base-A.Base;
            const FVector3f Out=(A.Axis+B.Axis+C.Axis).GetSafeNormal();
            const FVector3f Cross=FVector3f::CrossProduct(E,F);
            const float Den=Cross.Dot(Out);
            if (FMath::Abs(Den)<.002f || Den*Den<.018f*Cross.SizeSquared()) continue;
            const FVector3f U=FVector3f::CrossProduct(F,Out)/Den;
            const FVector3f V=FVector3f::CrossProduct(Out,E)/Den;
            const FVector3f W=Cross/Den;
            auto Project=[&](FVector3f Q)
            {
                const FVector3f D=Q-A.Base;
                return FVector3f(D.Dot(U),D.Dot(V),D.Dot(W));
            };
            const FVector3f Lo=A.Base.ComponentMin(B.Base).ComponentMin(C.Base);
            const FVector3f Hi=A.Base.ComponentMax(B.Base).ComponentMax(C.Base);
            const FVector3f Expand=Out.GetAbs()*(Side?2.8f:2.55f)+FVector3f(.06f);
            const FVector3f Min=Lo-Expand,Max=Hi+Expand;
            if ((Max-Min).GetMax()>16.f) continue;
            FVector3f Best[3]={{0,0,-.66f},{0,0,-.66f},{0,0,-.66f}};
            Visit(Min,Max,[&](int32 Index)
            {
                const auto& Bucket=Grid[Index];
                for (int32 K:Bucket.Faces)
                {
                    auto& T=Planes[K];
                    if (T.Stamp==Stamp) continue;
                    T.Stamp=Stamp;
                    if (T.Max.X<Min.X || T.Min.X>Max.X || T.Max.Y<Min.Y || T.Min.Y>Max.Y ||
                        T.Max.Z<Min.Z || T.Min.Z>Max.Z || FMath::Abs(T.Arm-Arm)>.69f || T.Normal.Dot(Out)<.18f) continue;
                    FVector3f P[8],Q[8];
                    P[0]=Project(T.A);
                    P[1]=Project(T.B);
                    P[2]=Project(T.C);
                    if (FMath::Max3(P[0].Z,P[1].Z,P[2].Z)<=-.66f || FMath::Min3(P[0].Z,P[1].Z,P[2].Z)>2.55f) continue;
                    int32 Count=Clip(P,3,Q,0);
                    Count=Clip(Q,Count,P,1);
                    Count=Clip(P,Count,Q,2);
                    for (int32 J=0;J<Count;++J)
                    {
                        const float S=Q[J].X,TValue=Q[J].Y;
                        auto& Peak=Best[1.f-S-TValue>=FMath::Max(S,TValue)?0:S>TValue?1:2];
                        if (Q[J].Z>Peak.Z && Q[J].Z<=2.55f) Peak=Q[J];
                    }
                }
                if (!Side) return;
                for (int32 K:Bucket.Sleeve)
                {
                    const auto& S=Nodes[K];
                    if (S.Axis.Dot(Out)>-.12f || S.Rest.Y*A.Rest.Y<0.f ||
                        (S.Rest-A.Rest).SizeSquared()<6.25f) continue;
                    const FVector3f H=Project(S.Base);
                    if (H.X<0.f || H.Y<0.f || H.X+H.Y>1.f || H.Z< -2.7f || H.Z>.72f) continue;
                    Contacts.Add(FContact{Id,{1.f-H.X-H.Y,H.X,H.Y},-Out,.34f-H.Z,K});
                }
            });
            for (const auto& Peak:Best)
            {
                if (Peak.Z<=-.66f) continue;
                Contacts.Add(FContact{Id,{1.f-Peak.X-Peak.Y,Peak.X,Peak.Y},Out,Peak.Z+.235f,INDEX_NONE});
            }
        }
    }

    void Separate()
    {
        for (const auto& Hit:Contacts)
        {
            auto& A=Nodes[Hit.Id.X];
            auto& B=Nodes[Hit.Id.Y];
            auto& C=Nodes[Hit.Id.Z];
            const auto& W=Hit.W;
            const FVector3f Local=(A.X-A.Base)*W.X+(B.X-B.Base)*W.Y+(C.X-C.Base)*W.Z;
            auto* Other=Hit.Other==INDEX_NONE?nullptr:&Nodes[Hit.Other];
            const FVector3f Motion=Other?Local-(Other->X-Other->Base):Local;
            const float Push=Hit.Depth-Motion.Dot(Hit.Dir);
            if (Push<=0.f) continue;
            const float WA=W.X*A.Mobility,WB=W.Y*B.Mobility,WC=W.Z*C.Mobility;
            const float Mass=WA*W.X+WB*W.Y+WC*W.Z+(Other?Other->Mobility:0.f);
            if (Mass<.001f) continue;
            const FVector3f D=Hit.Dir*(FMath::Min(.46f,Push)*(Other?.68f:1.f)/Mass);
            A.X+=D*WA;
            B.X+=D*WB;
            C.X+=D*WC;
            if (Other) Other->X-=D*Other->Mobility;
        }
    }

    void Integrate(const FUniformBinding& Fit,float Dt,bool Reset)
    {
        const int32 Steps=FMath::Clamp(FMath::CeilToInt(Dt*90.f),1,6);
        const float H=Dt/Steps;
        const float InvH2=1.f/(H*H);
        const float Decay=FMath::Exp(-27.f*H);
        for (auto& T:Threads)
        {
            const float L=(Nodes[T.A].Base-Nodes[T.B].Base).Size();
            const float Desired=FMath::Clamp(T.Length,L*.89f,L*1.11f);
            T.Target=FMath::Lerp(L,Desired,T.Flex>.0001f?.28f:.72f);
        }
        for (int32 Step=0;Step<Steps;++Step)
        {
            for (auto& Node:Nodes)
            {
                Node.Start=Node.X;
                if (Node.Mobility<=0.f) continue;
                const FVector3f Gravity(0,0,-322.f*Node.Mobility);
                const FVector3f Force=Gravity+(Node.Base-Node.X)*(2350.f-1050.f*Node.Mobility);
                Node.Speed=(Node.Speed+H*Force)*Decay;
                Node.X+=Node.Speed*H;
            }
            for (auto& T:Threads) T.Lambda=0.f;
            for (int32 Pass=0;Pass<4;++Pass)
            {
                for (int32 I=0;I<Threads.Num();++I)
                {
                    auto& T=Threads[(Pass&1)?Threads.Num()-1-I:I];
                    auto& A=Nodes[T.A];
                    auto& B=Nodes[T.B];
                    const FVector3f Delta=A.X-B.X;
                    const float Length=Delta.Size();
                    if (Length<.0001f) continue;
                    const float Alpha=T.Flex*InvH2;
                    const float Lambda=(T.Target-Length-Alpha*T.Lambda)/(A.Mobility+B.Mobility+Alpha);
                    T.Lambda+=Lambda;
                    const FVector3f D=Delta*(Lambda/Length);
                    A.X+=D*A.Mobility;
                    B.X-=D*B.Mobility;
                }
                for (auto& Node:Nodes)
                {
                    const auto& Pt=Fit.Points[Node.Point];
                    const float Floor=Pt.Lift>.01f?-.025f:-.25f;
                    const FVector3f D=(Node.X-Node.Base).GetClampedToMaxSize(2.85f*Node.Mobility);
                    Node.X=Node.Base+D+Node.Axis*FMath::Max(0.f,Floor-D.Dot(Node.Axis));
                }
                Separate();
                for (auto& Node:Nodes)
                {
                    const float Push=Node.Clearance-(Node.X-Node.Base).Dot(Node.Radial);
                    if (Push>0.f) Node.X+=Node.Radial*Push;
                }
            }
            for (auto& Node:Nodes)
            {
                Node.Offset=(Node.X-Node.Base).GetClampedToMaxSize(3.f*Node.Mobility);
                Node.X=Node.Base+Node.Offset;
                Node.Speed=Reset?FVector3f::ZeroVector:((Node.X-Node.Start)/H).GetClampedToMaxSize(71.f);
            }
        }
    }
};

void FAnzuRig::BindSleeves(FPiece& Coat)
{
    auto& Fit=*Coat.Uniform;
    const int32 Index=Pieces.IndexOfByPredicate([&](const FPiece& P)
    {
        return P.Outfit==1 && P.Tag==21 && P.bAnriModel==Coat.bAnriModel;
    });
    if (Index==INDEX_NONE) return;
    Fit.Sleeves=MakeShared<FSleeveCloth>();
    auto& Sim=*Fit.Sleeves;
    Sim.Inner=Index;
    Sim.Grid.SetNum(4096);
    Sim.Map.Init(INDEX_NONE,Fit.Points.Num());
    for (int32 I=0;I<Fit.Points.Num();++I)
    {
        const auto& Pt=Fit.Points[I];
        if (Pt.Layer!=0) continue;
        const FVector3f R(Coat.P[Pt.Vertex]);
        if (R.Z<96.f || FMath::Abs(R.Y)<2.5f) continue;
        Sim.Map[I]=Sim.Nodes.AddDefaulted();
        auto& Node=Sim.Nodes.Last();
        Node.Point=I;
        Node.Rest=R;
        Node.Raw=Node.Base=R;
        const float Side=FMath::SmoothStep(3.1f,7.45f,FMath::Abs(R.Y));
        Node.Mobility=Side*FMath::SmoothStep(98.f,104.f,R.Z)*(1.f-.68f*FMath::SmoothStep(123.f,128.f,R.Z));
    }
    TMap<FIntPoint,int32> Opposite;
    auto Thread=[&](int32 A,int32 B,float Flex)
    {
        const auto& L=Sim.Nodes[A];
        const auto& R=Sim.Nodes[B];
        if (L.Mobility+R.Mobility<.001f) return;
        const float Distance=(L.Rest-R.Rest).Size();
        if (Distance>.015f) Sim.Threads.Add(FSleeveCloth::FThread{A,B,Distance,Flex});
    };
    for (int32 I=0;I<Coat.Shape.IndexCount;I+=3)
    {
        int32 Id[3];
        for (int32 J=0;J<3;++J) Id[J]=Sim.Map[Fit.Row[Coat.Shape.Indices[I+J]]];
        if (FMath::Min3(Id[0],Id[1],Id[2])<0 || Id[0]==Id[1] || Id[0]==Id[2] || Id[1]==Id[2]) continue;
        Sim.Faces.Emplace(Id[0],Id[1],Id[2]);
        for (int32 J=0;J<3;++J)
        {
            const int32 A=Id[J],B=Id[(J+1)%3],C=Id[(J+2)%3];
            const FIntPoint Edge(FMath::Min(A,B),FMath::Max(A,B));
            if (const int32* Other=Opposite.Find(Edge)) Thread(*Other,C,.00038f);
            else
            {
                Opposite.Add(Edge,C);
                Thread(A,B,.000013f);
            }
        }
    }
    const auto& Part=Pieces[Index];
    for (int32 I=0;I<Part.P.Num();++I)
    {
        const auto& Skin=Part.Shape.Skin[I];
        float Arm=0.f;
        for (int32 J=0;J<4;++J)
        {
            const int32 B=Skin.Joint[J];
            if ((B>=212 && B<=216) || (B>=233 && B<=237)) Arm+=Skin.Weight[J];
        }
        Sim.Influence.Add(FMath::SmoothStep(.24f,.88f,Arm));
    }
    for (int32 I=0;I<Part.Shape.IndexCount;I+=3)
    {
        const int32 A=Part.Shape.Indices[I],B=Part.Shape.Indices[I+1],C=Part.Shape.Indices[I+2];
        const FVector P=(Part.P[A]+Part.P[B]+Part.P[C])/3.;
        if (P.Z>=94. && P.Z<=131. && FMath::Abs(P.Y)<30.) Sim.Lining.Emplace(A,B,C);
    }
    for (int32 I=0;I<Fit.Points.Num();++I)
    {
        const auto& Pt=Fit.Points[I];
        if (Pt.Layer!=1 || Pt.bCollar || Pt.Arm<.4f) continue;
        const FVector3f Rest(Coat.P[Pt.Vertex]);
        int32 A=INDEX_NONE,B=INDEX_NONE;
        float NearSq=9.f,FarSq=9.f;
        for (int32 J=0;J<Sim.Nodes.Num();++J)
        {
            const float D=(Sim.Nodes[J].Rest-Rest).SizeSquared();
            if (D<NearSq) { FarSq=NearSq; B=A; NearSq=D; A=J; }
            else if (D<FarSq) { FarSq=D; B=J; }
        }
        if (A==INDEX_NONE) continue;
        const float Mix=NearSq/FMath::Max(.0001f,NearSq+FarSq);
        for (int32 Row=0;Row<Fit.Row.Num();++Row)
        {
            if (Fit.Row[Row]==I)
                Sim.Trim.Add(FSleeveCloth::FTrim{Row,A,B==INDEX_NONE?A:B,Mix,1.f-FMath::SmoothStep(1.f,9.f,NearSq)});
        }
    }
}

void FAnzuRig::SolveSleeves(FPiece& Coat,float Dt)
{
    auto& Fit=*Coat.Uniform;
    if (!Fit.Sleeves) return;
    auto& Sim=*Fit.Sleeves;
    const bool Reset=Sim.Last==MAX_uint64 || Sim.Last+1<GFrameCounter || Dt>.10f || Dt<0.f;
    const float Frame=Reset?1.f/90.f:FMath::Clamp(Dt,1.f/240.f,1.f/15.f);
    Sim.Last=GFrameCounter;
    for (auto& Node:Sim.Nodes)
    {
        const auto& Pt=Fit.Points[Node.Point];
        const FVector3f Goal(Coat.P[Pt.Vertex]);
        const FVector3f Shift=Goal-Node.Raw;
        if (Reset || Shift.SizeSquared()>64.f)
        {
            Node.Drift=Node.Speed=Node.Offset=FVector3f::ZeroVector;
        }
        else if (Dt>0.f)
        {
            const FVector3f Flow=(Shift/Frame).GetClampedToMaxSize(185.f);
            const FVector3f Change=(Flow-Node.Drift)*FMath::Min(1.f,Frame*37.f);
            Node.Speed-=Change*(Node.Mobility*.39f);
            Node.Drift+=Change;
        }
        Node.Raw=Node.Base=Goal;
        Node.X=Goal+Node.Offset;
        Node.Axis=Pt.Normal;
        Node.Original=Node.Deformed=FVector3f::ZeroVector;
    }
    Sim.ShapeSleeves(Pieces[Sim.Inner],Fit,Joints);
    if (Dt>0.f || Reset)
    {
        Sim.ContactFaces(Pieces[Sim.Inner],Fit);
        Sim.Integrate(Fit,Frame,Reset);
    }
    for (const auto& Tri:Sim.Faces)
    {
        auto& A=Sim.Nodes[Tri.X];
        auto& B=Sim.Nodes[Tri.Y];
        auto& C=Sim.Nodes[Tri.Z];
        const FVector3f Before=FVector3f::CrossProduct(B.Raw-A.Raw,C.Raw-A.Raw);
        const FVector3f After=FVector3f::CrossProduct(B.X-A.X,C.X-A.X);
        for (auto* Node:{&A,&B,&C})
        {
            Node->Original+=Before;
            Node->Deformed+=After;
        }
    }
    for (int32 I=0;I<Fit.Row.Num();++I)
    {
        const int32 Index=Sim.Map[Fit.Row[I]];
        if (Index==INDEX_NONE) continue;
        const auto& Node=Sim.Nodes[Index];
        Coat.P[I]=FVector(Node.X);
        if (Node.Original.Dot(Node.Deformed)>.00001f)
        {
            const FQuat4f Turn=FQuat4f::FindBetweenVectors(Node.Original,Node.Deformed);
            Coat.N[I]=FVector(Turn.RotateVector(FVector3f(Coat.N[I])));
        }
    }
    for (const auto& Trim:Sim.Trim)
    {
        const auto& A=Sim.Nodes[Trim.A];
        const auto& B=Sim.Nodes[Trim.B];
        const FVector3f D=FMath::Lerp(A.X-A.Raw,B.X-B.Raw,Trim.Blend);
        Coat.P[Trim.Point]+=FVector(D*Trim.Strength);
    }
}
