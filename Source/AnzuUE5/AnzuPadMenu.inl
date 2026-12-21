void FAnzuMenu::FState::PadPage()
{
    using namespace AnzuMenuUI;
    const auto& ConfigPad=M.Pad;
    const auto Option=[&](float X,float W,int32 PageId,const TCHAR* Caption)
    {
        const FRect Box{X,213.f,W,34.f};
        if (ControlsPage==PageId)
        {
            Fill(Box,Sage);
            Text(Caption,Box,16,FLinearColor::White);
        }
        else { Link(Caption,Box,TEXT("ControlsPage"),PageId,16); }
    };
    Option(221,176,0,TEXT("键盘与鼠标"));
    Option(448,176,3,TEXT("手柄设置"));
    Option(652,176,4,TEXT("步行按键"));
    Option(856,176,5,TEXT("驾驶按键"));
    Fill({223,254,835,1},Gold);
    if (ControlsPage==3)
    {
        const TCHAR* const Titles[]={TEXT("视角灵敏度"),TEXT("转向灵敏度"),TEXT("左摇杆死区"),TEXT("右摇杆死区"),TEXT("扳机死区")};
        for (int32 I=0;I<5;++I)
        {
            const float Y=263.f+39*I;
            const int32 Index=4+I;
            const float T=Fraction(Index);
            const int32 Value=FMath::RoundToInt(100.f*(I==0?ConfigPad.Sensitivity:I==1?ConfigPad.Turn:I==2?ConfigPad.MoveDead:I==3?ConfigPad.LookDead:ConfigPad.TriggerDead));
            Text(Titles[I],{225,Y,165,35},16,Ink,-1);
            const int32 Hot=Hit({402,Y,480,35},TEXT("Volume"),Index);
            Art(TEXT("config_slider_rail"),{402,Y+17,480,2});
            Fill({402,Y+17,480*T,2},Sage);
            Art(Slider==Index?TEXT("config_slider_on"):Hot?TEXT("config_slider_over"):TEXT("config_slider_normal"),{390+480*T,Y+5,25,25});
            Text(FString::Printf(TEXT("%d %%"),Value),{909,Y,95,35},16,Ink,1);
        }
        const auto Pick=[&](float X,const TCHAR* Label,FName Command,const TCHAR* Value)
        {
            Text(Label,{X,468,164,39},16,Ink,-1);
            Fill({X+142,468,220,39},FLinearColor(1,1,1,.76f));
            Link(Value,{X+142,468,220,39},Command,0,16);
        };
        Pick(225,TEXT("垂直视角"),TEXT("PadInvert"),ConfigPad.bInvert?TEXT("反转"):TEXT("正常"));
        Pick(683,TEXT("油门 / 刹车"),TEXT("PadSwap"),ConfigPad.bSwap?TEXT("LT / RT"):TEXT("RT / LT"));
        Text(TEXT("左摇杆或十字键选择    ·    左右调节    ·    A 确认    ·    B 返回    ·    LB / RB 翻页"),{209,515,861,29},14,Sage);
    }
    else
    {
        const bool Driving=ControlsPage==5;
        const TCHAR* const Feet[]={TEXT("跳跃"),TEXT("滑铲 / 蹲下"),TEXT("互动 / 上车"),TEXT("坐下"),TEXT("表情与动作"),TEXT("跑步"),
            TEXT("地图"),TEXT("摄影"),TEXT("换装"),TEXT("切换角色"),TEXT("骑猪 / 投币"),TEXT("转身 / 看海报")};
        const TCHAR* const Ride[]={TEXT("紧急制动"),TEXT("视角回正"),TEXT("下车"),TEXT("切换视角"),
            TEXT("自动驾驶"),TEXT("站蹬 / 氮气"),TEXT("返回道路"),TEXT("隐藏界面")};
        const int32 Rows=Driving?4:6;
        for (int32 I=0;I<FAnzuPad::Actions(Driving).Num();++I)
        {
            const float X=223.f+I/Rows*442,Y=265.f+I%Rows*40;
            Text(Driving?Ride[I]:Feet[I],{X,Y,160,32},16,Ink,-1);
            const FRect Box{X+170,Y,214,32};
            Fill(Box,PadEdit==I?Over:FLinearColor(1,1,1,.76f));
            Fill({X+170,Y+31,214,1},Gold);
            Link(PadEdit==I?FString(TEXT("按手柄新键")):FAnzuPad::Name(ConfigPad.Binding(Driving,I)),Box,TEXT("PadBind"),I,16);
        }
        if (Driving)
        {
            Text(TEXT("左摇杆转向    ·    右摇杆环视    ·    反向扳机减速，停车后倒车"),{224,441,823,31},16,Sage);
            Text(TEXT("自动驾驶中切换视角可从副驾驶看司机，单座赛车切到侧视角。"),{224,475,823,31},15,Ink);
        }
        Text(PadEdit>=0?TEXT("按 Menu 或 Esc 取消改键，重复按键会自动对调。"):
            Driving?TEXT("步行与驾驶的按键分别保存。"):TEXT("LT 持帽    ·    RT 投掷    ·    Menu 菜单    ·    View 随身工具    ·    摄影时按 X 拍照"),
            {205,512,868,31},14,Sage);
    }
    Fill({196,553,888,1},Gold);
    Link(TEXT("重置手柄设置"),{208,576,173,36},TEXT("PadReset"),0,16);
    Link(TEXT("上一页"),{763,576,107,36},TEXT("ControlsPage"),ControlsPage==3?5:ControlsPage-1);
    Text(FString::Printf(TEXT("%d / 3"),ControlsPage-2),{876,576,76,36});
    Link(TEXT("下一页"),{955,576,107,36},TEXT("ControlsPage"),ControlsPage==5?3:ControlsPage+1);
}

