#include "AnzuRig.h"
#include "AnzuDrive.h"
#include "AnzuRest.h"

void FAnzuRig::FDrape::Join(int32 A,int32 B,float Compliance)
{
    const float Span=(Points[A].Rest-Points[B].Rest).Size();
    if (Span>.01f)
    {
        Threads.Add(FThread{A,B,Span,Compliance});
    }
}

void FAnzuRig::FDrape::Deform(const FWeaveSample& S,FVector3f& P,FVector3f& N) const
{
    if (S.Weight<=0.f)
    {
        return;
    }
    const auto& A=Points[S.A];
    const auto& B=Points[S.B];
    const auto& C=Points[S.C];
    const auto& D=Points[S.D];
    const FVector3f Shift=FMath::Lerp(FMath::Lerp(A.Offset,B.Offset,S.U),FMath::Lerp(C.Offset,D.Offset,S.U),S.V);
    const FVector3f Spin=FMath::Lerp(FMath::Lerp(A.Turn,B.Turn,S.U),FMath::Lerp(C.Turn,D.Turn,S.U),S.V);
    P+=Shift*S.Weight;
    N+=FVector3f::CrossProduct(Spin,N)*S.Weight;
}

void FAnzuRig::Tailor()
{
    auto Section=[this](int32 Tag)->FPiece&
    {
        return *Pieces.FindByPredicate([Tag](const FPiece& Item) { return Item.Tag==Tag; });
    };
    for (int32 Suit=0;Suit<2;++Suit)
    {
        FDrape& Cloth=Clothes[Suit];
        const bool bSchool=Suit==1;
        const float Waist=bSchool?97.f:96.f;
        auto BuildPanel=[&](const FPiece& Source,int32 Cols,int32 Rows,int32 Side)
        {
            const FPanel Panel{Cloth.Points.Num(),Cols,Rows};
            Cloth.Panels.Add(Panel);
            const bool bArm=Side!=0;
            const FVector3f Shoulder=Joints[Side>0?212:233].Rest;
            const FVector3f Wrist=Joints[Side>0?216:237].Rest;
            const FVector3f Across=(Wrist-Shoulder).GetSafeNormal();
            const FVector3f Down(0.f,Across.Z*Side,-Across.Y*Side);
            for (int32 Y=0;Y<Rows;++Y)
            {
                const float T=float(Y)/(Rows-1);
                const float Free=bArm?FMath::Sin(UE_PI*T):FMath::Pow(T,.88f);
                for (int32 X=0;X<Cols;++X)
                {
                    const float Angle=UE_TWO_PI*X/Cols;
                    const float S=FMath::Sin(Angle),C=FMath::Cos(Angle);
                    FVector3f Local;
                    if (bArm)
                    {
                        const float Width=FMath::Lerp(bSchool?4.2f:5.6f,3.35f,T);
                        Local=FMath::Lerp(Shoulder,Wrist,T)+(FVector3f(C,0,0)+Down*S)*Width;
                    }
                    else
                    {
                        const float Drop=Waist-(bSchool?75.5f:47.2f)-3.1f*S*S;
                        const float Rad=bSchool?FMath::Lerp(8.1f,12.92f,T)+4.25f*S*S:
                            FMath::Lerp(12.2f,29.1f,T)+(3.1f+3.2f*T)*S*S;
                        Local=FVector3f(-C*Rad,S*Rad,Waist-Drop*T);
                    }
                    float Best=MAX_flt;
                    int32 Nearest=0;
                    for (int32 I=0;I<Source.Shape.Count;++I)
                    {
                        const FVector3f V(Source.P[I]);
                        const float Score=(V-Local).SizeSquared();
                        if (Score<Best)
                        {
                            Best=Score;
                            Nearest=I;
                        }
                    }
                    auto& Point=Cloth.Points.AddDefaulted_GetRef();
                    Point.Rest=Local;
                    Point.Skin=Source.Shape.Skin[Nearest];
                    Point.Mobility=Free<.001f?0.f:Free;
                    Point.bSleeve=bArm;
                    Point.Radius=Free*(bArm?1.45f:bSchool?5.2f:10.7f);
                    Point.Drag=bArm?1.6f:bSchool?2.2f:2.85f;
                    Point.Spring=bArm?1350.f:bSchool?460.f:269.f;
                }
            }
            for (int32 Y=0;Y<Rows;++Y)
            {
                for (int32 X=0;X<Cols;++X)
                {
                    const int32 A=Panel.At(Y,X);
                    Cloth.Join(A,Panel.At(Y,X+1),.000009f);
                    Cloth.Join(A,Panel.At(Y,X+2),bSchool?.00031f:.00059f);
                    if (Y>0)
                    {
                        Cloth.Join(A,Panel.At(Y-1,X),.000004f);
                        Cloth.Join(A,Panel.At(Y-1,X+1),.000106f);
                        Cloth.Join(A,Panel.At(Y-1,X-1),.000106f);
                    }
                    if (Y>1)
                    {
                        Cloth.Join(A,Panel.At(Y-2,X),bSchool?.00021f:.00044f);
                    }
                }
            }
            return Panel;
        };
        const FPanel Skirt=BuildPanel(Section(bSchool?23:8),32,bSchool?6:10,0);
        const FPanel Left=BuildPanel(Section(bSchool?21:8),10,9,1);
        const FPanel Right=BuildPanel(Section(bSchool?21:8),10,9,-1);
        auto FittedPanel=[&](int32 Tag,int32 Cols,int32 Rows)
        {
            const FPanel Panel{Cloth.Points.Num(),Cols,Rows};
            Cloth.Panels.Add(Panel);
            const auto& Source=Section(Tag);
            const bool bBow=Tag==7,bHat=Tag==24;
            for (int32 Y=0;Y<Rows;++Y)
            {
                const float T=float(Y)/(Rows-1);
                for (int32 X=0;X<Cols;++X)
                {
                    const float A=UE_TWO_PI*X/Cols;
                    const float S=FMath::Sin(A),C=FMath::Cos(A);
                    const float Width=FMath::Lerp(10.35f,8.25f,T);
                    FVector3f Rest(-1.55f-C*(6.8f+1.46f*FMath::Sin(T*UE_PI)),Width*S,127.5f-31.f*T);
                    float Free=FMath::Max(0.f,FMath::Sin(T*UE_PI));
                    if (bBow)
                    {
                        Rest=FVector3f(-9.2f-2.25f*S*T,6.4f*C*T,125.6f+T*(3.05f*S-1.5f));
                        Free=T*T;
                    }
                    else if (bHat)
                    {
                        Rest=FVector3f(-C*(3.f+6.2f*T),3.4f+S*(3.f+7.5f*T),159.f-8.3f*T);
                        Free=T*T;
                    }
                    int32 Nearest=0;
                    float Best=MAX_flt;
                    for (int32 I=0;I<Source.P.Num();++I)
                    {
                        const float Score=(FVector3f(Source.P[I])-Rest).SizeSquared();
                        if (Score<Best) { Best=Score; Nearest=I; }
                    }
                    auto& Point=Cloth.Points.AddDefaulted_GetRef();
                    Point.Rest=Rest;
                    Point.Skin=Source.Shape.Skin[Nearest];
                    Point.Mobility=Free<.001f?0.f:Free;
                    Point.Radius=Free*(bBow?.86f:bHat?.37f:bSchool?.43f:.58f);
                    Point.Drag=bBow?4.8f:bHat?2.1f:2.95f;
                    Point.Spring=bBow?960.f:bHat?2450.f:bSchool?2080.f:1690.f;
                    Point.bFitted=true;
                }
            }
            for (int32 Y=0;Y<Rows;++Y)
            {
                for (int32 X=0;X<Cols;++X)
                {
                    const int32 Id=Panel.At(Y,X);
                    Cloth.Join(Id,Panel.At(Y,X+1),.000022f);
                    Cloth.Join(Id,Panel.At(Y,X+2),bBow?.00041f:.00019f);
                    if (Y>0)
                    {
                        Cloth.Join(Id,Panel.At(Y-1,X),.000013f);
                        Cloth.Join(Id,Panel.At(Y-1,X+1),.000081f);
                        Cloth.Join(Id,Panel.At(Y-1,X-1),.000081f);
                    }
                    if (Y>1) { Cloth.Join(Id,Panel.At(Y-2,X),bBow?.00036f:.00014f); }
                }
            }
            return Panel;
        };
        const FPanel Torso=FittedPanel(bSchool?22:8,24,9);
        const FPanel Accent=FittedPanel(bSchool?24:7,16,5);
        for (FPiece& Piece:Pieces)
        {
            const bool bOffice=Piece.bAnriModel && Piece.Outfit==0;
            if ((bOffice?1:Piece.Outfit)!=Suit)
            {
                continue;
            }
            const bool Sleeves=Piece.Tag==8 || Piece.Tag==21 || Piece.Tag==22;
            const bool Skirts=Piece.Tag==8 || Piece.Tag==10 || Piece.Tag==15 || Piece.Tag==23 || Piece.Tag==22;
            if (!Sleeves && !Skirts && Piece.Tag!=6 && Piece.Tag!=7 && Piece.Tag!=9 && Piece.Tag!=24)
            {
                continue;
            }
            Piece.Weave.SetNum(Piece.Shape.Count);
            for (int32 I=0;I<Piece.Shape.Count;++I)
            {
                const auto& Skin=Piece.Shape.Skin[I];
                float Arm=0,ClothWeight=0;
                for (int32 J=0;J<4;++J)
                {
                    const int32 Id=Skin.Joint[J];
                    if (Id>=13 && Id<=124)
                    {
                        ClothWeight+=Skin.Weight[J];
                    }
                    if ((Id>=212 && Id<=216) || (Id>=233 && Id<=237))
                    {
                        Arm+=Skin.Weight[J];
                    }
                }
                const FVector3f P(Piece.P[I]);
                const bool bLeft=P.Y>=0;
                // The sailor flap runs across the shoulders, outside the sleeve panel.
                const bool bCollar=Piece.Uniform && Piece.Uniform->Points[Piece.Uniform->Row[I]].bCollar;
                const bool bTailored=Piece.Tag==22 || bOffice;
                const bool bSleeve=Sleeves && !bCollar &&
                    (bTailored?(Arm>.14f && FMath::Abs(P.Y)>9.65f):Arm>.006f);
                const bool bHem=Skirts && P.Z<Waist && (ClothWeight>0.f || Piece.Tag==23 || Piece.Tag==15 || Piece.Tag==10);
                const bool bAccent=Piece.Tag==7 || Piece.Tag==24;
                const FPanel& Panel=bSleeve?(bLeft?Left:Right):bHem?Skirt:bAccent?Accent:Torso;
                auto& Sample=Piece.Weave[I];
                float Angle,Height;
                if (bSleeve)
                {
                    const FVector3f Root=Joints[bLeft?212:233].Rest;
                    const FVector3f Axis=Joints[bLeft?216:237].Rest-Root;
                    Height=FVector3f::DotProduct(P-Root,Axis)/Axis.SizeSquared();
                    const FVector3f Dir=Axis.GetSafeNormal();
                    const float Sign=bLeft?1.f:-1.f;
                    Angle=FMath::Atan2(FVector3f::DotProduct(P-Root,FVector3f(0,Dir.Z*Sign,-Dir.Y*Sign)),P.X-Root.X);
                    Sample.Weight=bOffice?.44f*Arm:Arm;
                }
                else if (bHem)
                {
                    Angle=FMath::Atan2(P.Y,-P.X);
                    const float Axis=FMath::Sin(Angle);
                    Height=bOffice?(95.f-P.Z)/25.7f:(Waist-P.Z)/(Waist-(bSchool?75.5f:47.2f)-3.1f*Axis*Axis);
                    Sample.Weight=FMath::Max(ClothWeight,FMath::SmoothStep(0.f,8.f,Waist-P.Z));
                    if (bOffice) Sample.Weight*=1.f-.87f*FMath::SmoothStep(72.f,85.f,P.Z);
                }
                else if (Piece.Tag==7)
                {
                    Angle=FMath::Atan2(P.Z-125.6f,P.Y);
                    Height=FVector2f(P.Y,P.Z-125.6f).Size()/6.1f;
                    Sample.Weight=FMath::SmoothStep(.15f,.73f,Height);
                }
                else if (Piece.Tag==24)
                {
                    Angle=FMath::Atan2(P.Y-3.4f,-P.X);
                    Height=(159.f-P.Z)/8.3f;
                    Sample.Weight=.68f*FMath::SmoothStep(.14f,.95f,Height);
                }
                else
                {
                    Angle=FMath::Atan2(P.Y,-P.X-1.55f);
                    Height=(127.5f-P.Z)/31.f;
                    const float Layer=Piece.Tag==21?.28f:Piece.Tag==9?.47f:Piece.Tag==6?.78f:1.f;
                    const float Tailoring=bOffice?.68f:Piece.Tag==22?.72f:1.f;
                    Sample.Weight=Layer*Tailoring*FMath::SmoothStep(93.f,99.f,P.Z)*(1.f-FMath::SmoothStep(124.f,130.f,P.Z));
                }
                const float U=FMath::Frac(1.f+Angle/UE_TWO_PI)*Panel.Columns;
                const float V=FMath::Clamp(Height,0.f,1.f)*(Panel.Rows-1);
                const int32 X=FMath::FloorToInt(U),Y=FMath::FloorToInt(V);
                Sample.A=Panel.At(Y,X);
                Sample.B=Panel.At(Y,X+1);
                Sample.C=Panel.At(Y+1,X);
                Sample.D=Panel.At(Y+1,X+1);
                Sample.U=U-X;
                Sample.V=V-Y;
            }
        }
    }
    for (int32 Suit=0;Suit<2;++Suit) { Clothes[Suit].Configure(Suit); }
    for (int32 Root=134;Root<=208;++Root)
    {
        if (Joints[Root].Parent!=128)
        {
            continue;
        }
        const bool bBang=Root>=195;
        const bool bSide=Root>=187 && !bBang;
        const int32 Last=Joints[Root].Last;
        const auto& Source=Section(bBang?3:bSide?16:4);
        FVector3f End=FVector3f::ZeroVector;
        float Total=0.f;
        for (int32 I=0;I<Source.Shape.Count;++I)
        {
            const auto& Skin=Source.Shape.Skin[I];
            for (int32 J=0;J<4;++J)
            {
                if (Skin.Joint[J]==Last && Skin.Weight[J]>.04f)
                {
                    const FVector3f Delta=FVector3f(Source.P[I])-Joints[Last].Rest;
                    const float W=Skin.Weight[J]*Delta.SizeSquared();
                    End+=Delta*W;
                    Total+=W;
                }
            }
        }
        if (Total>0.f)
        {
            End/=Total;
        }
        if (End.SizeSquared()<1.f)
        {
            End=bBang?FVector3f(0,0,-5.f):Joints[Last].Local*.7f;
        }
        const int32 First=Hair.Points.Num();
        for (int32 Id=Root;Id<=Last+1;++Id)
        {
            const int32 Index=Hair.Points.AddDefaulted();
            auto& Point=Hair.Points[Index];
            Point.Bone=FMath::Min(Id,Last);
            Point.Rest=Joints[Point.Bone].Rest+(Id>Last?End:FVector3f::ZeroVector);
            const float T=float(Id-Root)/(Last+1-Root);
            Point.Mobility=FMath::Sqrt(T);
            Point.Radius=(bBang?.95f:bSide?4.6f:15.5f)*T;
            Point.Drag=bBang?1.8f:bSide?2.6f:3.2f;
            Point.Spring=bBang?1450.f:bSide?490.f:FMath::Lerp(435.f,124.f,T);
            if (Index>First)
            {
                Hair.Join(Index-1,Index,.0000008f);
            }
            if (Index>First+1)
            {
                Hair.Join(Index-2,Index,.00019f);
            }
        }
    }
}

