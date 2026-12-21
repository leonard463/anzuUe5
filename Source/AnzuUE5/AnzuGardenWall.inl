namespace AnzuGarden
{
    struct FStonework
    {
        TArray<FVector> V,N;
        TArray<FVector2D> UV;
        TArray<int32> Tri;
        TArray<FColor> Tint;

        void Plane(FVector A,FVector B,FVector C,FVector D,const FVector& Out)
        {
            const FVector U=(B-A).GetSafeNormal(),Normal=FVector::CrossProduct(U,D-A).GetSafeNormal();
            const bool bOut=Normal.Dot(Out)>0;
            const FVector Bitangent=FVector::CrossProduct(Normal,U);
            const int32 K=V.Num();
            for (const auto& P:{A,B,C,D})
            {
                V.Add(P); N.Add(bOut?Normal:-Normal);
                UV.Add(FVector2D(P.Dot(U),P.Dot(Bitangent))*.009);
                Tint.Add(FColor::White);
            }
            if (bOut) Tri.Append({K,K+2,K+1,K,K+3,K+2});
            else Tri.Append({K,K+1,K+2,K,K+2,K+3});
        }

        void Release(AAnzuGarden* Yard,UMaterialInterface* Finish,bool Shadow)
        {
            auto* Piece=NewObject<UProceduralMeshComponent>(Yard);
            Piece->SetupAttachment(Yard->GetRootComponent());
            Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Piece->SetCanEverAffectNavigation(false);
            Piece->SetCastShadow(Shadow);
            Piece->CreateMeshSection(0,V,Tri,N,UV,Tint,TArray<FProcMeshTangent>(),false);
            Piece->SetMaterial(0,Finish);
            Piece->RegisterComponent();
        }
    };

    void Border(AAnzuGarden* Yard,AAnzuDistrict* Map,const TArray<TSharedPtr<FJsonValue>>& Nodes,
                const TArray<TSharedPtr<FJsonValue>>& Meshes,const TArray<FTransform>& World)
    {
        TMap<int32,FStonework> Parts;
        for (int32 Id=0;Id<Nodes.Num();++Id)
        {
            const auto& Node=Nodes[Id]->AsObject();
            const FString Name=Node->GetStringField(TEXT("label"));
            const bool bLamp=Name==TEXT("BGTerrace");
            const bool bBoundary=Name==TEXT("District 74 Lime");
            if (!bLamp && !bBoundary && Name!=TEXT("BGCypress")) continue;
            if (Name==TEXT("BGCypress"))
            {
                auto* Shape=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Anzu/Architecture/SM_Atelier_2510.SM_Atelier_2510"));
                auto* Needles=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Anzu/Materials/M_YamateLeaf.M_YamateLeaf"));
                if (Shape && Needles)
                {
                    auto* Grove=NewObject<UInstancedStaticMeshComponent>(Yard);
                    Grove->SetupAttachment(Yard->GetRootComponent());
                    Grove->SetStaticMesh(Shape);
                    Grove->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                    Grove->SetCanEverAffectNavigation(false);
                    Grove->SetGenerateOverlapEvents(false);
                    Grove->SetCastShadow(true);
                    for (int32 Slot=0;Slot<Grove->GetNumMaterials();++Slot)
                        if (Grove->GetMaterial(Slot)==Map->MaterialAt(179)) Grove->SetMaterial(Slot,Needles);
                    constexpr double Spans[]={1738.,1694.,1684.,-467.,-178.};
                    constexpr double Depths[]={-1732.,-2941.,-4562.,-2432.,-4463.};
                    for (int32 I=0;I<5;++I)
                    {
                        const FVector Root=World[Id].TransformPosition(FVector(Depths[I],Spans[I],-36.));
                        if (Root.Y< -34600. && Root.X> -7020.) continue;
                        const double Width=I%2?.94:1.106;
                        Grove->AddInstance(FTransform(FRotator(0,I*137.,0),Root,FVector(Width,Width,I%2?.981:1.049)));
                    }
                    UE_LOG(LogTemp,Display,TEXT("Anzu garden cypresses %d"),Grove->GetInstanceCount());
                    Grove->RegisterComponent();
                    continue;
                }
            }
            const auto& Data=Meshes[Node->GetIntegerField(TEXT("mesh"))]->AsObject();
            const auto& Slots=Node->GetArrayField(TEXT("slots"));
            AnzuData::FShape S;
            S.Load(Data);
            int32 Start=0,Slot=0;
            for (const auto& Section:Data->GetArrayField(TEXT("sections")))
            {
                const int32 End=Start+int32(Section->AsNumber());
                const int32 M=int32(Slots[Slot++]->AsNumber());
                auto& Part=Parts.FindOrAdd(M);
                TMap<int32,int32> Copied;
                for (int32 I=Start;I<End;I+=3)
                {
                    const FVector P=World[Id].TransformPosition(S.Vertices[S.Indices[I]].Position());
                    if (bLamp)
                    {
                        if (FVector::DistSquared2D(P,FVector(-8194.55,-35878,0))>31.*31. || P.Z< -682. || M==77) continue;
                    }
                    else if (bBoundary)
                    {
                        // Preserve the separate stretches at the front gate.
                        if (P.Y< -31100.) continue;
                    }
                    else if (P.Y< -34600 && P.X> -7020.) continue;
                    for (int32 J:{0,2,1})
                    {
                        const int32 Index=S.Indices[I+J];
                        int32& K=Copied.FindOrAdd(Index,INDEX_NONE);
                        if (K==INDEX_NONE)
                        {
                            const auto& Vertex=S.Vertices[Index];
                            FVector At=World[Id].TransformPosition(Vertex.Position());
                            if (bLamp) At=FVector(-5758,-35941,-681.4)+(At-FVector(-8194.55,-35878,-681.6))*.805;
                            K=Part.V.Add(At);
                            Part.N.Add(World[Id].TransformVector(Vertex.Normal()).GetSafeNormal());
                            Part.UV.Add(Vertex.UV());
                            Part.Tint.Add(FColor(Vertex.R,Vertex.G,Vertex.B,Vertex.A));
                        }
                        Part.Tri.Add(K);
                    }
                }
                Start=End;
            }
        }

        const FVector Z=FVector::UpVector;
        const FVector Corner(-5342.,-36376.,-681.4);
        FStonework Grass;
        Grass.Plane({-7070,-36211,-680.88},{-5349,-36211,-680.88},{-5349,-34573,-680.88},{-7070,-34573,-680.88},Z);
        Grass.Release(Yard,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Anzu/Materials/M_MeadowTrail.M_MeadowTrail")),false);
        TArray<FTransform> BorderPlants;
        FRandomStream Seed(64929);
        auto Group=[&](double X,double Y,double Size,int Count)
        {
            for (int I=0;I<Count;++I)
            {
                const double Radius=Size*Seed.FRandRange(.67f,1.1f);
                const FVector P(X+Seed.FRandRange(-54.f,54.f),Y+Seed.FRandRange(-45.f,45.f),-690.);
                BorderPlants.Emplace(FRotator(0,Seed.FRandRange(-150.f,150.f),0),P,FVector(.98*Radius,.64*Radius,Radius));
            }
        };
        Group(-5965,-36029,.94,5);
        Group(-5765,-36062,1.12,6);
        Group(-5490,-36030,1.14,4);
        Group(-5455,-35682,1.22,6);
        Group(-5461,-35493,.83,6);
        Group(-5455,-35214,1.09,5);
        Group(-7024,-36022,.76,4);
        Group(-7470,-36020,1.16,4);
        for (int32 I=0;I<18;++I)
            Group(-8330.+165.*I,-36555.,Seed.FRandRange(1.5f,2.4f),3);
        // The road is downhill of the lawn. Let foliage break the line above the brickwork.
        for (int32 I=0;I<53;++I)
        {
            const double Y=-36540.+I*99.7;
            const double Height=1.05+.14*FMath::Sin(.58*I)+Seed.FRandRange(-.09f,.13f)
                +.53*FMath::SmoothStep(-33000.,-32550.,Y);
            const FVector P(-5232.+Seed.FRandRange(-9.f,9.f),Y,-664.);
            BorderPlants.Emplace(FRotator(0,Seed.FRandRange(-13.f,13.f),0),P,FVector(1.21,1.01,Height));
        }
        AnzuHedges::Gardens(Map,BorderPlants,true);
        auto& Path=Parts.FindOrAdd(108);
        const FVector Kerb(-8370,-36368,-677.9);
        for (int I=0;I<32;++I)
        {
            const FVector K=Kerb+FVector(93.*I,0,0),R(92.8,0,0),D(0.,136.,0);
            Path.Plane(K,K+R,K+R+D,K+D,Z);
            Path.Plane(K+D,K+R+D,K+R+D-17.*Z,K+D-17.*Z,D);
        }
        auto* Paving=NewObject<UBoxComponent>(Yard);
        Paving->SetupAttachment(Yard->GetRootComponent());
        Paving->SetRelativeLocation(Kerb+FVector(1488.,68.,-6.));
        Paving->SetBoxExtent(FVector(1488.,68.,6.));
        Paving->SetCollisionProfileName(TEXT("BlockAll"));
        Paving->RegisterComponent();
        auto Wall=[&](FVector A,FVector B,int32 Bays,bool Street)
        {
            const FVector Axis=(B-A).GetSafeNormal();
            const FVector Front=FVector::CrossProduct(Z,Axis);
            const double Span=FVector::Dist(A,B)/Bays;
            auto Strip=[&](int32 Material,double X0,double X1,double Width,double Z0,double Z1,double H0,double H1)
            {
                auto& Part=Parts.FindOrAdd(Material);
                const FVector P=A+X0*Axis+Z0*Z,Q=A+X1*Axis+Z1*Z;
                const FVector L=A+X0*Axis+H0*Z,R=A+X1*Axis+H1*Z;
                const FVector F=Width*.5*Front;
                for (int Side:{-1,1})
                {
                    const FVector W=F*Side;
                    Part.Plane(P+W,Q+W,R+W,L+W,W);
                }
                Part.Plane(P-F,P+F,L+F,L-F,-Axis);
                Part.Plane(Q-F,Q+F,R+F,R-F,Axis);
                Part.Plane(L-F,L+F,R+F,R-F,Z);
                Part.Plane(P-F,P+F,Q+F,Q-F,-Z);
            };
            auto Course=[&](int32 Material,double Center,double Length,double Depth,double Base,double Top)
            {
                Strip(Material,Center-Length*.5,Center+Length*.5,Depth,Base,Base,Top,Top);
            };
            const double Crown=Street?197.:134.;
            for (int32 I=0;I<=Bays;++I)
            {
                const double X=Span*I;
                if (I>0 || !Street)
                {
                    Course(77,X,33.,33.,-23.,17.);
                    Course(71,X,31.,31.,17.,20.);
                    Course(77,X,25.,25.,20.,Crown);
                    Course(71,X,28.,28.,Crown-7.,Crown-3.);
                    Course(Street?82:71,X,33.,33.,Crown,Crown+4.);
                    Course(Street?82:71,X,29.,29.,Crown+4.,Crown+6.);
                }
                if (I==Bays) break;
                const double C=X+Span*.5;
                Course(77,C,Span-24.,19.,-21.,19.);
                Course(71,C,Span-24.,17.,19.,23.);
                if (Street)
                {
                    Course(77,C,Span-24.,15.,23.,183.);
                    Course(71,C,Span-24.,19.,175.,181.);
                    Course(82,C,Span-24.,22.,183.,188.);
                    Course(82,C,Span-24.,18.,188.,191.);
                }
                else
                {
                    Course(94,C,Span-24.,13.,23.,52.);
                    Course(94,C,Span-24.,13.,72.,79.);
                    for (int Sign:{-1,1})
                    {
                        for (int Band=0;Band<3;++Band)
                        {
                            const double Inset=Band==1?10.:3.5;
                            const double Run=Span*.5-12.-Inset;
                            const double Bottom=Band==0?52.:(Band==1?58.5:65.5);
                            const double Top=Band==2?72.:(Band==1?65.5:58.5);
                            Course(94,C+Sign*(Inset+.5*Run),Run,13.,Bottom,Top);
                        }
                    }
                    for (int32 Step=0;Step<18;++Step)
                    {
                        const double T=Step/18.,U=(Step+1)/18.;
                        const double P=X+12.+T*(Span-24.),Q=X+12.+U*(Span-24.);
                        const double L=99.+21.*FMath::Square(2.*T-1.),R=99.+21.*FMath::Square(2.*U-1.);
                        Strip(94,P,Q,13.,79.,79.,L,R);
                        Strip(71,P,Q,16.,L,R,L+4.,R+4.);
                        Strip(94,P,Q,18.,L+4.,R+4.,L+6.,R+6.);
                    }
                }
            }
            auto* Body=NewObject<UBoxComponent>(Yard);
            Body->SetupAttachment(Yard->GetRootComponent());
            Body->SetRelativeLocationAndRotation((A+B)*.5+Z*(Street?81.:43.),Axis.Rotation());
            Body->SetBoxExtent(FVector(.5*Span*Bays,8.,Street?108.:62.));
            Body->SetCollisionProfileName(TEXT("BlockAll"));
            Body->RegisterComponent();
        };
        Wall(FVector(-8526,-36376,-681.4),Corner,14,false);
        Wall(Corner,FVector(Corner.X,-32605,Corner.Z),13,true);
        for (auto& Pair:Parts)
            if (!Pair.Value.Tri.IsEmpty()) Pair.Value.Release(Yard,Map->MaterialAt(Pair.Key),Pair.Key!=129);
        auto* Bulb=NewObject<UPointLightComponent>(Yard);
        Bulb->SetupAttachment(Yard->GetRootComponent());
        Bulb->SetRelativeLocation(FVector(-5758,-35941,-392));
        Bulb->SetLightColor(FLinearColor(1.f,.79f,.49f));
        Bulb->SetIntensityUnits(ELightUnits::Lumens);
        Bulb->SetIntensity(840);
        Bulb->SetAttenuationRadius(565);
        Bulb->SetCastShadows(false);
        Bulb->RegisterComponent();
    }
}
