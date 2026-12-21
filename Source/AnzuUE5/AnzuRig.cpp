#include "AnzuRig.h"
#include "AnzuDrive.h"
#include "Misc/CommandLine.h"
#include "AnimeCharacterLighting.h"
#include "AnzuVending.h"
#include "AnzuContact.h"
#include "AnzuPair.h"
#include "AnzuDistrict.h"
#include "AnzuRest.h"
#include "Async/ParallelFor.h"
#include "Serialization/MemoryReader.h"
#include "Materials/MaterialInterface.h"

namespace
{
    bool IsSchoolGarment(int32 Outfit,int32 Tag)
    {
        return Outfit==1 && Tag>=21 && Tag<=27;
    }

    void ShapeLipProfile(AnzuData::FShape& Face)
    {
        constexpr float Projection=.155f;
        constexpr float Width=1.18f;
        constexpr float Height=.53f;
        for (int32 I=0;I<Face.Count;++I)
        {
            auto& V=Face.Vertices[I];
            // Keep the ink line on the warm brown portion of the lip swatch.
            // Its old outermost texels flashed scarlet on the open corners.
            if (V.U>.21f && V.U<.27f && V.V>.033f && V.V<.066f &&
                V.Z<-.075f && FMath::Abs(V.X)<.028f && V.Y>1.32f && V.Y<1.36f)
                V.U=.239f+.39f*(V.U-.239f);
            const float X=V.X*100.f;
            const float Z=V.Y*100.f-134.32f-.09f*X*X;
            const float Depth=-V.Z*100.f;
            if (Depth<=8.25f || FMath::Abs(X)>2.8f || FMath::Abs(Z)>1.7f) { continue; }
            const float T=FMath::Clamp((Depth-8.25f)/.46f,0.f,1.f);
            const float Arc=Projection*FMath::Exp(-FMath::Square(X/Width)-FMath::Square(Z/Height));
            const float Lift=Arc*T*T*(3.f-2.f*T);
            const float SlopeZ=-2.f*Z*Lift/(Height*Height);
            const float SlopeX=-2.f*X*Lift/(Width*Width)-.18f*X*SlopeZ;
            const float Scale=1.f+Arc*6.f*T*(1.f-T)/.46f;
            const FVector3f N=FVector3f(Scale*V.Nx+SlopeX*V.Nz,Scale*V.Ny+SlopeZ*V.Nz,V.Nz).GetSafeNormal();
            V.Z-=Lift*.01f;
            V.Nx=N.X;
            V.Ny=N.Y;
            V.Nz=N.Z;
        }
    }

    // Apply the expression after the vowel shapes. Both residents have the
    // same jaw pivots but different topology. Remap in face space so that
    // teeth, lip liner, tongue and cheek vertices cannot pull apart at a seam.
    void OpenSmile(FVector3f& P,FVector3f& N,float Weight)
    {
        if (P.X>-4.6f || FMath::Abs(P.Y)>3.8f || FMath::Abs(P.Z-134.21f)>2.67f) return;
        const float Wear=Weight*(1.f-FMath::SmoothStep(1.54f,3.8f,FMath::Abs(P.Y)))*
            (1.f-FMath::SmoothStep(1.06f,2.67f,FMath::Abs(P.Z-134.21f)))*
            FMath::SmoothStep(4.6f,6.14f,-P.X);
        const float U=FMath::Min(1.15f,FMath::Abs(P.Y)/1.43f);
        const float Edge=U*U;
        const float Hinge=134.02f+.15f*Edge;
        // Shallow top lip, round lower arc, lifted and tapered outer points.
        const float Vertical=1.f-Wear*(.306f+.089f*Edge);
        const float Horizontal=1.f+.099f*Wear;
        P.Z=Hinge+(P.Z-Hinge)*Vertical+Wear*(.189f*Edge+.061f*Edge*Edge);
        P.Y*=Horizontal;
        P.X+=Wear*(.042f*Edge-.049f);
        N.Y/=Horizontal;
        N.Z/=Vertical;
        N.Normalize();
    }

    struct FCalfSection
    {
        float Height,Width,Depth,Center,Back,KeyWidth,KeyDepth,KeyCenter,KeyBack;
    };

    constexpr FCalfSection AnzLegDeforme[]={
        {14,4.22f,5.52f,5.60f,.39f,4.22f,5.52f,5.60f,.39f},
        {18,5.36f,6.25f,6.10f,.96f,4.86f,5.71f,5.94f,1.05f},
        {22,6.49f,7.27f,6.53f,1.37f,5.52f,6.41f,6.16f,1.53f},
        {26,7.56f,8.16f,6.91f,1.71f,6.13f,7.13f,6.34f,1.88f},
        {28,7.95f,8.56f,7.04f,1.86f,6.45f,7.51f,6.44f,2.02f},
        {31,8.54f,9.14f,7.24f,2.03f,6.94f,8.02f,6.60f,2.19f},
        {34,8.81f,9.63f,7.33f,2.14f,7.19f,8.43f,6.69f,2.27f},
        {37,8.95f,9.94f,7.37f,2.16f,7.34f,8.64f,6.76f,2.20f},
        {40,8.62f,10.06f,7.26f,2.09f,7.26f,8.77f,6.78f,2.03f},
        {43,8.01f,10.04f,7.08f,1.86f,7.12f,8.91f,6.77f,1.74f},
        {46,7.20f,9.69f,6.86f,1.23f,6.86f,9.21f,6.74f,1.14f},
        {49,6.62f,9.85f,6.68f,-.01f,6.57f,9.77f,6.66f,-.03f},
        {51,6.69f,9.54f,6.62f,-.59f,6.69f,9.54f,6.62f,-.59f}
    };

    void FitCalfProfile(AnzuData::FShape& Shape,bool bHeels)
    {
        for (int32 I=0;I<Shape.Count;++I)
        {
            auto& V=Shape.Vertices[I];
            if (V.Y>.54f) continue;
            const FVector3f Flat=bHeels && Shape.MorphCount==1?Shape.Morphs[I]:FVector3f::ZeroVector;
            const float H=(V.Y+Flat.Y)*100.f;
            if (H<=14.f || H>=51.f) continue;
            int32 Row=1;
            while (H>AnzLegDeforme[Row].Height) ++Row;
            const auto& A=AnzLegDeforme[Row-1];
            const auto& B=AnzLegDeforme[Row];
            const float T=(H-A.Height)/(B.Height-A.Height);
            const float W=.72f*FMath::SmoothStep(14.f,24.f,H);
            const float Side=V.X>0.f?1.f:-1.f;
            const float X=(V.X+Flat.X)*100.f*Side,Z=(V.Z+Flat.Z)*100.f;
            const float SX=FMath::Lerp(A.KeyWidth/A.Width,B.KeyWidth/B.Width,T)-1.f;
            const float SZ=FMath::Lerp(A.KeyDepth/A.Depth,B.KeyDepth/B.Depth,T)-1.f;
            const float DX=FMath::Lerp(A.KeyCenter-A.Center,B.KeyCenter-B.Center,T);
            const float DZ=FMath::Lerp(A.KeyBack-A.Back,B.KeyBack-B.Back,T);
            V.X+=.01f*Side*W*(DX+(X-FMath::Lerp(A.Center,B.Center,T))*SX);
            V.Z+=.01f*W*(DZ+(Z-FMath::Lerp(A.Back,B.Back,T))*SZ);
            const FVector3f N=FVector3f(V.Nx/(1.f+W*SX),V.Ny,V.Nz/(1.f+W*SZ)).GetSafeNormal();
            V.Nx=N.X;
            V.Ny=N.Y;
            V.Nz=N.Z;
        }
    }
}

void FAnzuRig::SetAnri(bool bEnable)
{
    if (bEnable==bAnri) { return; }
    bAnri=bEnable;
    Hair.bReady=TwinHair.bReady=false;
    Clothes[0].bReady=Clothes[1].bReady=false;
    FMemory::Memzero(HairLift);
    for (auto& Foot:Move.Feet) { Foot.bFixed=false; }
}