void FAnzuRig::Simulate(float Dt,bool bUniform)
{
    auto& Active=Clothes[int32(bUniform)];
    Clothes[int32(!bUniform)].bReady=false;
    Solve(Active,Dt,false,bUniform);
    auto& Strands=bAnri?TwinHair:Hair;
    if (!bAnri && Furniture && Furniture->Activity()==TEXT("mirror"))
    {
        // A glance turns the roots, but the lower locks stay on the shoulders.
        // Untwist the long rear chains before solving, leaving bangs untouched.
        const FQuat4f ToHip=Joints[4].Rotation.Inverse();
        const FVector3f LookAxis=ToHip.RotateVector(Joints[128].Rotation.GetForwardVector());
        const float Twist=FMath::Clamp(FMath::Atan2(LookAxis.Y,LookAxis.X),-.95f,.95f);
        const FVector3f Pivot=Joints[127].Position;
        for (int32 B=134;B<187;++B)
        {
            auto& Strand=Joints[B];
            const float Loose=1.f-FMath::SmoothStep(90.f,137.f,Strand.Rest.Z);
            const FQuat4f Unwind(Joints[4].Rotation.GetUpVector(),-.84f*Twist*Loose);
            Strand.Position=Pivot+Unwind.RotateVector(Strand.Position-Pivot);
            Strand.Rotation=(Unwind*Strand.Rotation).GetNormalized();
        }
    }
    Solve(Strands,Dt,true,bUniform);
    int32 Tail=0;
    for (int32 I=0;I+1<Strands.Points.Num();++I)
    {
        const auto& A=Strands.Points[I];
        const auto& B=Strands.Points[I+1];
        if (B.Mobility<=0.f)
        {
            continue;
        }
        const FVector3f From=B.Goal-A.Goal;
        const FVector3f To=B.Position-A.Position;
        auto& Joint=bAnri?TwinBones[Tail++]:Joints[A.Bone];
        if (bAnri) { Joint.Rotation=Joints[A.Bone].Rotation; }
        Joint.Position=A.Position;
        if (From.SizeSquared()>.01f && To.SizeSquared()>.01f)
        {
            Joint.Rotation=(FQuat4f::FindBetweenVectors(From,To)*Joint.Rotation).GetNormalized();
        }
    }
}