float FAnzuMenu::FState::Fraction(int32 Index) const
{
    switch (Index)
    {
        case 0: return M.Music;
        case 1: return M.Voice;
        case 2: return M.MenuVolume;
        case 3: return (M.Sensitivity-.2f)/2.8f;
        case 4: return (M.Pad.Sensitivity-.2f)/2.8f;
        case 5: return (M.Pad.Turn-.4f)/1.4f;
        case 6: return M.Pad.MoveDead/.45f;
        case 7: return M.Pad.LookDead/.45f;
        case 8: return M.Pad.TriggerDead/.35f;
        default: return M.EngineVolume;
    }
}

void FAnzuMenu::FState::SetFraction(int32 Index,float T)
{
    T=FMath::Clamp(T,0.f,1.f);
    const auto Snap=[&](int32 Start,int32 Steps,int32 Unit)
    {
        return (Start+FMath::RoundToInt(T*Steps)*Unit)/100.f;
    };
    switch (Index)
    {
        case 3: M.Sensitivity=Snap(20,56,5); return;
        case 4: M.Pad.Sensitivity=Snap(20,56,5); return;
        case 5: M.Pad.Turn=Snap(40,28,5); return;
        case 6: M.Pad.MoveDead=Snap(0,45,1); return;
        case 7: M.Pad.LookDead=Snap(0,45,1); return;
        case 8: M.Pad.TriggerDead=Snap(0,35,1); return;
        case 9: M.EngineVolume=T; return;
        default: break;
    }
    float& V=Index==0?M.Music:Index==1?M.Voice:M.MenuVolume;
    if (V!=T) { V=T; M.Action(TEXT("sound")); }
}