void FAnzuRig::Initialize(UProceduralMeshComponent* Target,AAnzuDistrict* Map,const AnzuData::FObject& Scene)
{
    using namespace AnzuData;
    Body=Target;
    if (FAnimeCharacterLighting::Enabled()) Target->SetLightingChannels(true,true,false);
    Target->ShadowCacheInvalidationBehavior=EShadowCacheInvalidationBehavior::Always;
    Target->SetCastContactShadow(false);
    for (auto& Value:Scene->GetArrayField(TEXT("bones")))
    {
        auto Bone=Value->AsObject();
        auto& Joint=Joints.AddDefaulted_GetRef();
        Joint.Parent=Bone->GetIntegerField(TEXT("parent"));
        Joint.Last=Joints.Num()-1;
        Joint.Local=FVector3f(Point(Bone->GetObjectField(TEXT("offset"))));
        Joint.Rest=Joint.Local+(Joint.Parent<0?FVector3f::ZeroVector:Joints[Joint.Parent].Rest);
    }
    for (int32 I=Joints.Num()-1;I>=0;--I)
    {
        const int32 P=Joints[I].Parent;
        if (P>=0) { Joints[P].Last=FMath::Max(Joints[P].Last,Joints[I].Last); }
    }
    Stride=8+4*Joints.Num()+Scene->GetArrayField(TEXT("expressions")).Num();
    auto Library=Read(TEXT("Motion/clips.json"));
    for (auto& Value:Library->GetArrayField(TEXT("clips")))
    {
        auto Clip=Value->AsObject();
        const FString ClipName=Clip->GetStringField(TEXT("name"));
        auto& Take=Actions.Add(FName(*ClipName));
        Take.Frames=Clip->GetIntegerField(TEXT("frames"));
        Take.Seconds=Clip->GetNumberField(TEXT("seconds"));
        const bool bIdleFamily=ClipName==TEXT("idle") || ClipName.StartsWith(TEXT("mood")) ||
            (ClipName.StartsWith(TEXT("pose")) && ClipName.Len()==5) ||
            ClipName==TEXT("lie") || ClipName==TEXT("read");
        if (bIdleFamily && Take.Seconds>3.f) { Take.BodyPeriod=2.52f; }
        else if (ClipName==TEXT("sit") || ClipName==TEXT("crouch")) { Take.BodyPeriod=Take.Seconds*.76f; }
        TArray<uint8> Bytes;
        const FString Path=Root()/TEXT("Motion")/(Clip->GetStringField(TEXT("file"))+TEXT(".bin"));
        if (!FFileHelper::LoadFileToArray(Bytes,*Path) || Bytes.Num()!=Take.Frames*Stride*4)
        {
            UE_LOG(LogTemp,Fatal,TEXT("Invalid motion %s"),*Path);
        }
        Take.Values.SetNumUninitialized(Take.Frames*Stride);
        FMemory::Memcpy(Take.Values.GetData(),Bytes.GetData(),Bytes.Num());
    }
    auto AddPiece=[this,Target,Map](const AnzuData::FObject& N,const AnzuData::FObject& Mesh,bool bNewModel)
    {
        const int32 Index=Pieces.AddDefaulted();
        auto& Piece=Pieces[Index];
        Piece.bAnriModel=bNewModel;
        auto& S=Piece.Shape;
        S.Load(Mesh);
        Piece.Outfit=N->GetIntegerField(TEXT("outfit"));
        Piece.Tag=N->GetIntegerField(TEXT("tag"));
        if (Piece.Tag==2) { ShapeLipProfile(S); }
        if (Piece.Tag==1 && !FParse::Param(FCommandLine::Get(),TEXT("OriginalNeck")))
        {
            for (int32 I=0;I<S.Count;++I)
            {
                auto& V=S.Vertices[I];
                if (V.Y<1.30f || S.Skin[I].Joint[0]!=128) continue;
                const float Top=FMath::SmoothStep(.48f,.99f,S.Skin[I].Weight[0]);
                const float Throat=1.f-FMath::SmoothStep(-.025f,.024f,V.Z);
                V.Y+=Top*(.0046f+.0047f*Throat);
            }
        }
        if (Piece.Tag==1 || Piece.Tag==12 || Piece.Tag==25)
        {
            FitCalfProfile(S,bNewModel && Piece.Outfit==0);
        }
        if (bNewModel && Piece.Outfit==0)
        {
            const FString Panel=N->GetStringField(TEXT("label"));
            if (Panel==TEXT("OL.01b")) Piece.OfficeGap=.33f;
            else if (Panel==TEXT("OL.03")) Piece.OfficeGap=.41f;
            else if (Panel==TEXT("OL.04")) Piece.OfficeGap=.26f;
            else if (Panel==TEXT("OL.05")) Piece.OfficeGap=.49f;
            else if (Panel==TEXT("OL.06")) Piece.OfficeGap=.61f;
            else if (Panel==TEXT("OL.08")) Piece.OfficeGap=.56f;
        }
        if (N->HasField(TEXT("correctives")))
        {
            for (const auto& Code:N->GetArrayField(TEXT("correctives")))
                Piece.Correctives.Add(int32(Code->AsNumber()));
        }
        if (bNewModel && Piece.Tag==1 && Piece.Outfit<0 && N->GetStringField(TEXT("label"))!=TEXT("torso"))
        {
            Piece.Outfit=1;
        }
        TArray<int32> Indices;
        const FString Label=N->GetStringField(TEXT("label"));
        if (Piece.Tag==1 && Piece.Outfit!=0 && (Label==TEXT("AnzBodyArms") || Label==TEXT("arms")))
        {
            auto UnderSleeve=[](const FSourceVertex& V)
            {
                const float Side=FMath::Abs(V.X);
                // Keep the wrist and hand, cull the covered forearm through
                // the final pre-cuff ring even at full elbow flexion.
                return Side>.155f && Side<.394f;
            };
            Indices.Reserve(S.IndexCount);
            for (int32 K=0;K<S.IndexCount;K+=3)
            {
                if (UnderSleeve(S.Vertices[S.Indices[K]]) && UnderSleeve(S.Vertices[S.Indices[K+1]]) &&
                    UnderSleeve(S.Vertices[S.Indices[K+2]]))
                {
                    continue;
                }
                Indices.Append(S.Indices+K,3);
            }
        }
        else
        {
            Indices.Append(S.Indices,S.IndexCount);
        }
        if (Indices.Num()!=S.IndexCount) { Piece.FullIndices=Indices; }
        // Cache the toe and heel support distances of each shoe relative to its ankle.
        if (Piece.Tag==14 || Piece.Tag==26)
        {
            for (int32 Press=0;Press<2;++Press)
            {
                const FQuat SoleTilt(FVector::RightVector,FAnzuDrive::ShoePitch(Press));
                for (int32 I=0;I<S.Count;++I)
                {
                    const FVector Point=S.Vertices[I].Position();
                    if (Point.Y>=0.) { continue; }
                    const FVector P=SoleTilt.RotateVector(Point-FVector(Joints[11].Rest));
                    Piece.Sole[Press].X=FMath::Max(Piece.Sole[Press].X,-P.X);
                    Piece.Sole[Press].Y=FMath::Max(Piece.Sole[Press].Y,-P.Z);
                }
            }
        }
        BindSection(Index,Indices);
        if (bNewModel && N->HasField(TEXT("material")))
        {
            FString Name=N->GetStringField(TEXT("material"));
            if (Name==TEXT("M_Solid_V_Poplin")) Name=TEXT("OfficePoplin");
            if (Name==TEXT("M_Solid_V_Twill")) Name=TEXT("OfficeTwill");
            const FString Path=FString::Printf(TEXT("/Game/Anzu/Materials/%s.%s"),*Name,*Name);
            Target->SetMaterial(Index,LoadObject<UMaterialInterface>(nullptr,*Path));
        }
        else
        {
            Target->SetMaterial(Index,Map->MaterialAt(N->GetIntegerField(TEXT("mat"))));
        }
        if (FAnimeCharacterLighting::Enabled()) FAnimeCharacterLighting::Bind(Target,Index);
    };
    const auto& Meshes=Scene->GetArrayField(TEXT("meshes"));
    for (const auto& Value:Scene->GetArrayField(TEXT("nodes")))
    {
        const auto N=Value->AsObject();
        const int32 Id=N->GetIntegerField(TEXT("mesh"));
        if (Id>=0 && N->GetStringField(TEXT("group"))==TEXT("Avatar"))
        {
            AddPiece(N,Meshes[Id]->AsObject(),false);
        }
    }
    const auto Anri=Read(TEXT("Anri/character.json"));
    for (const auto& Value:Anri->GetArrayField(TEXT("pieces")))
    {
        const auto Part=Value->AsObject();
        if (IsSchoolGarment(Part->GetIntegerField(TEXT("outfit")),Part->GetIntegerField(TEXT("tag")))) continue;
        AddPiece(Part,Part,true);
    }
    const auto Office=Read(TEXT("Anri/Office/outfit.json"));
    for (const auto& Value:Office->GetArrayField(TEXT("pieces")))
    {
        AddPiece(Value->AsObject(),Value->AsObject(),true);
    }
    for (const auto& Value:Anri->GetArrayField(TEXT("points")))
    {
        const int32 Id=TwinHair.Points.AddDefaulted();
        const int32 Link=Id%11;
        auto& Node=TwinHair.Points[Id];
        Node.Rest=FVector3f(Point(Value->AsObject()));
        Node.Bone=128;
        const float T=Link*.1f;
        Node.Mobility=FMath::Sqrt(T);
        Node.Radius=18.f*T;
        Node.Drag=2.85f;
        Node.Spring=FMath::Lerp(465.f,132.f,T);
        if (Link>0) { TwinHair.Join(Id-1,Id,.0000008f); }
        if (Link>1) { TwinHair.Join(Id-2,Id,.00017f); }
        if (Link<10) { TwinBones.AddDefaulted_GetRef().Rest=Node.Rest; }
    }
    if (Anri->HasField(TEXT("hairGuides")))
    {
        for (const auto& Value:Anri->GetArrayField(TEXT("hairGuides")))
        {
            const auto& Guide=Value->AsObject();
            const auto& Path=Guide->GetArrayField(TEXT("points"));
            const int32 Partner=Guide->GetIntegerField(TEXT("partner"));
            const bool bEdge=Partner>=0;
            const float TipSpring=float(Guide->GetNumberField(TEXT("spring")));
            const float ReachLimit=float(Guide->GetNumberField(TEXT("radius")));
            const float AirDrag=float(Guide->GetNumberField(TEXT("drag")));
            for (int32 Link=0;Link<Path.Num();++Link)
            {
                const int32 Id=TwinHair.Points.AddDefaulted();
                auto& Node=TwinHair.Points[Id];
                Node.Rest=FVector3f(Point(Path[Link]->AsObject()));
                Node.Bone=128;
                const float T=float(Link)/(Path.Num()-1);
                Node.Mobility=FMath::Sqrt(T);
                Node.bFitted=!bEdge;
                Node.Radius=ReachLimit*T;
                Node.Drag=AirDrag*(.74f+.26f*T);
                Node.Spring=FMath::Lerp(bEdge?388.f:TipSpring*1.58f,TipSpring,T);
                if (Link>0) TwinHair.Join(Id-1,Id,.0000008f);
                if (Link>1) TwinHair.Join(Id-2,Id,bEdge?.00023f:.00038f);
                if (bEdge && Link>0) TwinHair.Join(Partner+Link,Id,.00014f+.00063f*T);
                if (Link+1<Path.Num()) TwinBones.AddDefaulted_GetRef().Rest=Node.Rest;
            }
        }
    }
    for (auto& Part:Pieces)
    {
        if (Part.Tag==22 && Part.Outfit==1)
        {
            Part.Uniform=MakeShared<FUniformBinding>();
            BindUniform(Part);
        }
    }
    Tailor();

    TArray<uint8> Packed;
    FFileHelper::LoadFileToArray(Packed,*(Root()/TEXT("GarmentLODs.bin")));
    FMemoryReader LOD(Packed);
    while (!LOD.AtEnd())
    {
        int32 Tag,Count,Rows,Triangles;
        LOD << Tag << Count << Rows << Triangles;
        auto* Cut=Pieces.FindByPredicate([=](const FPiece& P){return P.Outfit==0 && P.Tag==Tag && P.Shape.Count==Count;});
        if (!Cut) break;
        Cut->Rows.SetNumUninitialized(Rows);
        Cut->Triangles.SetNumUninitialized(Triangles);
        LOD.Serialize(Cut->Rows.GetData(),4*Rows);
        LOD.Serialize(Cut->Triangles.GetData(),4*Triangles);
    }
    Pose(TEXT("idle"),0,false,false);
}