void FAnzuRig::Solve(FDrape& Net,float Dt,bool bHair,bool bUniform)
{
    const FTransform Frame=Body->GetComponentTransform();
    const FTransform DeltaFrame=Net.Previous.GetRelativeTransform(Frame);
    const FTransform Relative=Driver?FTransform::Identity:DeltaFrame;
    const bool bReset=!Net.bReady || !FMath::IsFinite(Dt) || Dt>.104f || Dt<0.f ||
        DeltaFrame.GetTranslation().SizeSquared()>FMath::Square(Driver?350.f:94.f) ||
        FMath::Abs(DeltaFrame.GetRotation().W)<.755;
    if (bReset) { Dt=0.f; }
    auto BonePoint=[this](int32 Index,FVector3f Rest)
    {
        const auto& Bone=Joints[Index];
        return Bone.Position+Bone.Rotation.RotateVector(Rest-Bone.Rest);
    };
    for (auto& P:Net.Points)
    {
        if (bHair)
        {
            P.Target=BonePoint(P.Bone,P.Rest);
            if (P.bFitted)
            {
                const auto& Head=Joints[128];
                P.Facing=(P.Target-Head.Position-Head.Rotation.GetUpVector()*13.f).GetSafeNormal();
            }
        }
        else
        {
            P.Target=FVector3f::ZeroVector;
            for (int32 K=0;K<4;++K)
            {
                if (P.Skin.Weight[K]>0.f)
                {
                    P.Target+=BonePoint(P.Skin.Joint[K],P.Rest)*P.Skin.Weight[K];
                }
            }
        }
        P.Position=FVector3f(Relative.TransformPosition(FVector(P.Position)));
        P.Goal=FVector3f(Relative.TransformPosition(FVector(P.Goal)));
        P.Velocity=FVector3f(Relative.TransformVectorNoScale(FVector(P.Velocity)));
        if (bReset || P.Position.ContainsNaN() || P.Velocity.ContainsNaN() || (P.Goal-P.Target).SizeSquared()>2450.f)
        {
            P.Position=P.Goal=P.Target;
            P.Velocity=FVector3f::ZeroVector;
        }
        else if (Dt<=0.f)
        {
            P.Position+=P.Target-P.Goal;
            P.Goal=P.Target;
        }
    }
    Net.Previous=Frame;
    Net.bReady=true;
    if (!bHair)
    {
        for (const auto& Panel:Net.Panels)
        {
            for (int32 Y=0;Y<Panel.Rows;++Y)
            {
                for (int32 X=0;X<Panel.Columns;++X)
                {
                    auto& P=Net.Points[Panel.At(Y,X)];
                    const FVector3f D=Net.Points[Panel.At(Y+1,X)].Goal-Net.Points[Panel.At(Y-1,X)].Goal;
                    const FVector3f R=Net.Points[Panel.At(Y,X+1)].Goal-Net.Points[Panel.At(Y,X-1)].Goal;
                    P.Facing=FVector3f::CrossProduct(R,D).GetSafeNormal();
                }
            }
        }
    }
    struct FCapsule
    {
        FVector3f Start,Axis,From,Past,End,Span;
        float InvSquare,R0,R1;
        bool bFast;
    };
    TArray<FCapsule,TInlineAllocator<18>> Contacts;
    auto Contact=[&](int32 Start,int32 End,float R0,float R1)
    {
        const FVector3f A=Joints[Start].Position;
        const FVector3f Axis=Joints[End].Position-A;
        const int32 Id=2*Contacts.Num();
        const bool bHistory=!bReset && Net.PreviousCaps.IsValidIndex(Id+1);
        const FVector3f From=bHistory?FVector3f(Relative.TransformPosition(FVector(Net.PreviousCaps[Id]))):A;
        const FVector3f Past=bHistory?FVector3f(Relative.TransformVectorNoScale(FVector(Net.PreviousCaps[Id+1]))):Axis;
        const bool bFast=Net.bCCD && ((A-From).SizeSquared()>2.25f || (A+Axis-From-Past).SizeSquared()>2.25f);
        Contacts.Add(FCapsule{A,Axis,From,Past,A,Axis,1.f/FMath::Max(.001f,Axis.SizeSquared()),R0,R1,bFast});
    };
    if (bHair)
    {
        Contact(125,126,8.9f,9.5f);
        Contact(126,127,9.5f,6.9f);
        Contact(212,233,4.4f,4.4f);
        Contact(212,214,4.4f,3.6f);
        Contact(233,235,4.4f,3.6f);
        Contact(127,128,4.3f,5.9f);
    }
    else
    {
        Contact(5,6,7.78f,4.84f);
        Contact(9,10,7.78f,4.84f);
        Contact(6,7,4.78f,3.42f);
        Contact(10,11,4.78f,3.42f);
        Contact(6,6,5.05f,5.05f);
        Contact(10,10,5.05f,5.05f);
        Contact(5,9,7.78f,7.78f);
        Contact(4,125,8.25f,7.1f);
        Contact(125,126,7.46f,8.25f);
        Contact(126,127,8.22f,4.7f);
        Contact(212,214,3.45f,2.75f);
        Contact(214,216,2.75f,2.f);
        Contact(233,235,3.45f,2.75f);
        Contact(235,237,2.75f,2.f);

    }
    Net.PreviousCaps.SetNumUninitialized(Contacts.Num()*2,EAllowShrinking::No);
    bool bFastMotion=false;
    for (int32 I=0;I<Contacts.Num();++I)
    {
        Net.PreviousCaps[2*I]=Contacts[I].End;
        Net.PreviousCaps[2*I+1]=Contacts[I].Span;
        bFastMotion|=Contacts[I].bFast;
    }
    const int32 Steps=bReset || Dt<=0.f?0:FMath::Clamp(FMath::CeilToInt(Dt*(bFastMotion?144.f:100.f)),1,12);
    if (!Steps)
    {
        Net.Pairs.Reset();
        for (auto& Stitch:Net.Threads)
        {
            Stitch.Lambda=0.f;
            Stitch.Span=(Net.Points[Stitch.A].Goal-Net.Points[Stitch.B].Goal).Size();
        }
    }
    const float H=FMath::Max(.0001f,Dt/FMath::Max(1,Steps));
    const float InvH2=1.f/(H*H);
    const float Exposure=Driver?(Driver->Car().HasDoor()?.086f:.52f):Furniture?.16f:1.f;
    const FVector Breeze(40.*FMath::Cos(.86f*BreezeTime)+13.,64.*FMath::Sin(1.29f*BreezeTime)+26.,6.);
    const FVector3f Wind(Frame.InverseTransformVectorNoScale(Breeze*Exposure));
    const FVector3f Gravity(Frame.InverseTransformVectorNoScale(FVector(0,0,-980.665)));
    for (int32 Step=0;Step<Steps;++Step)
    {
        const float Alpha=float(Step+1)/Steps;
        for (auto& C:Contacts)
        {
            C.Start=FMath::Lerp(C.From,C.End,Alpha);
            C.Axis=FMath::Lerp(C.Past,C.Span,Alpha);
            C.InvSquare=1.f/FMath::Max(.001f,C.Axis.SizeSquared());
        }
        for (auto& P:Net.Points)
        {
            const FVector3f Travel=(P.Target-P.Goal)/float(Steps-Step);
            P.Goal+=Travel;
            P.Start=P.Position;
            if (P.Mobility<=0.f)
            {
                P.Position=P.Goal;
                continue;
            }
            const float Phase=P.Rest.Y*.045f-P.Rest.Z*.061f+2.47f*BreezeTime;
            const FVector3f Gust=Wind*(1.f+.32f*FMath::Sin(Phase));
            const FVector3f Air=(Gust-P.Velocity).GetClampedToMaxSize(720.f);
            const float Damping=bHair?(P.bFitted?9.f+.009f*P.Spring:10.5f):P.bFitted?29.f:P.bSleeve?24.f:13.f;
            const float Spring=P.Spring/FMath::Max(.34f,P.Mobility);
            const FVector3f Follow=(Travel/H-P.Velocity).GetClampedToMaxSize(950.f);
            const float Incidence=P.Facing.Dot(Air);
            const FVector3f Pressure=P.Facing*(Incidence*FMath::Min(1.8f,FMath::Abs(Incidence)*.009f));
            const FVector3f Flow=bHair?Air:Air*.34f+Pressure;
            const FVector3f Accel=Gravity*(P.bFitted?.39f:1.f)+Flow*P.Drag+Follow*Damping+(P.Goal-P.Position)*Spring;
            P.Velocity=(P.Velocity+Accel*H).GetClampedToMaxSize(1350.f);
            P.Position+=P.Velocity*H;
        }
        for (auto& Link:Net.Threads)
        {
            Link.Lambda=0.f;
            const float Animated=(Net.Points[Link.A].Goal-Net.Points[Link.B].Goal).Size();
            Link.Span=bHair?Animated:FMath::Lerp(Animated,FMath::Clamp(Link.Length,.9f*Animated,1.12f*Animated),.55f);
        }
        if (!bHair && (!Step || bFastMotion)) { Net.BuildContacts(Net.SelfRadius); }
        const int32 Iterations=bFastMotion?6:4;
        for (int32 Pass=0;Pass<Iterations;++Pass)
        {
            Net.ProjectThreads(InvH2,Pass);
            if (!bHair && Pass>=Iterations-2) { Net.Separate(Net.SelfRadius); }
            if (Pass!=0 && Pass!=Iterations-1 && Pass!=Iterations/2) { continue; }
            for (auto& P:Net.Points)
            {
                if (P.Mobility<=0.f)
                {
                    continue;
                }
                for (const auto& Cap:Contacts)
                {
                    const float Along=FMath::Clamp(FVector3f::DotProduct(P.Position-Cap.Start,Cap.Axis)*Cap.InvSquare,0.f,1.f);
                    const FVector3f Nearest=Cap.Start+Cap.Axis*Along;
                    const FVector3f Axis=P.Position-Nearest;
                    const float Distance2=Axis.SizeSquared();
                    const float Radius=FMath::Lerp(Cap.R0,Cap.R1,Along)+(bHair?.85f:Net.CollisionThickness);
                    if (Pass==0 && Cap.bFast && Distance2<625.f)
                    {
                        const FVector3f Motion=(Cap.End-Cap.From+(Cap.Span-Cap.Past)*Along)/float(Steps);
                        const FVector3f Prior=P.Start-Nearest+Motion;
                        const FVector3f Sweep=Axis-Prior;
                        const float Square=Sweep.SizeSquared();
                        if (Square>.15f)
                        {
                            const float T=FMath::Clamp(-Prior.Dot(Sweep)/Square,0.f,1.f);
                            const FVector3f Closest=Prior+Sweep*T;
                            if (T<1.f && Closest.SizeSquared()<Radius*Radius && Prior.Dot(Axis)<Radius*Radius)
                            {
                                const FVector3f N=Prior.GetSafeNormal();
                                P.Position+=N*FMath::Clamp(Radius-N.Dot(Axis),0.f,2.2f*Radius);
                                continue;
                            }
                        }
                    }
                    if (Distance2<Radius*Radius)
                    {
                        const FVector3f N=Distance2>.00001f?Axis*FMath::InvSqrt(Distance2):P.Facing;
                        P.Position=Nearest+N*Radius;
                    }
                }
                if (bHair && P.bFitted)
                {
                    const float Inset=FVector3f::DotProduct(P.Position-P.Goal,P.Facing);
                    P.Position+=P.Facing*FMath::Max(0.f,-.065f-Inset);
                }
                P.Position=P.Goal+(P.Position-P.Goal).GetClampedToMaxSize(P.Radius);
            }
        }
        for (auto& P:Net.Points)
        {
            if (bHair && P.Rest.Z<108.f && P.Mobility>0.f)
            {
                const auto& Dress=Clothes[int32(bUniform)];
                const auto& Panel=Dress.Panels[0];
                float Best=64.f;
                int32 Row=0,Col=0;
                for (int32 Y=0;Y<Panel.Rows;++Y)
                {
                    for (int32 X=0;X<Panel.Columns;++X)
                    {
                        const float Score=(P.Position-Dress.Points[Panel.At(Y,X)].Position).SizeSquared();
                        if (Score<Best)
                        {
                            Best=Score;
                            Row=Y;
                            Col=X;
                        }
                    }
                }
                if (Best<64.f)
                {
                    auto Skirt=[&](int32 Y,int32 X) { return Dress.Points[Panel.At(Y,X)].Position; };
                    const FVector3f Tangent=Skirt(Row,Col+1)-Skirt(Row,Col-1);
                    const FVector3f Down=Skirt(Row+1,Col)-Skirt(Row-1,Col);
                    const FVector3f Out=FVector3f::CrossProduct(Tangent,Down).GetSafeNormal();
                    const float Gap=FVector3f::DotProduct(P.Position-Skirt(Row,Col),Out);
                    P.Position+=Out*FMath::Clamp(1.6f-Gap,0.f,2.f);
                    P.Position=P.Goal+(P.Position-P.Goal).GetClampedToMaxSize(P.Radius);
                }
            }
            if (P.Position.ContainsNaN() || (P.Position-P.Goal).SizeSquared()>FMath::Square(P.Radius+2.5f))
            {
                P.Position=P.Start=P.Goal;
            }
            P.Velocity=((P.Position-P.Start)/H).GetClampedToMaxSize(bHair?1100.f:860.f);
        }
    }
    if (!bHair && Steps)
    {
        for (int32 Iter=0;Iter<6;++Iter)
        {
            bool bStretched=false;
            for (int32 Id=0;Id<Net.Threads.Num();++Id)
            {
                const auto& Link=Net.Threads[(Iter&1)?Net.Threads.Num()-1-Id:Id];
                if (Link.Compliance>.00002f) { continue; }
                auto& A=Net.Points[Link.A];
                auto& B=Net.Points[Link.B];
                const auto Edge=B.Position-A.Position;
                const float Bound=1.14f*Link.Span;
                if (Edge.SizeSquared()<=Bound*Bound || A.Mobility+B.Mobility<.0001f) { continue; }
                const auto Correction=Edge*((1.f-Bound/Edge.Size())/(A.Mobility+B.Mobility));
                A.Position=A.Goal+(A.Position-A.Goal+Correction*A.Mobility).GetClampedToMaxSize(A.Radius);
                B.Position=B.Goal+(B.Position-B.Goal-Correction*B.Mobility).GetClampedToMaxSize(B.Radius);
                bStretched=true;
            }
            if (!bStretched) { break; }
            if (!Net.Pairs.IsEmpty() && Iter>=3)
            {
                Net.Separate(Net.SelfRadius*.68f);
                for (auto& P:Net.Points)
                {
                    P.Position=P.Goal+(P.Position-P.Goal).GetClampedToMaxSize(P.Radius);
                }
            }
        }
        for (auto& P:Net.Points)
        {
            P.Velocity=((P.Position-P.Start)/H).GetClampedToMaxSize(860.f);
        }
    }
    Net.UpdateNormals();

}

