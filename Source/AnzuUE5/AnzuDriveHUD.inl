        const auto& Drive=*Map->Fleet;
        const auto& Vehicle=Drive.Car();
        const bool bChair=Vehicle.Kind==EAnzuVehicle::Chair;
        const bool bBike=Vehicle.Kind==EAnzuVehicle::Bicycle;
        const bool bMoving=Drive.Phase==EAnzuDriveState::Run;
        const auto Button=[&](FKey K){ return Menu->Hint(K); };
        const float R=Drive.BoostEffect();
        const FLinearColor Ice(.18f,.91f,1.f,1.f),Sunset(1.f,.61f,.24f,1.f);
        if (bChair && R>.015f)
        {
            FRandomStream Noise(7723+int32(Drive.Age*16.));
            const float X0=W*.5f-Drive.Lock*W*.13f,Y0=H*.464f;
            for (int32 I=0;I<118;++I)
            {
                const float Alpha=(I+Noise.FRand())*(UE_TWO_PI/118.f);
                const float X=FMath::Cos(Alpha)*W*.57f,Y=FMath::Sin(Alpha)*H*.64f;
                const float Reach=FMath::Min((X>=0.f?W-X0:X0)/FMath::Max(.01f,FMath::Abs(X)),
                    (Y>=0.f?H-Y0:Y0)/FMath::Max(.01f,FMath::Abs(Y)));
                const float T=Reach*(1.f-R*Noise.FRandRange(.09f,I%6?.29f:.48f));
                const float Weight=Noise.FRandRange(.87f,I%4?2.4f:7.f);
                FLinearColor C=I%9==0?Ice:I%4?FLinearColor::White:FLinearColor(.011f,.022f,.064f);
                for (int32 J=0;J<5;++J)
                {
                    const float A=FMath::Lerp(T,Reach,J*.2f),B=FMath::Lerp(T,Reach,(J+1)*.2f);
                    C.A=R*(.25f+.126f*J);
                    HUD->DrawLine(X0+X*A,Y0+Y*A,X0+X*B,Y0+Y*B,C,S*Weight*(.2f+J*.23f));
                }
            }
        }
        const float X=W-268.f*S,Y=H-154.f*S;
        const FLinearColor Accent=Drive.bObstructed?Sunset:bChair?Ice:Green;
        HUD->DrawRect(Ink,X,Y,238*S,124*S);
        HUD->DrawRect(Accent,X,Y,4*S,124*S);
        Label(Vehicle.Name,X+120*S,Y+21*S,.93f,Milk);
        Label(FString::Printf(TEXT("%03d"),FMath::RoundToInt32(FMath::Abs(Drive.Speed)*.036)),X+75*S,Y+69*S,2.05f,FLinearColor::White);
        Label(TEXT("km/h"),X+157*S,Y+76*S,.76f,Milk);
        FString Mode=Drive.Speed< -3.?TEXT("R"):Drive.bAuto?TEXT("A"):bBike?TEXT("B"):bChair?TEXT("N2"):
            FString::FromInt(Drive.Gear());
        Label(Mode,X+206*S,Y+66*S,1.16f,Accent);
        const float Power=bChair?Drive.Energy:bBike?FMath::Min(1.,FMath::Abs(Drive.Speed)*.036/(28.+16.*Drive.Standing())):Drive.Revs();
        for (int32 I=0;I<25;++I)
        {
            FLinearColor C=I+.2f>Power*25.f?FLinearColor(1,1,1,.16f):bChair && Drive.bCooling?Sunset:I>21 && !bChair?Sunset:Accent;
            HUD->DrawRect(C,X+(17.f+8.4f*I)*S,Y+103.f*S,6.5f*S,6.f*S);
        }
        FString Status;
        if (!bMoving)
        {
            Status=Drive.Phase==EAnzuDriveState::Approach?TEXT("前往驾驶位"):Drive.Phase==EAnzuDriveState::Leave?TEXT("下车"):Vehicle.HasDoor()?TEXT("开门上车"):bBike?TEXT("上车"):TEXT("入座");
        }
        else if (Drive.bStopping) { Status=TEXT("正在停车"); }
        else if (Drive.bObstructed) { Status=TEXT("请移至开阔路面"); }
        else if (Drive.bAuto)
        {
            Status=Drive.View==EAnzuView::Passenger?(Vehicle.HasDoor()?TEXT("自动驾驶  ·  副驾驶"):TEXT("自动驾驶  ·  侧视")):TEXT("自动驾驶");
        }
        else if (bBike && Drive.Standing()>.2) { Status=TEXT("站立冲刺"); }
        else if (bChair) { Status=Drive.bCooling?TEXT("氮气回充"):R>.12f?TEXT("氮气冲刺！"):TEXT("氮气就绪"); }
        if (!Status.IsEmpty())
        {
            HUD->DrawRect(Ink,X,Y-42*S,238*S,37*S);
            Label(Status,X+119*S,Y-24*S,.88f,Accent);
        }
        if (bMoving)
        {
            FString Hint=Button(EKeys::F)+TEXT(" 下车     ")+Button(EKeys::V)+TEXT(" 视角     ")+Button(EKeys::SpaceBar)+TEXT(" 刹车");
            if (bBike) { Hint+=TEXT("     ")+Button(EKeys::LeftShift)+TEXT(" 站蹬"); }
            if (bChair) { Hint+=TEXT("     ")+Button(EKeys::LeftShift)+TEXT(" 氮气"); }
            if (Vehicle.IsCar()) { Hint+=TEXT("     ")+Button(EKeys::B)+(Drive.bAuto?TEXT(" 接管"):TEXT(" 自动驾驶")); }
            Hint+=TEXT("     ")+Button(EKeys::R)+TEXT(" 返回道路     ")+Button(EKeys::F2)+TEXT(" 摄影");
            float TW=0,TH=0;
            HUD->GetTextSize(Hint,TW,TH,Media->Font(),.88f*S);
            HUD->DrawRect(Ink,32*S,H-74*S,TW+34*S,44*S);
            Label(Hint,49*S+TW*.5f,H-52*S,.88f,Milk);
        }