void FAnzuRig::BindSection(int32 Index,const TArray<int32>& Indices)
{
    auto& Piece=Pieces[Index];
    const auto& S=Piece.Shape;
    const int32 Size=Piece.bCompact?Piece.Rows.Num():S.Count;
    Piece.LastFrame=MAX_uint64;
    Piece.P.Reset(Size);
    Piece.N.Reset(Size);
    TArray<FColor> Colors;
    TArray<FVector2D> UVs,CutXY,CutZ,Knit;
    const bool bFabric=Piece.Outfit>=0 && ((Piece.Tag>=6 && Piece.Tag<=10) || Piece.Tag==12 ||
        Piece.Tag==15 || (Piece.Tag>=21 && Piece.Tag<=25) || Piece.Tag==27);
    for (int32 I=0;I<Size;++I)
    {
        const auto& V=S.Vertices[Piece.Original(I)];
        Piece.P.Add(V.Position());
        Piece.N.Add(V.Normal());
        Colors.Add(FColor(V.R,V.G,V.B,V.A));
        UVs.Add(V.UV());
        if (bFabric)
        {
            CutXY.Emplace(V.Z*100.f,V.X*100.f);
            const bool bTights=Piece.bAnriModel && Piece.Outfit==0 && Piece.Tag==25;
            const bool bKnit=Piece.Tag==12 || Piece.Tag==25;
            const float Front=FMath::Clamp((.55f-V.Z*100.f)/9.45f,-1.f,1.f);
            const float Waist=90.16f-.25f*Front-.37f*Front*Front;
            CutZ.Emplace(V.Y*100.f,bKnit?(bTights?Waist:Piece.Tag==12?76.67f:66.94f)-V.Y*100.f:0.f);
            if (bTights)
            {
                Knit.Emplace(V.U*153.f,(1.f-V.V)*153.f);
            }
            else if (Piece.Tag==25)
            {
                const float Depth=66.94f-100.f*V.Y;
                const float Atlas=(.566f-V.V)*137.f;
                const float Leg=FMath::SmoothStep(.19f,.52f,V.Y);
                Knit.Emplace(V.U*160.f,FMath::Lerp(Atlas,Depth,Leg));
            }
            else if (Piece.Tag==12)
            {
                Knit.Emplace(104.f*V.U,84.f*(1.f-V.V));
            }
        }
    }
    Body->CreateMeshSection(Index,Piece.P,Indices,Piece.N,UVs,CutXY,CutZ,Knit,Colors,TArray<FProcMeshTangent>(),false);
}

void FAnzuRig::SmileLining(int32 Face,float Smile)
{
    // Recessed palate and tongue immediately behind both moving lip loops.
    // The lip edges cut the silhouette. Keep the old cavity for speech,
    // drinking and the closed mouth. Use the resident's own face swatches.
    const int32 Slot=Pieces.Num();
    const bool bCreate=Body->GetNumSections()<=Slot;
    if (Smile<.08f)
    {
        if (!bCreate && Body->IsMeshSectionVisible(Slot)) Body->SetMeshSectionVisible(Slot,false);
        return;
    }
    const auto& Head=Joints[128];
    constexpr int32 Steps=20;
    TArray<FVector> V,N;
    TArray<FVector2D> UV;
    TArray<int32> Tris;
    V.Reserve((Steps+1)*4); N.Reserve((Steps+1)*4);
    for (int32 Layer=0;Layer<2;++Layer)
    {
        for (int32 I=0;I<=Steps;++I)
        {
            const float U=2.f*I/Steps-1.f;
            const float Middle=134.205f-.307f*U*U;
            for (int32 K=0;K<2;++K)
            {
                const float H=Layer?(K?135.08f:Middle):(K?Middle:133.052f);
                const float D=7.984f+.251f*(H-134.2f)-.182f*U*U;
                FVector3f P(-D,U*1.722f,H),Normal(-1.f,.13f*U,.34f);
                OpenSmile(P,Normal,Smile);
                P.X+=.55f*(1.f-Smile);
                V.Emplace(Head.Position+Head.Rotation.RotateVector(P-Head.Rest));
                N.Emplace(Head.Rotation.RotateVector(Normal).GetSafeNormal());
                if (bCreate) UV.Emplace(.881+.003*U,1.-(Layer?.262+.006*K:.208-.013*K));
            }
            if (bCreate && I)
            {
                const int32 A=V.Num()-4;
                Tris.Append({A,A+2,A+1,A+2,A+3,A+1});
            }
        }
    }
    if (bCreate) Body->CreateMeshSection(Slot,V,Tris,N,UV,TArray<FColor>(),{},false);
    else Body->UpdateMeshSection(Slot,V,N,{},TArray<FColor>(),{});
    if (Body->GetMaterial(Slot)!=Body->GetMaterial(Face)) Body->SetMaterial(Slot,Body->GetMaterial(Face));
    if (!Body->IsMeshSectionVisible(Slot)) Body->SetMeshSectionVisible(Slot,true);
}

FVector FAnzuRig::WaterBead(float RadiusAngle,int32 Cuff) const
{
    const FVector Direction(FMath::Cos(RadiusAngle),FMath::Sin(RadiusAngle),0.);
    const FVector Hip=FVector((Joints[5].Position+Joints[9].Position)*.5f);
    const FVector Target=Cuff?FVector(Joints[Cuff].Position):Hip+Direction*23.-FVector(0.,0.,30.);
    FVector DropAt=Target;
    double Best=1.e6;
    for (int32 Id=0;Id<Pieces.Num();++Id)
    {
        const auto& Piece=Pieces[Id];
        const int32 Tag=Piece.Tag;
        const bool bSkirt=Tag==8 || Tag==10 || Tag==15 || Tag==23;
        if (!(bSkirt || (Cuff && ((Tag>=6 && Tag<=9) || Tag==21 || Tag==22 || Tag==27)))) { continue; }
        if (!Body->IsMeshSectionVisible(Id)) { continue; }
        const int32 BeadInterval=FMath::Max(1,Piece.P.Num()/800);
        for (int32 I=0;I<Piece.P.Num();I+=BeadInterval)
        {
            const FVector& P=Piece.P[I];
            if (!Cuff && P.Z>Hip.Z-3.) { continue; }
            const double Score=Cuff?FVector::DistSquared(P,Target):
                FVector::DistSquared2D(P,Target)+13.*(P.Z-Hip.Z);
            if (Score<Best) { Best=Score; DropAt=P; }
        }
    }
    return Body->GetComponentTransform().TransformPosition(DropAt);
}

void FAnzuRig::ClearStaleMotion()
{
    if (!Body.IsValid()) return;
    for (int32 Index=0;Index<Pieces.Num();++Index)
    {
        auto& Piece=Pieces[Index];
        if (Piece.LastFrame==MAX_uint64 || Piece.LastFrame>=GFrameCounter) continue;
        Piece.LastFrame=MAX_uint64;
        const auto* Section=Body->GetProcMeshSection(Index);
        if (!Section || !Section->bSectionVisible || Section->ProcVertexBuffer.Num()!=Piece.P.Num() || Piece.P.IsEmpty()) continue;
        SubmitSection(Index,{});
        Piece.LastFrame=MAX_uint64;
    }
}

void FAnzuRig::SubmitSection(int32 Index,const TArray<FColor>& Colors)
{
    auto& Piece=Pieces[Index];
    if (Piece.Tag==12 || Piece.Tag==25)
    {
        Body->UpdateMeshSection(Index,Piece.P,Piece.N,{},Colors,{});
        return;
    }
    const FProcMeshSection* Old=Body->GetProcMeshSection(Index);
    const int32 Count=Piece.P.Num();
    const bool Continuous=Piece.LastFrame!=MAX_uint64 && Piece.LastFrame+1==GFrameCounter &&
        Old && Old->ProcVertexBuffer.Num()==Count;
    HeightMotionZ.SetNumUninitialized(Count,EAllowShrinking::No);
    MotionXY.SetNumUninitialized(Count,EAllowShrinking::No);
    for (int32 I=0;I<Count;++I)
    {
        FVector Delta=Continuous?Old->ProcVertexBuffer[I].Position-Piece.P[I]:FVector::ZeroVector;
        if (Delta.SizeSquared()>FMath::Square(38.)) Delta=FVector::ZeroVector;
        HeightMotionZ[I]=FVector2D(Piece.Shape.Vertices[Piece.Original(I)].Y*100.f,Delta.Z);
        MotionXY[I]=FVector2D(Delta.X,Delta.Y);
    }
    Body->UpdateMeshSection(Index,Piece.P,Piece.N,{},{},HeightMotionZ,MotionXY,Colors,{});
    Piece.LastFrame=GFrameCounter;
}