void FAnzuRig::FDrape::ProjectThreads(float InvH2,int32 Pass)
{
    for (int32 K=0;K<Threads.Num();++K)
    {
        auto& Link=Threads[(Pass&1)?Threads.Num()-1-K:K];
        auto& A=Points[Link.A];
        auto& B=Points[Link.B];
        const FVector3f Axis=B.Position-A.Position;
        const float Length=Axis.Size();
        if (Length<.0001f || A.Mobility+B.Mobility<=0.f)
        {
            continue;
        }
        const float Alpha=Link.Compliance*InvH2;
        const float Delta=(Link.Span-Length-Alpha*Link.Lambda)/(A.Mobility+B.Mobility+Alpha);
        Link.Lambda+=Delta;
        const FVector3f Correction=Axis*(Delta/Length);
        A.Position-=Correction*A.Mobility;
        B.Position+=Correction*B.Mobility;
    }
}

void FAnzuRig::FDrape::UpdateNormals()
{
    for (auto& P:Points)
    {
        P.Offset=P.Position-P.Goal;
    }
    for (const auto& Panel:Panels)
    {
        for (int32 Y=0;Y<Panel.Rows;++Y)
        {
            for (int32 X=0;X<Panel.Columns;++X)
            {
                auto& P=Points[Panel.At(Y,X)];
                const auto& L=Points[Panel.At(Y,X-1)];
                const auto& R=Points[Panel.At(Y,X+1)];
                const auto& U=Points[Panel.At(Y-1,X)];
                const auto& D=Points[Panel.At(Y+1,X)];
                const FVector3f Before=FVector3f::CrossProduct(R.Goal-L.Goal,D.Goal-U.Goal).GetSafeNormal();
                const FVector3f After=FVector3f::CrossProduct(R.Position-L.Position,D.Position-U.Position).GetSafeNormal();
                P.Turn=FVector3f::CrossProduct(Before,After).GetClampedToMaxSize(.68f);
            }
        }
    }
}

