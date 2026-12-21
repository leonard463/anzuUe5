void FAnzuMenu::FState::FieldKit()
{
    using namespace AnzuMenuUI;
    Canvas->DrawRect(FLinearColor(.031f,.025f,.017f,.32f),0,0,Width,Height);
    Art(TEXT("Gear/paper"),{249,142,782,435});
    const FRect Close{951,169,43,43};
    Text(TEXT("×"),Close,30,Hit(Close,TEXT("Back"))?Sage:Gold);
    const int32 Minutes=FMath::FloorToInt(M.ClockHour*60.f)%1440;
    const FString Now=FString::Printf(TEXT("%02d:%02d"),Minutes/60,Minutes%60);
    auto Stroke=[this](FVector2f A,FVector2f B,FLinearColor C,float Weight)
    {
        Canvas->DrawLine(OX+A.X*Scale,OY+A.Y*Scale,OX+B.X*Scale,OY+B.Y*Scale,C,Weight*Scale);
    };
    auto Point=[](FVector2f Center,float Radius,float Hours)
    {
        const float Phi=UE_PI*Hours/12.f;
        return Center+FVector2f(FMath::Sin(Phi),-FMath::Cos(Phi))*Radius;
    };
    auto Arc=[&](FVector2f Center,float R,float A,float B,FLinearColor InkColor,float Pen)
    {
        const int32 N=FMath::Max(2,FMath::CeilToInt(FMath::Abs(B-A)*R/57.f));
        auto Previous=Point(Center,R,A);
        for (int32 J=1;J<=N;++J)
        {
            const auto P=Point(Center,R,FMath::Lerp(A,B,float(J)/N));
            Stroke(Previous,P,InkColor,Pen);
            Previous=P;
        }
    };
    if (Page==TEXT("FieldKit"))
    {
        Clover(303,173,47);
        Text(TEXT("散步手册"),{362,174,260,41},30,Ink,-1);
        Text(TEXT("YAMATE    /    WALK"),{364,217,229,17},12,Gold,-1);
        Text(Now+TEXT("    ·    ")+M.SkyName,{635,185,278,32},20,Sage,1);
        Fill({301,249,677,1},Gold);
        for (int32 I=0;I!=2;++I)
        {
            const float X=303.f+I*349.f;
            const FRect Card{X,272,324,200};
            const auto CardState=Hit(Card,I==0?TEXT("Equipment"):TEXT("ClockFace"));
            Fill(Card,CardState==2?Pressed:CardState?Over:FLinearColor(1.f,.991f,.911f,.66f));
            Fill({X,469,324,3},CardState?Sage:Gold);
            if (I==0)
            {
                const int32 Id=FMath::Max(1,M.Equipment[M.bAnri?1:0]);
                Image(M.Media->Image(AnzuGear::Entries[Id].Art),{X+118,282,88,88});
            }
            else
            {
                const FVector2f Center(X+162,328);
                Arc(Center,33,0,24,Gold,2);
                for (int32 J=0;J<12;++J)
                    Stroke(Point(Center,26,J*2),Point(Center,30,J*2),Sage,1.55f);
                Stroke(Center,Point(Center,18,M.ClockHour*2),Ink,3.3f);
                Stroke(Center,Point(Center,25,(M.ClockHour-FMath::FloorToFloat(M.ClockHour))*24.f),Sage,2.4f);
            }
            Text(I==0?TEXT("装备"):TEXT("冥想"),{X,375,324,43},27,CardState?Sage:Ink);
            Text(I==0?TEXT("选择随身物品"):TEXT("选择时刻与天气，穿过四叶草光门"),{X,424,324,24},15,Gold);
        }
        Text(TEXT("Tab 关闭    ·    左右选择    ·    回车进入"),{302,499,675,32},15,Ink,-1);
        return;
    }

    const FVector2f Center(467,356);
    Text(TEXT("冥想"),{687,189,194,47},32,Ink,-1);
    Text(TEXT("MEDITATION"),{689,234,175,19},12,Gold,-1);
    Text(TEXT("现在     ")+Now+TEXT("   /   ")+M.SkyName,{690,257,277,29},16,Sage,-1);
    Fill({688,294,285,1},Gold);
    const bool Tomorrow=M.TargetHour<=M.ClockHour;
    Text(Tomorrow?TEXT("明日"):TEXT("今日"),{687,303,62,28},19,Gold,-1);
    Text(FString::Printf(TEXT("%02d:00"),M.TargetHour),{683,327,189,59},46,Ink,-1);
    Link(TEXT("−"),{870,328,46,45},TEXT("DialStep"),-1,28);
    Link(TEXT("+"),{925,328,46,45},TEXT("DialStep"),1,28);
    const TCHAR* const Options[]={TEXT("自然"),TEXT("晴天"),TEXT("阴天"),TEXT("雨天")};
    for (int32 I=0;I!=4;++I)
    {
        const FRect Box{686.f+73.5f*I,393.f,66.f,35.f};
        const bool Selected=I==M.TargetWeather+1;
        const bool Hot=Hit(Box,TEXT("PrayerWeather"),I-1)!=0;
        Fill(Box,Selected?Sage:Hot?Over:FLinearColor(.74f,.627f,.392f,.17f));
        Text(Options[I],Box,16,Selected?FLinearColor::White:Ink);
    }
    const FRect Confirm{687,445,286,48};
    if (M.bCanMeditate)
    {
        const auto Hot=Hit(Confirm,TEXT("BeginMeditation"));
        Fill(Confirm,Hot?Ink:Sage);
        Text(TEXT("确认冥想"),Confirm,19,FLinearColor::White);
    }
    else
    {
        Fill(Confirm,FLinearColor(.47f,.375f,.261f,.19f));
        Text(TEXT("请在开阔处站稳并结束当前互动"),Confirm,15,Ink);
    }
    Link(TEXT("返回手册"),{681,504,106,31},TEXT("Back"),0,15);
    Text(TEXT("W 天气   Enter 确认"),{799,504,170,31},14,Gold,1);
    Arc(Center,145,0,24,Gold,1.3f);
    Arc(Center,136,18.6f,29.45f,FLinearColor(.092f,.167f,.226f),8.f);
    Arc(Center,136,5.45f,7.3f,FLinearColor(.854f,.413f,.189f),8.f);
    Arc(Center,136,7.3f,16.8f,FLinearColor(.88f,.664f,.225f),8.f);
    Arc(Center,136,16.8f,18.6f,FLinearColor(.796f,.25f,.117f),8.f);
    for (int32 I=0;I<24;++I)
    {
        const auto Tip=Point(Center,111.f,float(I));
        const bool Chosen=I==M.TargetHour;
        if (Chosen) Arc(Tip,14,0,24,Sage,2.25f);
        Text(FString::Printf(TEXT("%02d"),I),{Tip.X-14,Tip.Y-13,28,26},Chosen?17:14,Chosen?Sage:Ink);
        Stroke(Point(Center,125,I),Point(Center,I%3?129:132,I),Gold,I%3?1.3f:2.2f);
    }
    Stroke(Point(Center,21,M.TargetHour+12),Point(Center,91,M.TargetHour),Sage,3.62f);
    Stroke(Point(Center,74,M.ClockHour),Point(Center,87,M.ClockHour),Gold,3.1f);
    Arc(Center,4.12f,0,24,Gold,8.f);
    Text(TEXT("拖动时针或滚动鼠标滚轮"),{286,512,361,26},15,Gold);
}