namespace
{
    FVector3f OnPigBack(FVector3f Q,bool bRibbon)
    {
        const float Across=FMath::Abs(Q.Y);
        const float Center=1.f-FMath::SmoothStep(19.f,54.f,Across);
        const float Rear=Center*FMath::SmoothStep(37.f,65.f,-Q.X);
        const float Apron=Center*FMath::SmoothStep(14.f,37.f,Q.X);
        if (Rear>0.f)
        {
            const float Hem=FMath::SmoothStep(0.f,80.f,102.f-Q.Z);
            Q.X-=Rear*Hem*10.f;
            const float Fall=91.f+.30f*(Q.X+62.f)+.18f*(Q.Z-67.f);
            Q.Z+=Rear*FMath::Max(0.f,Fall-Q.Z);
        }
        Q.X-=Apron*FMath::Max(0.f,Q.X-16.f)*.81f;
        const FVector3f Axis(FMath::Clamp(Q.X,-32.f,37.f),0.f,56.f);
        const FVector3f Delta=Q-Axis;
        const float Radius=bRibbon?55.f:52.f;
        if (Delta.SizeSquared()<Radius*Radius)
        {
            Q=Axis+Delta.GetSafeNormal()*Radius;
        }
        if (bRibbon)
        {
            Q.X-=FMath::SmoothStep(0.f,23.f,-Q.X)*2.2f;
        }
        return Q;
    }
}

