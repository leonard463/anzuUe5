            struct FSeatShot
            {
                const TCHAR* Label;
                FVector Foot,Eye,Target;
                const TCHAR* Key;
            };
            static const FSeatShot Checks[]={
                {TEXT("Bed"),{-7285,-32034,-210.4},{-7389,-32149,-60},{-7182,-31990,-128},TEXT("Y")},
                {TEXT("Chair"),{-7561,-32241,-641.4},{-7389,-32235,-507},{-7561,-32169,-568},TEXT("B")},
                {TEXT("Sofa"),{-6714,-32200,-641.4},{-6514,-32088,-528},{-6714,-32241,-565},TEXT("Y")},
                {TEXT("Lounge"),{-6714,-32200,-641.4},{-6480,-32192,-556},{-6714,-32253,-574},TEXT("B")},
                {TEXT("Bench"),{-6215,-35436,-679.2},{-6019,-35350,-570},{-6215,-35522,-602},TEXT("B")},
                {TEXT("RightBed"),{-6781,-32054,-210.4},{-6630,-32130,-62},{-6873,-31990,-125},TEXT("Y")},
                {TEXT("Couch"),{-7657,-31157,-641.4},{-7936,-31244,-544},{-7716,-31110,-560},TEXT("Y")},
                {TEXT("Recline"),{-7892,-31815,-641.4},{-8054,-31766,-530},{-7892,-31877,-564},TEXT("Y")},
                {TEXT("Park"),{-2790,-2400,-84.5},{-2510,-2350,31},{-2770,-2493,0},TEXT("B")},
                {TEXT("Pew"),{-6101,-1420,141},{-6190,-1682,229},{-6040,-1430,205},TEXT("B")},
                {TEXT("Garden"),{-6215,-35432,-679.2},{-6144,-35202,-548},{-6215,-35521,-593},TEXT("Y")},
                {TEXT("SeatEnd"),{-7982,-32159,-641.4},{-7840,-32203,-520},{-8004,-32072,-558},TEXT("B")},
                {TEXT("Guest"),{-7910,-32152,-210.4},{-7650,-31955,-76},{-8034,-32122,-125},TEXT("Y")},
                {TEXT("West"),{-8330,-32049,-210.4},{-8450,-31935,-57},{-8284,-32180,-125},TEXT("Y")},
                {TEXT("East"),{-6037,-32049,-210.4},{-6220,-31902,-57},{-6037,-32180,-125},TEXT("Y")},
                {TEXT("Reading"),{-6680,-31160,-210.4},{-6655,-31370,-88},{-6576,-31160,-131},TEXT("B")},
                {TEXT("Study"),{-7786,-32338,-210.4},{-7612,-32271,-101},{-7790,-32270,-125},TEXT("B")},
                {TEXT("Settee"),{-8556,-32297,-210.4},{-8440,-32165,-67},{-8590,-32380,-126},TEXT("Y")},
                {TEXT("ChairBack"),{-7672,-32243,-641.4},{-7672,-32355,-399},{-7671,-32161,-571},TEXT("B")},
                {TEXT("Table"),{-7782,-32242,-641.4},{-7840,-32387,-398},{-7782,-32151,-570},TEXT("Y")},
                {TEXT("Footboard"),{-7140,-32150,-210.4},{-7355,-32244,-46},{-7142,-32084,-126},TEXT("Y")},
                {TEXT("LeftDesk"),{-7302,-31318,-210.4},{-7537,-31414,-78},{-7370,-31243,-114},TEXT("B")},
                {TEXT("RightDesk"),{-7147,-31313,-210.4},{-6948,-31414,-78},{-7091,-31245,-114},TEXT("Y")},
                {TEXT("NorthSeat"),{-6796,-32042,-641.4},{-6925,-32119,-511},{-6789,-31967,-554},TEXT("B")},
                {TEXT("Armrest"),{-7830,-31318,-641.4},{-7538,-31266,-526},{-7716,-31402,-576},TEXT("Y")},
                {TEXT("GardenSeat"),{-5860,-32865,-679.2},{-6080,-32917,-569},{-5860,-32781,-600},TEXT("B")},
                {TEXT("South"),{-7893,-32241,-641.4},{-7807,-32364,-397},{-7893,-32152,-558},TEXT("B")},
                {TEXT("North"),{-7561,-31800,-641.4},{-7389,-31783,-507},{-7561,-31877,-568},TEXT("B")},
                {TEXT("Inner"),{-7672,-31800,-641.4},{-7600,-31685,-422},{-7671,-31900,-566},TEXT("Y")},
                {TEXT("Middle"),{-7782,-31800,-641.4},{-7800,-31685,-420},{-7782,-31900,-566},TEXT("B")},
                {TEXT("SeatEndTwo"),{-7968,-31886,-641.4},{-7840,-31788,-460},{-8004,-31971,-558},TEXT("Y")},
                {TEXT("Aisle"),{-7033,-32068,-210.4},{-6865,-32234,-67},{-7145,-32021,-124},TEXT("Y")}
            };
            static int32 Index=0,Frame=-44;
            static FString Folder;
            static const bool bMetrics=FParse::Param(FCommandLine::Get(),TEXT("AnzuMetrics"));
            const int32 Samples=bMetrics && Index>=UE_ARRAY_COUNT(Checks)?6:1;
            for (int32 Sample=0;Sample<Samples;++Sample)
            {
            if (Index>=UE_ARRAY_COUNT(Checks)*(bMetrics?4:1))
            {
                if (++Frame==4) FPlatformMisc::RequestExit(false);
                break;
            }
            else
            {
                const auto& Shot=Checks[Index%UE_ARRAY_COUNT(Checks)];
                const int32 Suit=Index/UE_ARRAY_COUNT(Checks);
                if (Frame==-44)
                {
                    GetCharacterMovement()->DisableMovement();
                    View->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
                    View->SetFieldOfView(70);
                    Figure->SetVisibility(true);
                    Rig->ViewScale(75,true);
                    FParse::Value(FCommandLine::Get(),TEXT("AnzuOutput="),Folder);
                }
                if (Frame<=0)
                {
                    View->SetWorldLocationAndRotation(Shot.Eye,(Shot.Target-Shot.Eye).Rotation());
                    SetActorLocation(Shot.Foot+FVector(0,0,73.5));
                    Heading=(Shot.Foot-Shot.Target).Rotation().Yaw;
                    Figure->SetWorldLocationAndRotation(Shot.Foot,FRotator(0,Heading,0));
                    if (Frame==0) Rig->SetAnri(Suit>=2);
                    Rig->Pose(TEXT("idle"),.05f,(Suit&1)!=0,(Suit==1||Suit==2));
                }
                if (!Frame)
                {
                    const bool bFound=Rest->Use(FName(Shot.Key),Shot.Foot,Heading);
                    UE_LOG(LogTemp,Display,TEXT("SEAT %d %s %s %d"),Index,Shot.Label,*Rest->Activity().ToString(),int32(bFound));
                }
                if (Frame>=0)
                {
                    if (Frame==75) Rest->Leave();
                    const bool bPlaying=Rest->Tick(.05f,false,(Suit&1)!=0,(Suit==1||Suit==2),*Rig,Heading);
                    if (bPlaying)
                    {
                        double Lowest=10000;
                        for (int32 I=0;I<Figure->GetNumSections();++I)
                        {
                            const auto* Section=Figure->GetProcMeshSection(I);
                            if (Section && Section->bSectionVisible)
                                for (const auto& V:Section->ProcVertexBuffer) Lowest=FMath::Min(Lowest,double(V.Position.Z));
                        }
                        const double Floor=Shot.Foot.Z-2.1;
                        FString Row=FString::Printf(TEXT("%d,%d,%.2f"),Index,Frame,Lowest+Figure->GetComponentLocation().Z-Floor);
                        for (int32 I:{5,6,7,8,9,10,11,12,128,216,237})
                        {
                            const FVector P=Rig->JointWorld(I).GetLocation();
                            Row+=FString::Printf(TEXT(",%.2f,%.2f,%.2f"),P.X,P.Y,P.Z-Floor);
                        }
                        UE_LOG(LogTemp,Display,TEXT("SEATXYZ %s"),*Row);
                        if (Suit==0 && (Frame==14||Frame==31||Frame==60||Frame==87||Frame==94 ||
                            (Index<8 && (Frame==7||Frame==21||Frame==26||Frame==44||Frame==78||Frame==101||Frame==107||Frame==116))))
                            FScreenshotRequest::RequestScreenshot(Folder/FString::Printf(TEXT("%s%d.png"),Shot.Label,Frame),false,false);
                    }
                    if (Frame>=75 && !bPlaying) { ++Index; Frame=-1; }
                }
                ++Frame;
            }
            }