void FAnzuRig::SeparateHair(bool bUniform,float Dt,float Squat)
{
    const int32 HairId=Pieces.IndexOfByPredicate([](const FPiece& Part){ return Part.Tag==4; });
    auto& Locks=Pieces[HairId];
    const auto& Hip=Joints[4];
    const FVector3f Back=Hip.Rotation.GetForwardVector();
    const FQuat4f WorldToHip=Hip.Rotation.Inverse();
    auto Local=[&](const FVector& P) { return WorldToHip.RotateVector(FVector3f(P)-Hip.Position); };

    // The bow and skirt are animated by different bones. Sample the finished surfaces
    // in a pelvis-relative grid so leaning, jumping and outfit changes share the same fit.
    constexpr float Pitch=2.25f;
    constexpr int32 Count=BackRows*BackCols;
    float Rear[Count]={},Lift[Count]={};
    auto Cell=[](const FVector3f& P,float& U,float& V)
    {
        U=FMath::Clamp(P.Y/Pitch+17.f,0.f,BackCols-1.001f);
        V=FMath::Clamp(P.Z/Pitch+23.f,0.f,BackRows-1.001f);
        const int32 I=int32(U),J=int32(V);
        U-=I;
        V-=J;
        return J*BackCols+I;
    };
    auto Spread=[](float* Field,float Slope)
    {
        for (int32 J=0;J<BackRows;++J)
        {
            float* Row=Field+J*BackCols;
            for (int32 I=1;I<BackCols;++I) Row[I]=FMath::Max(Row[I],Row[I-1]-Slope);
            for (int32 I=BackCols-2;I>=0;--I) Row[I]=FMath::Max(Row[I],Row[I+1]-Slope);
        }
        for (int32 I=BackCols;I<Count;++I) Field[I]=FMath::Max(Field[I],Field[I-BackCols]-Slope);
        for (int32 I=Count-BackCols-1;I>=0;--I) Field[I]=FMath::Max(Field[I],Field[I+BackCols]-Slope);
    };
    auto Sample=[](const float* Grid,int32 K,float U,float V)
    {
        return FMath::Lerp(FMath::Lerp(Grid[K],Grid[K+1],U),FMath::Lerp(Grid[K+BackCols],Grid[K+BackCols+1],U),V);
    };
    for (const auto& Part:Pieces)
    {
        if (Part.bAnriModel) continue;
        if (bUniform?(Part.Tag!=23 && Part.Tag!=22):(Part.Tag!=8 && Part.Tag!=15)) continue;
        const bool bKnot=Part.Tag==15;
        const int32 Step=bKnot || bUniform || Part.bCompact?1:4;
        for (int32 I=0;I<Part.P.Num();I+=Step)
        {
            if (Part.Tag==8 || Part.Tag==22)
            {
                const auto& Panels=Clothes[int32(bUniform)].Panels;
                const int32 SampleId=Part.Original(I);
                if (Part.Weave[SampleId].A>=Panels[1].First && Part.Weave[SampleId].A<Panels[3].First) continue;
            }
            const FVector3f P=Local(Part.P[I]);
            if (P.X<4.f || P.Z>32.f || P.Z< -49.f || FMath::Abs(P.Y)>36.f) continue;
            float U,V;
            const int32 K=Cell(P,U,V);
            const float Extent=P.X+(bKnot?1.85f:1.15f);
            for (int32 Offset:{0,1,BackCols,BackCols+1}) Rear[K+Offset]=FMath::Max(Rear[K+Offset],Extent);
        }
    }
    Spread(Rear,1.8f);
    // Never split a triangle at the pelvis plane. The rear sheet has its
    // own section, so a slightly negative X still belongs to the same lock.
    for (const FVector& Vertex:Locks.P)
    {
        const FVector3f P=Local(Vertex);
        if (P.Z>38.f || P.X<=-14.f) continue;
        float U,V;
        const int32 K=Cell(P,U,V);
        const float Surface=Sample(Rear,K,U,V);
        if (Surface<=.01f) continue;
        const float Gap=FMath::Min(Surface-P.X,22.f)*FMath::SmoothStep(-14.f,-3.f,P.X);
        if (Gap<=0.f) continue;
        for (int32 Offset:{0,1,BackCols,BackCols+1}) Lift[K+Offset]=FMath::Max(Lift[K+Offset],Gap);
    }
    // Adjacent strands move as a layer. Separate immediately, relax gradually.
    Spread(Lift,1.25f-.56f*Squat);
    if (Squat>0.f)
    {
        float Relax[Count];
        for (int32 Iter=0;Iter<6;++Iter)
        {
            FMemory::Memcpy(Relax,Lift,sizeof(Lift));
            for (int32 K=BackCols;K<Count-BackCols;++K)
            {
                if (K%BackCols==0 || K%BackCols==BackCols-1) continue;
                const float Mean=.25f*(Relax[K-1]+Relax[K+1]+Relax[K-BackCols]+Relax[K+BackCols]);
                Lift[K]=FMath::Lerp(Relax[K],Mean,.75f*Squat);
            }
        }
    }
    const float Decay=FMath::Exp(-18.f*Dt);
    for (int32 K=0;K<Count;++K) HairLift[K]=FMath::Max(Lift[K],HairLift[K]*Decay);
    const FVector3f Side=Hip.Rotation.GetRightVector(),Up=Hip.Rotation.GetUpVector();
    for (int32 I=0;I<Locks.P.Num();++I)
    {
        const FVector3f P=Local(Locks.P[I]);
        if (P.Z>38.f || P.X<=-14.f) continue;
        float U,V;
        const int32 K=Cell(P,U,V);
        const float Fade=FMath::SmoothStep(-14.f,-3.f,P.X);
        const float T=Fade*(1.f-FMath::SmoothStep(15.f+6.f*(1.f-Squat),38.f,P.Z));
        const float Push=Sample(HairLift,K,U,V)*T;
        if (Push<=.001f) continue;
        Locks.P[I]+=FVector(Back*Push);
        const float SlopeY=FMath::Lerp(HairLift[K+1]-HairLift[K],HairLift[K+BackCols+1]-HairLift[K+BackCols],V);
        const float SlopeZ=FMath::Lerp(HairLift[K+BackCols]-HairLift[K],HairLift[K+BackCols+1]-HairLift[K+1],U);
        const FVector3f N(Locks.N[I]);
        Locks.N[I]=FVector((N-(Side*SlopeY+Up*SlopeZ)*(N.Dot(Back)*T/Pitch)).GetSafeNormal());
    }
    if (Driver && Driver->Car().Kind==EAnzuVehicle::Chair)
    {
        const double Seated=FMath::SmoothStep(.12,.85,double(DriveBlend));
        for (int32 I=0;I<Locks.P.Num();++I)
        {
            auto& P=Locks.P[I];
            const double Depth=FMath::SmoothStep(0.,22.,137.-P.Z);
            const double End=FMath::SmoothStep(0.,39.,119.-P.Z);
            const double Over=FMath::SmoothStep(0.,20.,129.-P.Z);
            const double Curve=5.+21.*Depth+12.4*End;
            const double Delta=Curve-P.X;
            const double Offset=(Delta+FMath::Sqrt(Delta*Delta+5.))*Seated*.5;
            const double ChairLift=Seated*(3.2*Over+9.2*End);
            const double Narrow=FMath::Max(0.,FMath::Abs(P.Y)-13.);
            P.Y-=FMath::Sign(P.Y)*Narrow*.774*Seated*FMath::SmoothStep(.0,10.,132.-P.Z);
            P.X+=Offset+Seated*End*Driver->BoostEffect()*7.;
            P.Z+=ChairLift+Seated*End*Driver->BoostEffect()*5.;
        }
    }
    SubmitSection(HairId,{});
}