void FAnzuRig::Pose(FName Name,float Dt,bool bUniform,bool bShoeless,int32 Shot,float ShotTime,FAnzuVending* Vend)
{
#if !UE_BUILD_SHIPPING
    static const bool bMeter=FParse::Param(FCommandLine::Get(),TEXT("AnzuPoseStats"));
    static double Times[6]={},Parts[36][4]={};
    static int32 Count=0;
    double Then=FPlatformTime::Seconds();
    auto Meter=[&](int32 Phase,int32 Tag=-1,int32 Size=0)
    {
        if (!bMeter) { return; }
        const double Now=FPlatformTime::Seconds();
        const double Elapsed=(Now-Then)*1000.;
        Times[Phase]+=Elapsed;
        if (Tag>=0 && Tag<36 && Phase>=1 && Phase<=3)
        {
            Parts[Tag][Phase-1]+=Elapsed;
            if (Phase==1) { Parts[Tag][3]+=Size; }
        }
        Then=Now;
    };
#endif
    TGuardValue<float> Seat(Mounted,Shot?0.f:Mounted);
    TGuardValue<float> Climb(Rim,Shot?0.f:Rim);
    if (Shot!=ActiveShot)
    {
        State=NAME_None;
        ActiveShot=Shot;
    }
    const bool bOffice=bAnri && !bUniform;
    const int32 ClothId=int32(bUniform || bOffice);
    if (Name==TEXT("jacks")) { Name=TEXT("pose10"); }
    if (Name==TEXT("ladder") && Rim>.3f) { Name=TEXT("idle"); }
    if (!Shot && Name==TEXT("idle") && !Expression.IsNone() && Rim<=0.f && !Furniture) { Name=Expression; }
    const FName Prior=State;
    if (State!=Name)
    {
        const auto Continuous=[](FName Action)
        {
            return Action==TEXT("idle") || Action==TEXT("walk") || Action==TEXT("run") || Action==TEXT("jump");
        };
        if (!Continuous(State) || !Continuous(Name))
        {
            Clothes[0].bReady=Clothes[1].bReady=Hair.bReady=TwinHair.bReady=false;
            FMemory::Memzero(HairLift);
        }
        State=Name;
        Time=0.f;
    }
    Time=Shot?ShotTime:Time+Dt;
    const bool bStride=Move.bReady && (Name==TEXT("walk") || Name==TEXT("run"));
    const bool bFlying=Name==TEXT("jump") || Name==TEXT("flip");
    const bool bFan=Name==TEXT("noseFan");
    const bool bDance=bFan || Name==TEXT("flowerHands");
    const auto& Take=Actions.FindChecked(bDance?FName(TEXT("idle")):bStride?FName(TEXT("walk")):bFlying?FName(TEXT("jump")):Name);
    // The two locomotion clips have different sample counts. Match their
    // stance centres before interpolating so a speed change keeps the same foot.
    struct FSample
    {
        const float* A;
        const float* B;
        float U;
        float L(int32 I) const { return FMath::Lerp(A[I],B[I],U); }
        FQuat4f Q(int32 I) const
        {
            return FQuat4f::Slerp(FQuat4f(A[I+2],A[I],A[I+1],A[I+3]),FQuat4f(B[I+2],B[I],B[I+1],B[I+3]),U);
        }
    };
    auto Sample=[this](const FTake& Clip,float Frame)
    {
        const int32 First=FMath::FloorToInt(Frame)%Clip.Frames;
        const float* V=Clip.Values.GetData();
        return FSample{V+First*Stride,V+((First+1)%Clip.Frames)*Stride,FMath::Frac(Frame)};
    };
    const float Frame=Shot && Shot!=AnzuPair::Jacks && !bFan?0.f:bStride?(Move.Cycle+.028f)*Take.Frames:
        bFlying?FMath::Clamp(.5f-Move.Vertical/1050.f,0.f,1.f)*(Take.Frames-1):
        FMath::Fmod(Time,Take.Seconds)/Take.Seconds*Take.Frames;
    const FSample ClipSample=Sample(Take,Frame);
    FSample Base=bFan?Sample(Take,0.f):ClipSample;
    FSample Mix=Base;
    float Alpha=bStride?Move.Run:(bFlying && !bAnri)?Move.Tuck:0.f;
    const bool bWrapBody=!Shot && !bFan && Take.BodyPeriod>0.f && Time>=Take.BodyPeriod;
    if (bWrapBody)
    {
        const float Rate=Take.Frames/Take.Seconds;
        const float Phase=FMath::Fmod(Time,Take.BodyPeriod)*Rate;
        const float Tail=Take.BodyPeriod*Rate;
        const float Overlap=Take.Frames-1.f-Tail;
        Base=Sample(Take,Phase);
        if (Phase<Overlap)
        {
            Mix=Sample(Take,Tail+Phase);
            Alpha=1.f-FMath::SmoothStep(0.f,Overlap,Phase);
        }
        else { Mix=Base; }
    }
    else if (Alpha>0.f)
    {
        const auto& Other=Actions.FindChecked(bStride?TEXT("run"):TEXT("flip"));
        Mix=Sample(Other,bStride?(Move.Cycle+.034f)*Other.Frames:
            FMath::Clamp(Move.Flip/.68f,0.f,1.f)*(Other.Frames-1));
    }
    auto L=[&](int32 I){ return FMath::Lerp(Base.L(I),Mix.L(I),Alpha); };
    auto Q=[&](int32 I)
    {
        return Alpha>0.f?FQuat4f::Slerp(Base.Q(I),Mix.Q(I),Alpha):Base.Q(I);
    };
    float Jump=0;
    if (Name==TEXT("hop") && Time>.28f)
    {
        const float Hop=FMath::Min(1.f,FMath::Fmod(Time-.28f,.67f)/.43f);
        Jump=88.f*Hop*(1.f-Hop);
    }
    float Sit=0,Lie=0,Rise=0;
    if (Furniture)
    {
        const auto Mode=Furniture->Activity();
        const float T=Furniture->Phase;
        if (Mode==TEXT("wc")) { Sit=FMath::SmoothStep(1.65f,2.29f,T); }
        if (Mode==TEXT("sit") || Mode==TEXT("study") || Mode==TEXT("lie"))
        {
            Sit=FMath::SmoothStep(.292f,.867f,T);
            if (Mode==TEXT("lie")) { Lie=FMath::SmoothStep(.921f,1.708f,T); }
        }
        if ((Mode==TEXT("grass") || Mode==TEXT("push")) && Furniture->bRising) { Rise=FMath::SmoothStep(0.f,.92f,.92f-T); }
    }
    const float* Idle=Actions.FindChecked(TEXT("idle")).Values.GetData();
    const float* Seated=Actions.FindChecked(TEXT("sit")).Values.GetData();
    auto Blend=[&](int32 I)
    {
        auto ReadQ=[I](const float* V){ return FQuat4f(V[I+2],V[I],V[I+1],V[I+3]); };
        if (Furniture && Furniture->Action==TEXT("lie"))
        {
            return FQuat4f::Slerp(FQuat4f::Slerp(ReadQ(Idle),ReadQ(Seated),Sit),Q(I),Lie);
        }
        if (Furniture && (Furniture->Action==TEXT("sit") || Furniture->Action==TEXT("study") || Furniture->Action==TEXT("wc")) && Sit<1.f)
        {
            return FQuat4f::Slerp(ReadQ(Idle),Q(I),Sit);
        }
        if (Mounted>0 && Mounted<1) return FQuat4f::Slerp(ReadQ(Idle),Q(I),Mounted);
        return Rise>0.f?FQuat4f::Slerp(Q(I),ReadQ(Idle),Rise):Q(I);
    };
    const FQuat4f Pivot=Blend(1);
    auto Shift=[&](int32 I)
    {
        if (Furniture && Furniture->Action==TEXT("lie")) { return FMath::Lerp(FMath::Lerp(Idle[I],Seated[I],Sit),L(I),Lie); }
        if (Furniture && (Furniture->Action==TEXT("sit") || Furniture->Action==TEXT("study") || Furniture->Action==TEXT("wc"))) { return FMath::Lerp(Idle[I],L(I),Sit); }
        if (Mounted>0 && Mounted<1) return FMath::Lerp(Idle[I],L(I),Mounted);
        return FMath::Lerp(L(I),Idle[I],Rise);
    };
    BreezeTime+=FMath::Max(0.f,Dt);
    const bool bOnRail=Furniture && Furniture->bRail && Furniture->Action==TEXT("sit");
    const float SeatBlend=bOnRail?FMath::SmoothStep(.3f,.86f,Furniture->Phase):0.f;
    const FVector3f Origin=FVector3f(0,0,82+100*Shift(0)+Jump-(bShoeless?3.5f*(1.f-SeatBlend):0.f))-Pivot.RotateVector(FVector3f(0,0,82));
    for (int32 I=0;I<Joints.Num();++I)
    {
        auto& J=Joints[I];
        const FQuat4f Parent=J.Parent<0?Pivot:Joints[J.Parent].Rotation;
        J.Rotation=Parent*Blend(8+I*4);
        const auto Delta=I==Groove?FVector3f(Shift(7),Shift(5),Shift(6))*100.f:J.Local;
        J.Position=(J.Parent<0?Origin:Joints[J.Parent].Position)+Parent.RotateVector(Delta);
    }
    if (Furniture)
    {
        const float Lean=FMath::Sin(PI*Sit)*(Furniture->bRising?1.f:.79f);
        Bend(125,-24*Lean-9*FMath::Sin(PI*Lie)-25*FMath::Sin(PI*Rise));
        Bend(127,14*Lean+12*FMath::Sin(PI*Lie));
    }
    const bool bFree=!Driver && !Furniture && Mounted<=0.f && Rim<=0.f && Name!=TEXT("sit") && Name!=TEXT("ladder");
    const bool bSanwei=bFan && (bFree || Shot);
    if (bFree || Shot)
    {
        const auto HipAngle=[this](int32 Leg)
        {
            const FVector3f Thigh=Joints[Leg+1].Position-Joints[Leg].Position;
            return FMath::RadiansToDegrees(FMath::Atan2(-Thigh.X,-Thigh.Z));
        };
        const float LThigh=HipAngle(5),RThigh=HipAngle(9);
        const bool bLow=Name==TEXT("crouch") || Name==TEXT("crawl");
        if (Shot && !bSanwei) { PairPose(Shot,bShoeless); }
        else if (bDance)
        {
#include "AnzuDance.inl"
        }
        else if (bFlying) { AirPose(); }
        else if (bLow) { CrouchPose(Name==TEXT("crawl"),!bUniform && !bAnri); }
        else if (bStride || Name==TEXT("idle") || Name==Expression) { GroundPose(bStride); }
        EasePose(Prior,Dt);
        if (!bFlying && !Shot) { Footing(Dt,bShoeless); }
        if (Vend) Vend->Pose(*this,bUniform,bShoeless);
        if (Vend || Shot || bSanwei || bFlying || bStride || bLow || Move.Compression>0.f || Move.Brake>.01f)
        {
            // Front cloth supports are children of the pelvis, not the thighs.
            // Move them only by extra flexion introduced after clip sampling.
            const float W=SwitchLength>0.f?FMath::SmoothStep(0.f,SwitchLength,SwitchTime):1.f;
            const float Left=W*FMath::Clamp(HipAngle(5)-LThigh,0.f,60.f);
            const float Right=W*FMath::Clamp(HipAngle(9)-RThigh,0.f,60.f);
            const float Center=.56f*FMath::Max(Left,Right)+.15f*FMath::Min(Left,Right);
            Bend(13,Center);
            Bend(19,.76f*Left); Bend(24,.60f*Left); Bend(29,.37f*Left); Bend(34,.17f*Left);
            Bend(80,.76f*Right); Bend(75,.60f*Right); Bend(70,.37f*Right); Bend(65,.17f*Right);
            if (!bUniform)
            {
                Bend(85,.62f*Center);
                Bend(89,.74f*Left); Bend(93,.69f*Left); Bend(97,.48f*Left); Bend(101,.27f*Left);
                Bend(91,.74f*Right); Bend(95,.69f*Right); Bend(99,.48f*Right); Bend(103,.27f*Right);
            }
        }
        if (bFlying) { Somersault(); }
    }
    else
    {
        bHavePose=false;
        SwitchLength=0;
        for (auto& Foot:Move.Feet) { Foot.bFixed=false; }
    }
    if (!bSanwei)
    {
        if (PrayerTime>=0.f && PrayerTime<2.3f && !Shot) Blessing();
        else if (!Shot)
        {
            if (Driver && Driver->Car().IsCar())
            {
                const FPiece* Shoe=bShoeless?nullptr:Pieces.FindByPredicate([&](const FPiece& P)
                {
                    return (P.Tag==14 || P.Tag==26) && P.Outfit==int32(bUniform) &&
                        (bUniform || P.bAnriModel==bAnri);
                });
                ShoeRest=Shoe?Shoe->Sole[0]:FVector2D(14.8,7.8);
                ShoePressed=Shoe?Shoe->Sole[1]:FVector2D(16.2,9.);
            }
            ActionsAfterSample(Dt);
        }
        else { Look(Dt); }
    }
    Carried=0;
    if (!Vend && Equipped && !bSanwei && !Shot && !Furniture && Mounted<=0.f && Rim<=0.f && Name!=TEXT("ladder") &&
        Name!=TEXT("crawl") && Name!=TEXT("slide") && Name!=TEXT("push") && Name!=TEXT("flip"))
    {
        CarryLeft(!bUniform && !bAnri);
    }
    if (Furniture && Furniture->Action==TEXT("lie")) Furniture->ReclineHands(*this,bUniform);

    Simulate(Dt,bUniform || bOffice);
    const FTake* Face=Actions.Find(Expression);
    const float FaceFrame=Face?FMath::Fmod(Time,Face->Seconds)*Face->Frames/Face->Seconds:Frame;
    const int32 FaceA=Face?FMath::FloorToInt(FaceFrame)%Face->Frames:0;
    auto MorphValue=[&](int32 I)
    {
        const int32 Morph=I-8-4*Joints.Num();
        if (Morph==8) return 0.f;
        if (Morph==1 && PrayerTime>=0.f && PrayerTime<2.3f)
            return FMath::Lerp(Idle[I],.994f,FMath::SmoothStep(.16f,.44f,PrayerTime)*(1.f-FMath::SmoothStep(1.64f,1.99f,PrayerTime)));
        if (Furniture)
        {
            const float Smile=Furniture->HomeSmile();
            if (Smile>.001f)
            {
                if (Morph==5) return Smile*.925f;
                if (Morph==3) return .41f+Smile*.25f;
                if (Morph==4) return .105f*Smile;
                if (Morph==6) return .49f+Smile*.177f;
                if (Morph==7) return .07f;
            }
        }
        if (bOnRail)
        {
            switch (Morph)
            {
            case 3: return FMath::Lerp(Idle[I],.66f,SeatBlend);
            case 4: return FMath::Lerp(Idle[I],.11f,SeatBlend);
            case 5: return .32f*SeatBlend;
            case 6: return FMath::Lerp(Idle[I],.62f,SeatBlend);
            case 7: return .06f*SeatBlend;
            default: return ClipSample.L(I);
            }
        }
        if (Vend)
        {
            if (Morph==1) return .88f*Vend->Drink;
            if (Morph==3) return .38f+.26f*Vend->Relief;
            if (Morph==5) return .12f*Vend->Drink+.58f*Vend->Relief;
            if (Morph==6) return .45f;
        }
        if (Furniture && Furniture->WineAge>=0.f)
        {
            const float T=Furniture->WineAge;
            const float Cheer=FMath::SmoothStep(1.54f,1.84f,T)*(1.f-FMath::SmoothStep(2.45f,2.82f,T));
            const float Sip=FMath::SmoothStep(3.14f,3.56f,T)*(1.f-FMath::SmoothStep(5.21f,5.62f,T));
            switch (Morph)
            {
            case 0: return T<2.9f?ClipSample.L(I)*(1.f-Cheer):0.f;
            case 1: return Sip;
            case 3: return .49f+.17f*Cheer+.20f*Sip+.12f*Furniture->Blush;
            case 4: return .11f*Cheer+.05f*Sip;
            case 5: return .62f*Cheer+.10f*Sip;
            case 6: return .52f+.12f*Sip;
            case 7: return .13f;
            default: return 0.f;
            }
        }
        if (Shot && !Face && Shot!=AnzuPair::Waiting)
        {
            if (Morph==3) return .58f;
            if (Morph==5) return Shot==AnzuPair::Ride && !bAnri?.72f:Shot==AnzuPair::Wave && !bAnri?.52f:.19f;
            if (Morph==7) return .12f;
        }
        if (!Face) { return bWrapBody || bFan?ClipSample.L(I):L(I); }
        const int32 FaceB=(FaceA+1)%Face->Frames;
        return FMath::Lerp(Face->Values[FaceA*Stride+I],Face->Values[FaceB*Stride+I],FMath::Frac(FaceFrame));
    };
    const float Riding=FMath::SmoothStep(.22f,.96f,Mounted);
    const FTransform3f ToPig=Riding>0.f?FTransform3f(Body->GetComponentTransform().GetRelativeTransform(PigBody)):FTransform3f::Identity;
    // Reconstruct the Blender garment drivers in chest and pelvis space.
    // The source upper arms start horizontal and the thighs point down.
    float OfficeWeights[10]{};
    if (bOffice)
    {
        for (int32 Side=0;Side<2;++Side)
        {
            const int32 Arm=Side==0?212:233,Leg=Side==0?5:9;
            const FVector3f Upper=Joints[126].Rotation.UnrotateVector(
                (Joints[Arm+2].Position-Joints[Arm].Position).GetSafeNormal());
            const FVector3f Thigh=Joints[4].Rotation.UnrotateVector(
                (Joints[Leg+1].Position-Joints[Leg].Position).GetSafeNormal());
            const float BendArm=FMath::Asin(Upper.Z);
            const float Step=FMath::Atan2(-Thigh.X,-Thigh.Z);
            OfficeWeights[Side]=FMath::Clamp((-BendArm-.54f)/.716f,0.f,1.f);
            OfficeWeights[2+Side]=FMath::Clamp((BendArm-.89f)/.48f,0.f,1.f);
            OfficeWeights[4+Side]=FMath::Clamp((-BendArm-1.249f)/.076f,0.f,1.f);
            OfficeWeights[6+Side]=FMath::Clamp((-BendArm-.72f)/.536f,0.f,1.f);
            OfficeWeights[8+Side]=FMath::Clamp((Step-.14f)/.68f,0.f,1.f);
        }
    }
    AnzuContact::FBody Contact;


    const FVector3f HipCenter=(Joints[5].Position+Joints[9].Position)*.5f;
    const bool bWheelchair=Driver && Driver->Car().Kind==EAnzuVehicle::Chair;
    const bool bCyclist=Driver && Driver->Car().Kind==EAnzuVehicle::Bicycle;
    const bool CarSeat=Driver && Driver->Car().IsCar();
    const float SeatedDress=CarSeat?FMath::SmoothStep(.52f,.96f,DriveBlend):
        !bAnri && !bUniform && (bWheelchair || bCyclist)?FMath::SmoothStep(.22f,.93f,DriveBlend):0.f;
    const FVector3f LeftKnee=Joints[6].Position-HipCenter;
    const FVector3f RightKnee=Joints[10].Position-HipCenter;
    const auto CoverLap=[&](FVector3f Rest,FVector3f Normal,int32 Tag,FVector3f& P,FVector3f& N)
    {
        const float Influence=SeatedDress*FMath::SmoothStep(0.f,9.5f,99.f-Rest.Z);
        if (Influence<=0.f || (Rest.Z>86.f && FMath::Abs(Rest.Y)>24.f)) { return; }
        const float Length=Tag==23?(bOffice?26.f:21.f):48.f;
        const float D=FMath::Clamp((96.f-Rest.Z)/Length,.0f,1.05f);
        const float Radius=FMath::Max(1.f,FMath::Sqrt(Rest.X*Rest.X+.727f*Rest.Y*Rest.Y));
        const float C=-Rest.X/Radius,S=.853f*Rest.Y/Radius;
        const float Fold=FMath::Clamp(Radius-12.3f-D*18.5f,-3.7f,3.f);
        const float Side=FMath::SmoothStep(-.41f,.41f,S);
        const FVector3f Knee=FMath::Lerp(RightKnee,LeftKnee,Side);
        const float Front=.5f+.5f*C*(1.38f-.38f*C*C);
        const float KneeHeight=FMath::Lerp(FMath::Max(LeftKnee.Z,RightKnee.Z),Knee.Z,FMath::SmoothStep(0.f,.57f,FMath::Abs(S)));
        if (CarSeat)
        {
            // Spread the skirt across the thighs and fold the long hem short of the wheel.
            const float Depth=FMath::SmoothStep(0.f,1.f,D);
            const float Reach=Tag==23?(bOffice?27.5f:24.5f):30.5f;
            const float Pleat=FMath::Clamp(Radius-12.3f-D*(Tag==23?2.f:18.5f),-2.6f,2.6f);
            const float X=FMath::Lerp(11.f,-FMath::Lerp(12.f,Reach,Depth),Front)-C*Pleat*.45f;
            const float Y=S*(1.34f-.34f*S*S)*(14.8f+4.8f*Depth+Pleat*.28f);
            const float Along=FMath::Clamp(-X/FMath::Max(1.f,-Knee.X),0.f,1.f);
            const float FrontZ=FMath::Lerp(13.f,9.2f+KneeHeight*Along,Depth)+Pleat*.26f;
            const float Z=FMath::Lerp(13.f-Depth*18.f,FrontZ,FMath::SmoothStep(-.28f,.49f,C));
            const FVector3f Drape(X,Y,Z+(Tag==10?1.65f:0.f));
            FVector3f Out(-C*.31f,S,FMath::SmoothStep(-.3f,.62f,C));
            Out.Normalize();
            P=FMath::Lerp(P,HipCenter+Drape,Influence);
            N=FMath::Lerp(N,Out*(Normal.Y*S-Normal.X*C<0.f?-1.f:1.f),Influence*.8f).GetSafeNormal();
            return;
        }
        const float Rise=FMath::SmoothStep(.01f,.73f,D);
        const float Wrap=FMath::SmoothStep(.49f,1.06f,D);
        const float Top=bWheelchair?11.7f:11.2f;
        const float Width=bWheelchair?14.1f+5.1f*FMath::SmoothStep(.0f,.55f,D):14.1f+13.8f*D;
        const float Toe=bWheelchair?46.f:FMath::Max(37.f,9.8f-Knee.X);
        const float XBack=bWheelchair?11.f+1.1f*D:12.2f+16.f*D;
        const float XFront=FMath::Lerp(12.5f,Toe,1.f-FMath::Square(FMath::Max(0.f,1.f-D*1.31f)))+2.1f*Wrap;
        const float HemX=FMath::Lerp(XBack,-XFront,Front)-C*Fold*.46f;
        const float HemY=S*(1.34f-.34f*S*S)*(Width+Fold*(bWheelchair?.19f:.63f));
        const float Drop=bWheelchair?18.2f+4.3f*D:43.2f*D;
        const float FrontZ=FMath::Lerp(13.f,KneeHeight+Top,Rise)-Wrap*(bWheelchair?20.8f:15.3f);
        const float BackZ=bWheelchair?FMath::Lerp(13.f,-5.2f,FMath::SmoothStep(.0f,.85f,D)):13.f-Drop;
        const float Across=FMath::SmoothStep(bWheelchair?-.22f:-.34f,.46f,C);
        const float HemZ=FMath::Lerp(BackZ,FrontZ,Across)+Fold*.39f;
        FVector3f Drape(HemX,HemY,HemZ);
        FVector3f Out(-C*FMath::Lerp(.27f,1.f,Wrap),S,Across*(1.f-Wrap)*1.61f);
        Out.Normalize();
        if (Tag==10) { Drape+=Out*1.74f; }
        if (Tag==15) { Drape.X+=1.8f; }
        P=FMath::Lerp(P,HipCenter+Drape,Influence);
        const float Sign=Normal.Y*S-Normal.X*C<0.f?-1.f:1.f;
        N=FMath::Lerp(N,Out*Sign,.64f*Influence);
    };
    const float Kick=Vend && Vend->bKick?FMath::SmoothStep(.14f,.4f,Vend->Age)*(1.f-FMath::SmoothStep(1.72f,1.99f,Vend->Age)):0.f;
    const auto& RightHip=Joints[9];
    const auto& Pelvis=Joints[4].Rotation;
    const FVector3f HipUp=Pelvis.GetUpVector();
    const FVector3f LegAxis=(Joints[10].Position-RightHip.Position).GetSafeNormal();
    const FVector3f Outward=FVector3f::VectorPlaneProject(LegAxis,HipUp).GetSafeNormal();
    const FVector3f AcrossLeg=FVector3f::CrossProduct(HipUp,Outward);
    const FVector3f Surface=FVector3f::CrossProduct(LegAxis,AcrossLeg);
    const float Flexion=FMath::Acos(FMath::Clamp(-LegAxis.Dot(HipUp),-1.f,1.f));
    const float Follow=Kick*FMath::SmoothStep(.18f,.91f,Flexion);
    const FQuat4f Fold(AcrossLeg,-Flexion);
    auto LiftHem=[&](FVector3f Rest,FVector3f Normal,FVector3f& P,FVector3f& N)
    {
        const FVector3f Local=Pelvis.RotateVector(Rest-RightHip.Rest);
        const float Radius=Local.Dot(Outward);
        const float Across=Local.Dot(AcrossLeg);
        const float Drop=-Local.Dot(HipUp);
        const float Side=Radius/FMath::Max(1.f,FMath::Sqrt(Radius*Radius+Across*Across));
        const float Sector=FMath::SmoothStep(-.33f,.70f,Side);
        const float Depth=FMath::SmoothStep(-12.f,-2.f,Drop);
        const float W=Follow*Depth*Sector;
        if (W<=0.f) { return; }
        const float Wrap=FMath::SmoothStep(.1f,1.55f,Flexion);
        const float Edge=FMath::SmoothStep(-7.f,9.f,Drop);
        const float Height=FMath::Lerp(Radius,FMath::Clamp(9.7f+.12f*(Radius-10.f),9.2f,13.5f),Wrap);
        const float Length=Drop+Wrap*(7.8f+Edge*1.5f);
        const FVector3f Goal=RightHip.Position+LegAxis*Length+Surface*Height+AcrossLeg*Across;
        P=FMath::Lerp(P,Goal,W);
        N=FMath::Lerp(N,Fold.RotateVector(Pelvis.RotateVector(Normal)),W);
    };
    const float Squat=Vend?Vend->Crouch():0.f;
    const bool bFloorPose=Vend || Shot==AnzuPair::Hug || Shot==AnzuPair::Heart ||
        (Shot==AnzuPair::Ride && bAnri) || Name==TEXT("crouch") || Name==TEXT("crawl");
    const float GroundZ=Shot?0.f:-2.f;
    Contact.bOffice=bOffice;
    const auto HipAxis=Joints[4].Rotation.GetUpVector();
    Contact.Pelvis.Place(HipCenter-HipAxis*16.f,HipCenter+HipAxis*14.f,Joints[4].Rotation.GetForwardVector(),18.5f);
    const FVector3f PelvisRoot=HipCenter-Joints[4].Rotation.GetUpVector()*5.5f;
    const FVector3f SpineFacing=Joints[125].Rotation.GetForwardVector();
    if (bOffice)
    {
        Contact.Blouse.Place(PelvisRoot,Joints[127].Position,SpineFacing,17.2f);

    }
    else
    {
        const auto& Chest=Joints[126];
        const FVector3f Axis=Chest.Rotation.GetUpVector();
        const FVector3f Facing=Chest.Rotation.GetForwardVector();
        const FVector3f Center=Chest.Position+Facing*1.66f;
        Contact.Trunk.Place(PelvisRoot,Center+Axis*4.5f,SpineFacing,16.3f);
        Contact.Blouse.Place(Center-Axis*13.f,Center+Axis*22.f,Facing,14.f);
    }
    for (int32 I=0;I<2;++I)
    {
        const int32 Leg=I==0?5:9,Arm=I==0?212:233;
        Contact.Thigh[I].Place(Joints[Leg].Position,Joints[Leg+1].Position,Joints[Leg].Rotation.GetForwardVector(),10.6f);
        Contact.Calf[I].Place(Joints[Leg+1].Position,Joints[Leg+2].Position,Joints[Leg+1].Rotation.GetForwardVector(),6.8f);
        Contact.Upper[I].Place(Joints[Arm].Position,Joints[Arm+2].Position,Joints[Arm].Rotation.GetForwardVector(),5.2f);
        Contact.Lower[I].Place(Joints[Arm+2].Position,Joints[Arm+4].Position,Joints[Arm+2].Rotation.GetForwardVector(),4.95f);
    }
    TArray<int32,TInlineAllocator<32>> Order;
    const bool bAlice=!bUniform && !bAnri;
    const bool bCompact=bPlayLOD && !(Vend && Vend->bKick);
    for (int32 Layer=0;Layer<3;++Layer)
    {
        for (int32 Index=0;Index<Pieces.Num();++Index)
        {
            const int32 Tag=Pieces[Index].Tag;
            const bool bUnder=Tag==1 || Tag==12 || Tag==25;
            const int32 Phase=bUnder?0:((bUniform && Tag==22) || (bAlice && Tag==7))?2:1;
            if (Phase==Layer)
            {
                Order.Add(Index);
            }
        }
    }
#if !UE_BUILD_SHIPPING
    Meter(0);
#endif
    bool bReadyForClothes=false;
    for (int32 Id:Order)
    {
        auto& Piece=Pieces[Id];
        const bool bForCharacter=Piece.bAnriModel==bAnri || (Piece.Tag!=24 && IsSchoolGarment(Piece.Outfit,Piece.Tag));
        // Both views share the seated body, garment simulation and shoe meshes.
        // Exclude only face, eyes, mouth, hair and headwear around the camera.
        const int32 Tag=Piece.Tag;
        const bool HeadPart=(Tag>=2 && Tag<=5) || Tag==16 || Tag==17 || Tag==24 || (Tag>=32 && Tag<=34);
        const bool bShow=!(bDriverView && HeadPart) && bForCharacter && (Piece.Outfit<0 || Piece.Outfit==int32(bUniform)) &&
            !(bShoeless && (Piece.Tag==14 || Piece.Tag==26));
        if (Body->IsMeshSectionVisible(Id)!=bShow) { Body->SetMeshSectionVisible(Id,bShow); }
        if (!bShow) { continue; }
        const auto& S=Piece.Shape;
        const bool UseLOD=bCompact && !bDriverView && !Piece.Rows.IsEmpty();
        if (UseLOD!=Piece.bCompact)
        {
            Piece.bCompact=UseLOD;
            if (UseLOD) { BindSection(Id,Piece.Triangles); }
            else if (Piece.FullIndices.Num()) { BindSection(Id,Piece.FullIndices); }
            else
            {
                TArray<int32> Original;
                Original.Append(S.Indices,S.IndexCount);
                BindSection(Id,Original);
            }
        }
        const bool bUnder=Tag==1 || Tag==12 || Tag==25;
        const bool bHem=Tag==8 || Tag==10 || Tag==15 || Tag==23;
        const bool bSkirt=Riding>0.f && bHem;
        const bool bGarment=bHem || (Tag>=6 && Tag<=9) || Tag==21 || Tag==22 || Tag==27;
        if (!bUnder && !bReadyForClothes)
        {
            Contact.Complete();
            bReadyForClothes=true;
        }
        TArray<TPair<int32,float>,TInlineAllocator<20>> Blends;
        for (int32 M=0;M<S.MorphCount;++M)
        {
            const float Weight=Piece.Correctives.IsValidIndex(M)?OfficeWeights[Piece.Correctives[M]]:
                S.MorphCount==1?float(bOffice?bShoeless:bUniform):MorphValue(8+4*Joints.Num()+M);
            if (FMath::Abs(Weight)>.0001f) { Blends.Emplace(M*S.Count,Weight*100.f); }
        }
        const float Happy=Tag==2 && S.MorphCount>5?
            FMath::SmoothStep(.074f,.762f,MorphValue(8+4*Joints.Num()+5)):0.f;
        const int32 Size=Piece.P.Num();
        ParallelFor((Size+2047)/2048,[&](int32 Block)
        {
            const int32 Stop=FMath::Min((Block+1)*2048,Size);
            for (int32 Row=Block*2048;Row<Stop;++Row)
            {
                const int32 I=Piece.Original(Row);
                const auto& V=S.Vertices[I];
                const auto& Skin=S.Skin[I];
                FVector3f Rest(V.Z*100,V.X*100,V.Y*100);
                for (const auto& Morph:Blends)
                {
                    const FVector3f D=S.Morphs[Morph.Key+I];
                    Rest+=FVector3f(D.Z,D.X,D.Y)*Morph.Value;
                }
                FVector3f Normal(V.Nz,V.Nx,V.Ny);
                if (Happy>.001f)
                {
                    OpenSmile(Rest,Normal,Happy);
                    if (V.U>.79f && V.V<.37f && Rest.X<-4.6f && Rest.Z>132.f &&
                        Rest.Z<135.45f && FMath::Abs(Rest.Y)<2.84f)
                        Rest.X+=.69f*Happy;
                }
                if (bOffice && bUnder && Rest.Z>67.f && Rest.Z<95.f && FMath::Abs(Rest.Y)<17.f)
                {
                    const float Band=FMath::SmoothStep(67.f,79.f,Rest.Z)*(1.f-FMath::SmoothStep(85.f,95.f,Rest.Z));
                    const float Rear=Rest.X>0.f?.06f*Band:0.f;
                    Rest.X*=1.f-Rear;
                    Rest.Y*=1.f-.027f*Band;
                    Normal.X/=1.f-Rear;
                    Normal.Y/=1.f-.027f*Band;
                }



                FVector3f P=FVector3f::ZeroVector,N=FVector3f::ZeroVector;
                for (int32 K=0;K<4;++K)
                {
                    if (Skin.Weight[K]==0) { continue; }
                    const int32 Bone=Skin.Joint[K];
                    const auto& J=Bone>=FirstTailBone?TwinBones[Bone-FirstTailBone]:Joints[Bone];
                    P+=(J.Position+J.Rotation.RotateVector(Rest-J.Rest))*Skin.Weight[K];
                    N+=J.Rotation.RotateVector(Normal)*Skin.Weight[K];
                }
                if (Piece.Uniform)
                {
                    const auto& Fit=*Piece.Uniform;
                    const auto& Pt=Fit.Points[Fit.Row[I]];
                    if (Pt.bCollar)
                    {
                        const auto& Chest=Joints[126];
                        const float Lapel=FMath::SmoothStep(3.f,8.f,-Rest.X)*(1.f-FMath::SmoothStep(6.f,10.f,FMath::Abs(Rest.Y)));
                        const float Pin=FMath::Max(.79f*Pt.Back,.68f*Lapel);
                        P=FMath::Lerp(P,Chest.Position+Chest.Rotation.RotateVector(Rest-Chest.Rest),Pin);
                        N=FMath::Lerp(N,Chest.Rotation.RotateVector(Normal),Pin);
                    }
                }
                if (!Piece.Weave.IsEmpty())
                {
                    Clothes[ClothId].Deform(Piece.Weave[I],P,N);
                }
                if (bSkirt && Rest.Z<106.f && (Piece.Tag!=8 || Piece.Weave[I].A<Clothes[0].Panels[1].First))
                {
                    const float W=Riding*FMath::SmoothStep(0.f,13.f,106.f-Rest.Z);
                    FVector3f Q=ToPig.TransformPosition(P);
                    if (!bUniform)
                    {
                        const float Knee=FMath::SmoothStep(-6.f,38.f,Q.X)*(1.f-FMath::SmoothStep(0.f,32.f,FMath::Abs(Q.Z-108.f)));
                        Q.Y+=FMath::Sign(Q.Y)*Knee*FMath::SmoothStep(22.f,52.f,FMath::Abs(Q.Y))*9.f;
                    }
                    const FVector3f New=ToPig.InverseTransformPosition(OnPigBack(Q,Piece.Tag==15));
                    P=FMath::Lerp(P,New,W);
                }
                if (bGarment)
                {
                    const bool bArm=!Piece.Weave.IsEmpty() && Piece.Weave[I].Weight>0.f &&
                        Piece.Weave[I].A>=Clothes[ClothId].Panels[1].First &&
                        Piece.Weave[I].A<Clothes[ClothId].Panels[3].First;
                    float Margin=bOffice?Piece.OfficeGap:Tag==22?.12f:Tag==10 || Tag==15?.34f:bHem?.245f:.14f;
                    if (bArm && !bOffice) { Margin+=.17f; }
                    if (!bArm && bHem && bUniform)
                    {
                        const float Flank=FMath::SmoothStep(9.5f,13.9f,FMath::Abs(Rest.Y));
                        Margin+=(.35f+.48f*Flank)*FMath::SmoothStep(68.f,74.f,Rest.Z)*(1.f-FMath::SmoothStep(82.f,87.f,Rest.Z));
                    }
                    if (bOffice && Tag==23)
                    {
                        const float Back=FMath::SmoothStep(-2.f,5.f,Rest.X);
                        Margin+=FMath::SmoothStep(71.f,77.f,Rest.Z)*(.11f+.26f*Back*Move.Run*Move.Weight);
                    }

                    if (Carried && bHem && !bArm && Rest.Z<99.f && Rest.Y>0.f)
                    {
                        auto SpaceForGrip=[&P](FVector3f A,FVector3f B,float Radius)
                        {
                            const FVector3f AB=B-A;
                            const float T=FMath::Clamp((P-A).Dot(AB)/FMath::Max(.0001f,AB.SizeSquared()),0.f,1.f);
                            const FVector3f D=P-(A+AB*T);
                            const float D2=D.X*D.X+D.Z*D.Z;
                            if (D2>4.f*Radius*Radius || D.Y>Radius) return;
                            const float Limit=Radius+.32f-.37f*D2/Radius;
                            const float Press=FMath::Clamp(D.Y+Limit,0.f,4.5f);
                            P.Y-=Press*(1.f-FMath::SmoothStep(Radius*Radius,4.f*Radius*Radius,D2));
                        };
                        SpaceForGrip(Joints[216].Position,Joints[223].Position,3.35f);
                        SpaceForGrip(CarryStart,CarryEnd,CarryRadius);
                    }
                    const bool Decoration=Piece.Uniform && Piece.Uniform->Points[Piece.Uniform->Row[I]].Detail!=0;
                    if (bAlice && Tag==6) Margin=.31f;
                    if (bAlice && Tag==9) Margin=.45f;
                    if (Kick>0.f && (Tag==21 || Tag==8) && bArm)
                    {
                        const auto& Elbow=Joints[Rest.Y>0.f?214:235];
                        const float Wrist=FMath::SmoothStep(23.f,29.f,FMath::Abs(Rest.Y))*Kick;
                        P=FMath::Lerp(P,Elbow.Position+Elbow.Rotation.RotateVector(Rest-Elbow.Rest),Wrist);
                        N=FMath::Lerp(N,Elbow.Rotation.RotateVector(Normal),Wrist);
                        Margin+=1.04f*Kick*FMath::SmoothStep(19.f,26.f,FMath::Abs(Rest.Y));
                    }
                    if (Squat>0.f && Tag==23)
                    {
                        const float Length=bOffice?26.f:21.f;
                        const float Depth=FMath::Clamp((96.f-Rest.Z)/Length,0.f,1.f);
                        const float Ease=Squat*FMath::SmoothStep(0.f,.42f,Depth);
                        const float Front=FMath::Clamp(-Rest.X/(9.5f+3.2f*Depth),-1.f,1.f);
                        const float Side=Rest.Y/(14.f+3.4f*Depth);
                        const float Drop=Length*Depth;
                        FVector3f Drape=Rest-FVector3f(0,0,81.f);
                        Drape.X-=(.54f+.46f*Front)*Drop*.68f;
                        Drape.Y+=Side*Drop*(.39f+.32f*Front);
                        const int32 Index=Rest.Y>0.f?0:1;
                        const auto& Leg=Contact.Thigh[Index];
                        const float Tilt=FMath::Clamp(Leg.Along.Z/FMath::Max(.5f,-Leg.Along.X),-.35f,.72f);
                        const float Across=FMath::SmoothStep(-.2f,.86f,Front);
                        Drape.Z+=Drop*(.13f+Across*(.74f+.66f*Tilt));
                        P=FMath::Lerp(P,HipCenter+Drape,Ease);
                        const FVector3f Out=FVector3f(-Front*.34f,Side,Across*.9f).GetSafeNormal();
                        N=FMath::Lerp(N,Out*(Normal.Y*Side-Normal.X*Front<0.f?-1.f:1.f),Ease*.57f);
                        Margin+=.66f*Ease;
                    }
                    if (Kick>0.f && bHem && !bArm && Rest.Z<98.f)
                    {
                        LiftHem(Rest,Normal,P,N);
                        Margin+=.88f*Kick;
                    }
                    if (SeatedDress>0.f && bHem && !bArm)
                    {
                        CoverLap(Rest,Normal,Tag,P,N);
                        Margin+=.56f*SeatedDress;
                    }
                    if (!Decoration && !(bAlice && Tag==7)) Contact.Fit(Rest,bArm,bHem || Tag==27,Margin,P,N);
                    if (Kick>0.f && Tag==21 && bArm)
                    {
                        const auto& Forearm=Contact.Lower[Rest.Y>0.f?0:1];
                        const FVector3f ToSleeve=P-Forearm.Origin;
                        const float Along=ToSleeve.Dot(Forearm.Along);
                        const FVector3f Radial=ToSleeve-Forearm.Along*Along;
                        const float Ease=FMath::SmoothStep(0.f,3.f,Along)*(1.f-FMath::SmoothStep(10.f,16.f,Along));
                        P+=Radial.GetSafeNormal()*(FMath::Max(0.f,4.72f-Radial.Size())*Ease*Kick);
                    }

                }
                if (bFloorPose && (bHem || Tag==4 || Tag==33) && P.Z<GroundZ+4.f)
                {
                    const bool bHair=Tag==4 || Tag==33;
                    const float LayerZ=GroundZ+(bHair?1.45f:Tag==10?.72f:Tag==15?1.14f:.32f);
                    const float Depth=FMath::Max(0.f,LayerZ+2.4f-P.Z);
                    const float Lift=Depth-2.4f*(1.f-FMath::Exp(-Depth/2.4f));
                    const FVector3f Out=(P-HipCenter).GetSafeNormal2D();
                    P+=Lift*(FVector3f::UpVector+(bHair?.76f:.92f)*Out);
                    const FVector3f Curl=FVector3f::CrossProduct(Out,FVector3f::UpVector);
                    if (!Curl.IsNearlyZero())
                        N=FQuat4f(Curl,UE_HALF_PI*FMath::SmoothStep(0.f,4.4f,Depth)).RotateVector(N);
                }
                if (bOffice && Tag==25) { P+=N.GetSafeNormal()*.079f; }
                Piece.P[Row]=FVector(P);
                Piece.N[Row]=FVector(N.GetSafeNormal());
            }
        });
#if !UE_BUILD_SHIPPING
        Meter(1,Tag,Size);
#endif
        if (Piece.Uniform) { FitUniform(Piece,Dt); }
        if (Driver && (Tag==1 || Tag==8 || Tag==21 || Tag==22))
        {
            for (int32 Row=0;Row<Size;++Row)
            {
                const auto& Source=S.Vertices[Piece.Original(Row)];
                if (Source.Y<1.f) { continue; }
                const float X=Source.X;
                const float Length=FMath::Abs(X);
                const float Cuff=FMath::SmoothStep(.26f,.427f,Length)*DriveBlend;
                if (Cuff<=0.f) { continue; }
                const int32 Hand=X>0.f?216:237;
                const FVector Wrist(Joints[Hand].Position);
                const FVector Along=(Wrist-FVector(Joints[Hand-2].Position)).GetSafeNormal();
                const FVector Relative=Piece.P[Row]-Wrist;
                const FVector Around=Relative-Along*Along.Dot(Relative);
                if (Tag==1)
                {
                    if (Length<.45f && !bOffice)
                    {
                        const float Under=FMath::SmoothStep(.245f,.3f,Length)*(1.f-FMath::SmoothStep(.386f,.45f,Length));
                        Piece.P[Row]-=DriveBlend*Under*.59f*Around;
                    }
                }
                else
                {
                    Piece.P[Row]-=Cuff*(Along*(bAlice?4.7:bOffice?2.4:3.)+Around*(bAlice?.09:.069));
                }
            }
        }
        if (bAlice && Tag==7) { PlaceAliceBow(Piece); }
        if (bUnder)
        {
            for (int32 Row=0;Row<Size;++Row)
            {
                const int32 I=Piece.Original(Row);
                const auto& V=S.Vertices[I];
                if ((Tag==12 || Tag==25) && V.Y<.25f)
                {
                    continue;
                }
                const auto& Skin=S.Skin[I];
                int32 Main=0;
                for (int32 K=1;K<4;++K)
                {
                    if (Skin.Weight[K]>Skin.Weight[Main])
                    {
                        Main=K;
                    }
                }
                Contact.Add(Tag,Skin.Joint[Main],FVector3f(V.Z*100.f,V.X*100.f,V.Y*100.f),FVector3f(Piece.P[Row]));
            }
        }
#if !UE_BUILD_SHIPPING
        Meter(2,Tag);
#endif
        if (Piece.Tag!=4)
        {
            TArray<FColor> Cheeks;
            if (bAnri && Piece.Tag==2)
            {
                const float Flush=Furniture?Furniture->Blush:0.f;
                if (Flush!=LastBlush)
                {
                    Cheeks.Reserve(Size);
                    for (int32 Row=0;Row<Size;++Row)
                    {
                        const auto& V=S.Vertices[Piece.Original(Row)];
                        const float R2=FMath::Square((FMath::Abs(V.X)*100.f-4.76f)/3.07f)+
                            FMath::Square((V.Y*100.f-136.7f)/1.83f);
                        const float Pink=Flush*FMath::SmoothStep(4.6f,6.5f,-V.Z*100.f)*(1.f-FMath::SmoothStep(0.f,1.f,R2));
                        Cheeks.Emplace(V.R,uint8(V.G*(1.f-.56f*Pink)),uint8(V.B*(1.f-.36f*Pink)),V.A);
                    }
                    LastBlush=Flush;
                }
            }
            SubmitSection(Id,Cheeks);
            if (Tag==2) SmileLining(Id,Happy);
        }
#if !UE_BUILD_SHIPPING
        Meter(3,Tag);
#endif
    }
    if (!bAnri && !bDriverView) { SeparateHair(bUniform,Dt,Squat); }
#if !UE_BUILD_SHIPPING
    if (bMeter)
    {
        Meter(4);
        if (++Count==120)
        {
            for (int32 J=0;J<36;++J)
            {
                const auto& Row=Parts[J];
                if (Row[0]+Row[1]+Row[2]>12.)
                {
                    UE_LOG(LogTemp,Display,TEXT("POSE tag=%d v=%.0f skin=%.3f fit=%.3f submit=%.3f"),J,Row[3]/Count,Row[0]/Count,Row[1]/Count,Row[2]/Count);
                }
            }
            UE_LOG(LogTemp,Display,TEXT("POSE summary compact=%d rig=%.3f skin=%.3f fit=%.3f submit=%.3f hair=%.3f"),int32(bCompact),Times[0]/Count,Times[1]/Count,Times[2]/Count,Times[3]/Count,Times[4]/Count);
            FMemory::Memzero(Times);
            FMemory::Memzero(Parts);
            Count=0;
        }
    }
#endif
    if (bDriverView && Body->GetNumSections()>Pieces.Num() && Body->IsMeshSectionVisible(Pieces.Num()))
    {
        Body->SetMeshSectionVisible(Pieces.Num(),false);
    }
}