void FAnzuMenu::FState::Controller(APlayerController* PC,float Dt)
{
    const auto Press=[&](FKey K){ return PC->WasInputKeyJustPressed(K); };
    const auto Held=[&](FKey K){ return PC->IsInputKeyDown(K); };
    if (PadEdit>=0)
    {
        const FKey Button=M.Pad.Hit(PC);
        if (Press(EKeys::Escape) || Press(EKeys::Gamepad_Special_Right) || Press(EKeys::RightMouseButton)) { PadEdit=-1; }
        else if (Button.IsValid())
        {
            M.Pad.Assign(ControlsPage==5,PadEdit,Button);
            PadEdit=-1;
            SaveSettings();
            M.Media->Sound(TEXT("conf"));
        }
        return;
    }
    if (Press(EKeys::Gamepad_FaceButton_Right) || Press(EKeys::Gamepad_Special_Right))
    {
        M.Media->Sound(TEXT("sub"));
        Back();
        return;
    }
    if (Editing>=0) { return; }
    if (Press(EKeys::Gamepad_Special_Left) && Question.IsEmpty())
    {
        if (Page==TEXT("Menu")) { Execute(TEXT("Tab")); }
        else if (AnzuMenuUI::IsSettings(Page))
        {
            Change(Page==TEXT("Config")?TEXT("Sound"):Page==TEXT("Sound")?TEXT("Graphics"):Page==TEXT("Graphics")?TEXT("Display"):TEXT("Config"));
        }
        else if (Page==TEXT("FieldKit")) { Change(TEXT("Walk")); }
        return;
    }
    if (Question.IsEmpty() && (Press(EKeys::Gamepad_LeftShoulder) || Press(EKeys::Gamepad_RightShoulder)))
    {
        const int32 Dir=Press(EKeys::Gamepad_LeftShoulder)?-1:1;
        if (Page==TEXT("Meditation")) { Execute(TEXT("DialStep"),Dir); }
        else if (Page==TEXT("Config")) { Execute(TEXT("ControlsPage"),(ControlsPage+Dir+6)%6); }
        else { Step(Dir); }
        return;
    }
    if (Page==TEXT("Map")) { MapTime+=Dt; }
    if (Page==TEXT("Title"))
    {
        SceneTime+=Dt;
        if (SceneTime>=12.f) { Step(1); }
    }
    if (Targets.IsEmpty()) { return; }
    const bool Confirm=Press(EKeys::Gamepad_FaceButton_Bottom);
    const bool Start=!Targets.IsValidIndex(Focus);
    if (Start) { Focus=Question.IsEmpty()?0:Targets.Num()-1; }
    if (Confirm)
    {
        const FTarget T=Targets[Focus];
        if (T.Command!=TEXT("Volume"))
        {
            M.Media->Sound(!Question.IsEmpty()?TEXT("conf"):Page==TEXT("Title")?TEXT("main"):TEXT("sub"));
            Execute(T.Command,T.Value);
        }
        return;
    }
    const FVector2D Stick=M.Pad.Move;
    const int32 X=int32(Held(EKeys::Gamepad_DPad_Right) || Stick.X>.53)-int32(Held(EKeys::Gamepad_DPad_Left) || Stick.X<-.53);
    const int32 Y=int32(Held(EKeys::Gamepad_DPad_Down) || Stick.Y<-.53)-int32(Held(EKeys::Gamepad_DPad_Up) || Stick.Y>.53);
    const int32 Dir=X && (!Y || FMath::Abs(Stick.X)>FMath::Abs(Stick.Y))?X:2*Y;
    RepeatDelay-=Dt;
    if (!Dir) { LastDirection=0; return; }
    if (Dir==LastDirection && RepeatDelay>0.f) { return; }
    RepeatDelay=Dir==LastDirection?.115f:.34f;
    LastDirection=Dir;
    if (Start) { return; }
    const FTarget& T=Targets[Focus];
    if (FMath::Abs(Dir)==1 && T.Command==TEXT("Volume"))
    {
        const int32 Steps[]={20,20,20,56,56,28,45,45,35,20};
        SetFraction(T.Value,Fraction(T.Value)+float(Dir)/Steps[T.Value]);
        SaveSettings();
        return;
    }
    const auto Center=[](const FRect& Box){ return FVector2D(Box.X+.5*Box.W,Box.Y+.5*Box.H); };
    const FVector2D Origin=Center(T.Area);
    const FVector2D Axis(FMath::Abs(Dir)==1?Dir:0,Dir/2);
    double Best=1.e30;
    int32 Chosen=Focus;
    for (int32 I=0;I<Targets.Num();++I)
    {
        if (I==Focus) { continue; }
        const FVector2D D=Center(Targets[I].Area)-Origin;
        const double Along=D.Dot(Axis);
        if (Along<3.*Scale) { continue; }
        const double Side=FMath::Abs(D.X*Axis.Y-D.Y*Axis.X);
        const double Score=Along+Side*2.7+Side*Side/FMath::Max(Along,20.);
        if (Score<Best) { Best=Score; Chosen=I; }
    }
    if (Chosen==Focus)
    {
        Chosen=(Focus+(Dir<0?-1:1)+Targets.Num())%Targets.Num();
    }
    if (Chosen!=Focus)
    {
        Focus=Chosen;
        M.Media->Sound(TEXT("over"));
    }
}
