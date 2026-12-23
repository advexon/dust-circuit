#include "CircuitHUD.h"
#include "CircuitDriveAudio.h"
#include "CircuitInterface.h"
#include "CircuitOptions.h"
#include "CircuitRaceView.h"
#include "CircuitOnline.h"
#include "CircuitPractice.h"
#include "CanvasItem.h"
#include "GlobalRenderResources.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "GameFramework/GameUserSettings.h"
#include "WheeledVehiclePawn.h"
#include "ChaosWheeledVehicleMovementComponent.h"
#include "Engine/Texture2D.h"

void ACircuitHUD::DrawScrim(FVector2D P,FVector2D Size,float S,FLinearColor Start,FLinearColor End,bool Horizontal)
{
    const FVector2D TL=P*S,TR=(P+FVector2D(Size.X,0))*S;
    const FVector2D BL=(P+FVector2D(0,Size.Y))*S,BR=(P+Size)*S;
    FCanvasUVTri A{},B{};
    A.V0_Pos=TL; A.V1_Pos=TR; A.V2_Pos=BL;
    B.V0_Pos=BL; B.V1_Pos=TR; B.V2_Pos=BR;
    A.V0_Color=Start; A.V1_Color=B.V1_Color=Horizontal?End:Start;
    A.V2_Color=B.V0_Color=Horizontal?Start:End; B.V2_Color=End;
    const TArray<FCanvasUVTri> Triangles{A,B};
    FCanvasTriangleItem Item(Triangles,GWhiteTexture);
    Item.BlendMode=SE_BLEND_Translucent;
    Canvas->DrawItem(Item);
}

void ACircuitHUD::PanelButton(FName Id,const FString& Caption,const FString& Key,FVector2D P,FVector2D Size,
                             float S,bool Primary,bool Interactive)
{
    using namespace CircuitInterface;
    const bool Hover=Interactive && HitBoxesOver.Contains(Id);
    const auto Fill=Primary?(Hover?Paper:Amber):(Hover?Color(0x40505d):Color(0x22303a));
    DrawRect(Fill,P.X*S,P.Y*S,Size.X*S,Size.Y*S);
    const float Font=Primary?26.f:Size.Y<35?16.f:19.f;
    DrawLabel(Caption,P+FVector2D(Primary?16:11,(Size.Y-Font)*.5f-1),Font,S,Primary?Carbon:Paper,TEXT("Bold"));
    const float Badge=FMath::Max(22.f,10.f+Key.Len()*8.f);
    const FVector2D Cap=P+FVector2D(Size.X-8-Badge,(Size.Y-22)*.5f);
    DrawRect(Primary?Color(0x1c252d):Carbon,Cap.X*S,Cap.Y*S,Badge*S,22*S);
    DrawLabel(Key,Cap+FVector2D(Badge*.5f,3),14,S,Primary?Paper:Muted,TEXT("Bold"),.5f);
    if(Interactive) AddHitBox(P*S,Size*S,Id,true,10);
}

void ACircuitHUD::DrawInstruments(const FCircuitRaceView& Race,float S)
{
    using namespace CircuitInterface;
    const auto& Local=Race.Rigs[Race.LocalId];
    const auto& Rig=Race.Rigs[Race.Watched];
    const auto* Car=Rig.Car.Get();
    if(!Car) return;
    const bool Live=Local.Alive();
    const auto* Driver=Cast<ACircuitDriver>(PlayerOwner);
    const bool Pad=Driver && Driver->UsingGamepad();
    const bool Contrast=Driver && Driver->HighContrast();
    const bool OwnCar=Live && Race.Watched==Race.LocalId;
    const bool ShowBoost=!IsA<ACircuitPracticeHUD>();
    const bool Boosting=ShowBoost && Rig.BoostActive;
    const bool Locked=Rig.BoostLocked;
    const float Charge=FMath::Clamp(Rig.BoostCharge,0.f,100.f);
    const float Hull=FMath::Clamp(Rig.Hull,0.f,100.f);
    const auto Health=Hull<30 ? Danger : Hull<55 ? Amber : Mint;
    const auto Energy=Locked ? Amber : Boosting ? Ice : Color(0x9abace);
    const auto Glass=Color(0x0c1116,Contrast?.99f:.90f);
    const auto Etch=Color(Contrast?0x657580:0x42505a);
    const auto Dim=Color(Contrast?0xe2e7e9:0xaeb9c2);

    // Chaos supplies live readouts locally. Simulated proxies already receive
    // the host's gearbox and shaft speed in the audio component's snapshot.
    int32 Speed=FMath::RoundToInt(Car->GetVelocity().Size2D()*.036);
    float RotationSpeed=0.f,Limit=0.f;
    int32 Gear=0;
    if(const auto* Wheels=Cast<UChaosWheeledVehicleMovementComponent>(Car->GetVehicleMovementComponent())) {
        Limit=Wheels->GetEngineMaxRotationSpeed();
        Gear=Wheels->GetCurrentGear();
        RotationSpeed=Wheels->GetEngineRotationSpeed();
    }
    if(GetNetMode()==NM_Client) {
        if(const auto* Audio=Car->FindComponentByClass<UCircuitDriveAudio>()) {
            const auto& Sample=Audio->Powertrain();
            Gear=Sample.Gear;
            RotationSpeed=Sample.Rpm;
            Speed=FMath::RoundToInt(Sample.SpeedCm*.036);
        }
    }
    const float Rev=Limit>0.f?FMath::Clamp(RotationSpeed/Limit,0.f,1.f):0.f;
    // Chaos can select reverse while the grid hold brakes on an incline.
    // No gear is available to the driver until the lights go out.
    if(Race.Stage==ECircuitStage::Countdown) Gear=0;
    // Unreal selects reverse the moment the brake is pressed, at any speed.
    // Until the buggy actually rolls back, show the gear it is slowing in.
    if(GearCar.Get()!=Car) {GearCar=const_cast<AWheeledVehiclePawn*>(Car);ForwardGear=1;}
    if(Gear>0) ForwardGear=Gear;
    else if(Gear<0 && FVector::DotProduct(Car->GetVelocity(),Car->GetActorForwardVector())>140.) {
        ForwardGear=FMath::Min(ForwardGear,1+Speed/28);
        Gear=ForwardGear;
    }
    const bool Miles=Driver && Driver->UseMiles();
    if(Miles) Speed=FMath::RoundToInt(Speed*.621371f);
    const auto ShiftColor=Rev>.87f?Danger:Amber;
    const float L=24,T=Canvas->SizeY/S-184;
    auto Label=[&](const FString& Str,float X,float Y,float Font,FLinearColor Ink,FName Face=TEXT("Bold"),float Anchor=0.f){
        DrawLabel(Str,{L+X,T+Y},Font,S,Ink,Face,Anchor);
    };

    // Draw the two dark, chamfered instrument faces, fine dividers, tacho
    // lights and meter tracks together. The lower row shares a baseline.
    TArray<FCanvasUVTri> Mesh;
    Mesh.Reserve(188);
    auto Face=[&](FVector2D A,FVector2D B,FVector2D C,FLinearColor Ink) {
        auto& Tri=Mesh.AddDefaulted_GetRef();
        Tri.V0_Pos=(A+FVector2D(L,T))*S;
        Tri.V1_Pos=(B+FVector2D(L,T))*S;
        Tri.V2_Pos=(C+FVector2D(L,T))*S;
        Tri.V0_Color=Tri.V1_Color=Tri.V2_Color=Ink;
    };
    auto Box=[&](float X,float Y,float Width,float Depth,FLinearColor Ink) {
        if(Width<=0 || Depth<=0) return;
        Face({X,Y},{X+Width,Y},{X,Y+Depth},Ink);
        Face({X,Y+Depth},{X+Width,Y},{X+Width,Y+Depth},Ink);
    };
    auto Plate=[&](float X,float Y,float Width,float Depth,FLinearColor Ink) {
        constexpr float Cut=9;
        Box(X,Y+Cut,Width,Depth-Cut*2,Ink);
        Box(X,Y,Width-Cut,Cut,Ink);
        Box(X+Cut,Y+Depth-Cut,Width-Cut,Cut,Ink);
        Face({X+Width-Cut,Y},{X+Width,Y+Cut},{X+Width-Cut,Y+Cut},Ink);
        Face({X,Y+Depth-Cut},{X+Cut,Y+Depth-Cut},{X+Cut,Y+Depth},Ink);
    };
    constexpr float LeftSpan=149,RightX=152,RightSpan=182;
    const float Base=ShowBoost?160:121;
    Plate(0,0,LeftSpan,Base,Glass);
    Box(0,0,LeftSpan-9,1,Etch);
    Box(0,0,33,2,Boosting?Ice:Amber);
    // A fixed-pitch rev ladder distinguishes throttle from road speed.
    constexpr float Pitch=5.35f;
    for(int32 I=0;I<24;++I) {
        const bool Lit=Rev*24.f>I+.5f;
        const auto Ink=Lit?(I>=21?Danger:I>=18?Amber:Paper):(I>=21?Color(0x70443b):Etch);
        const float X=11.f+Pitch*I;
        Box(X,25,Pitch-1.3f,6,Ink);
        if(I%6==0) Box(X,33,1,3,Dim);
    }
    Box(137,33,1,3,Dim);
    Box(105,46,31,37,ShiftColor);
    Box(106,47,29,35,Color(0x131c23));
    // Selection and the item's remaining charges are separate fields.
    if(Live) {
        Plate(RightX,0,RightSpan,160,Glass);
        Box(RightX,0,RightSpan-9,1,Etch);
        Box(162,26,162,1,Rail);
        for(int32 I=0;I<Local.SlotCount;++I) {
            const bool Active=I==Local.Selected;
            const float X=161+I*56;
            Box(X,34,52,54,Active?Color(0x433929):Color(0x1c2730));
            Box(X,34,52,Active?2:1,Active?Amber:Etch);
            if(Active) {
                Box(X,79,1,9,Amber);
                Box(X,87,8,1,Amber);
                Box(X+51,79,1,9,Amber);
                Box(X+44,87,8,1,Amber);
            }
            if(!Local.Slots[I].Charges) Box(X+21,66,10,1,Etch);
        }
    } else {
        // No inventory details are exposed when following another driver.
        Plate(RightX,71,RightSpan,89,Glass);
        Box(RightX,71,RightSpan-9,1,Etch);
    }
    Box(162,117,162,1,Rail);
    auto Meter=[&](float X,float Width,float Percent,FLinearColor Ink) {
        const float Fill=Width*Percent*.01f;
        Box(X,145,Width,5,Etch);
        Box(X,145,Fill,5,Ink);
        for(int32 I=1;I<4;++I) Box(X+Width*I*.25f,145,1,5,Carbon);
    };
    Meter(162,162,Hull,Health);
    if(ShowBoost) {
        Box(11,117,127,1,Rail);
        Meter(11,127,Charge,Energy);
        // The first mark is the restart threshold after draining the tank.
        if(Locked) Face({39,153},{47,153},{43,149},Amber);
        if(OwnCar) Box(11,123,37,17,Boosting?Ice:Rail);
    }
    FCanvasTriangleItem Instruments(Mesh,GWhiteTexture);
    Instruments.BlendMode=SE_BLEND_Translucent;
    Canvas->DrawItem(Instruments);

    Label(TEXT("RPM"),11,6,13,Dim);
    Label(FString::FromInt(FMath::RoundToInt(RotationSpeed/10.f)*10),137,4,16,Rev>.87f?Danger:Paper,TEXT("Bold"),1);
    Label(FString::FromInt(Speed),55,32,Speed>=100?53:59,Paper,TEXT("Bold Italic"),.5f);
    Label(Miles?TEXT("MPH"):TEXT("KM/H"),55,94,13,Dim,TEXT("Bold"),.5f);
    const FString GearText=Gear<0?FString(TEXT("R")):Gear>0?FString::FromInt(Gear):FString(TEXT("N"));
    Label(GearText,120.5f,47,29,ShiftColor,TEXT("Bold"),.5f);
    Label(TEXT("GEAR"),120.5f,94,12,Dim,TEXT("Bold"),.5f);
    if(ShowBoost) {
        if(OwnCar) Label(Pad?TEXT("L3"):TEXT("SHIFT"),29.5f,125,11,Boosting?Carbon:Paper,TEXT("Bold"),.5f);
        Label(Locked?TEXT("CHARGE"):Boosting?TEXT("ACTIVE"):TEXT("BOOST"),OwnCar?53:11,124,12,Energy);
        Label(FString::Printf(TEXT("%d%%"),FMath::FloorToInt(Charge)),138,123,13,Paper,TEXT("Bold"),1);
    }
    const FString Name=Race.TeamSize()==1?Rig.Name:Rig.Name+TEXT(" / ")+Race.TeamName(Rig.Team);
    if(!Live) Label(TEXT("WATCHING"),162,76,12,Amber);
    Label(Name.ToUpper(),162,Live?6:94,Name.Len()>17?13:14,Paper);
    Label(Hull<30?TEXT("HULL CRITICAL"):TEXT("HULL"),162,124,12,Hull<30?Danger:Dim);
    Label(FString::Printf(TEXT("%d%%"),FMath::CeilToInt(Hull)),324,120,18,Health,TEXT("Bold"),1);
    if(!Live) return;
    for(int32 I=0;I<Local.SlotCount;++I) {
        const auto& Slot=Local.Slots[I];
        const float X=161+I*56;
        Label(FString::FromInt(I+1),X+5,38,13,I==Local.Selected?Amber:Dim);
        if(!Slot.Charges) continue;
        Label(FString::Printf(TEXT("×%d"),Slot.Charges),X+48,37,14,Paper,TEXT("Bold"),1);
        if(LoadoutAtlas) {
            const float Tile=static_cast<uint8>(Slot.Gear)*.25f;
            DrawTexture(LoadoutAtlas,(L+X+2)*S,(T+56)*S,48*S,24*S,Tile,0,.25f,1);
        }
    }
    const auto& Current=Local.Slots[FMath::Clamp(Local.Selected,0,Local.SlotCount-1)];
    Label(Current.Charges?Race.ItemName(Current.Gear):TEXT("Empty"),162,94,14,Current.Charges?Amber:Dim);
    if(Current.Charges || Local.Occupied() || Race.Clock<7.f)
        Label(Pad?TEXT("D-pad   LB Use"):TEXT("Wheel   RMB Use"),324,96,12,Paper,TEXT("Bold"),1);
}
void ACircuitHUD::DrawPrompt(ACircuitDriver& Driver,float S)
{
    using namespace CircuitInterface;
    const float W=Canvas->SizeX/S,H=Canvas->SizeY/S,L=(W-600)*.5f,T=(H-210)*.5f;
    const bool Leaving=Driver.PendingPrompt()==ECircuitPrompt::Leave;
    const auto* Game=GetWorld()->GetAuthGameMode<ACircuitRoyale>();
    const int32 Guests=Game?Game->Guests():0;
    const bool Unfinished=Driver.LeavingForfeits();
    FString Detail=TEXT("Your settings and driver record are saved.");
    if(Guests>0 && Unfinished) Detail=Guests==1?FString(TEXT("You are hosting. This ends the race for 1 other driver.")):
        FString::Printf(TEXT("You are hosting. This ends the race for %d other drivers."),Guests);
    else if(Unfinished) Detail=GetNetMode()==NM_Client?TEXT("The race continues without you. You will earn no XP."):
        TEXT("No XP is awarded for an unfinished race.");
    DrawRect(Color(0x050a0b,GetNetMode()==NM_Standalone?.82f:.45f),0,0,Canvas->SizeX,Canvas->SizeY);
    DrawRect(Carbon,L*S,T*S,600*S,210*S);
    DrawRect(Amber,L*S,T*S,600*S,3*S);
    DrawLabel(Leaving?TEXT("Leave this race?"):TEXT("Quit to desktop?"),{L+28,T+23},33,S,Paper,TEXT("Bold Italic"));
    DrawLabel(Detail,{L+28,T+80},18,S,Muted);
    const bool Pad=Driver.UsingGamepad();
    PanelButton(TEXT("PromptAccept"),Leaving?TEXT("Leave race"):TEXT("Quit"),Pad?TEXT("A"):TEXT("ENTER"),{L+28,T+137},{264,47},S,true);
    PanelButton(TEXT("PromptCancel"),TEXT("Stay"),Pad?TEXT("B"):TEXT("ESC"),{L+308,T+137},{264,47},S);
}

void ACircuitHUD::DrawPausePanel(ACircuitDriver& Driver,bool InMenu,float S)
{
    using namespace CircuitInterface;
    if(Driver.PendingPrompt()!=ECircuitPrompt::None) {DrawPrompt(Driver,S);return;}
    const float W=Canvas->SizeX/S,H=Canvas->SizeY/S,L=(W-900)*.5f,T=(H-628)*.5f;
    auto Box=[&](float X,float Y,float A,float B,FLinearColor C){DrawRect(C,(L+X)*S,(T+Y)*S,A*S,B*S);};
    auto Label=[&](const FString& Str,float X,float Y,float Font,FLinearColor C,FName Face=TEXT("Regular"),float Anchor=0.f){
        DrawLabel(Str,{L+X,T+Y},Font,S,C,Face,Anchor);
    };
    const bool Live=Driver.LiveMenuOpen();
    DrawRect(Color(0x050a0b,Live?.55f:.82f),0,0,Canvas->SizeX,Canvas->SizeY);
    const bool Pad=Driver.UsingGamepad();
    if(Driver.DisplayPreviewing()){
        Box(169,219,562,190,Carbon);Box(169,219,562,3,Amber);
        Label(TEXT("Keep these display settings?"),192,234,32,Paper,TEXT("Bold"));
        Label(FString::Printf(TEXT("Previous display returns in %d seconds."),Driver.DisplaySecondsLeft()),192,289,20,Muted);
        PanelButton(TEXT("KeepDisplay"),TEXT("Keep"),Pad?TEXT("A"):TEXT("ENTER"),{L+192,T+342},{240,45},S,true);
        PanelButton(TEXT("RevertDisplay"),TEXT("Revert now"),Pad?TEXT("B"):TEXT("ESC"),{L+451,T+342},{255,45},S);
        return;
    }
    Box(0,0,900,628,Carbon);Box(0,0,900,3,Amber);
    Label(InMenu?TEXT("Options"):Live?TEXT("Match menu"):TEXT("Match paused"),26,14,40,Paper,TEXT("Bold Italic"));
    if(Live) Label(TEXT("The race continues while this is open"),874,30,16,Amber,TEXT("Bold"),1);

    const int32 Page=Driver.OptionPage();
    constexpr float TabWidth=164;
    for(int32 I=0;I<CircuitOptions::PageCount;++I) {
        const FName Id(*FString::Printf(TEXT("OptionPage_%d"),I));
        const float X=26+I*TabWidth;
        const bool Open=I==Page,Hover=HitBoxesOver.Contains(Id);
        if(Open) DrawScrim({L+X,T+70},{TabWidth,38},S,Color(0xeda94d,0),Color(0xeda94d,.13f));
        else if(Hover) Box(X,70,TabWidth,38,Panel);
        Label(CircuitOptions::PageName(I),X+TabWidth*.5f,79,20,Open?Amber:Hover?Paper:Muted,TEXT("Bold"),.5f);
        if(Open) Box(X,107,TabWidth,3,Amber);
        AddHitBox({(L+X)*S,(T+70)*S},{TabWidth*S,40*S},Id,true,11);
    }
    Box(26,109,848,1,Rail);
    Label(Pad?TEXT("LB / RB   Page"):TEXT("Tab   Next page"),874,81,15,Muted,TEXT("Regular"),1);

    if(Page==CircuitOptions::Controls) {
        const bool School=IsA<ACircuitPracticeHUD>();
        struct FBinding { const TCHAR *Action,*Keys,*Pad; bool Race; };
        const FBinding Bindings[]={
            {TEXT("Accelerate / brake"),TEXT("W / S"),TEXT("RT / LT"),false},
            {TEXT("Steer"),TEXT("A / D"),TEXT("Left stick"),false},
            {TEXT("Handbrake"),TEXT("Space"),TEXT("A"),false},
            {TEXT("Hold to boost"),TEXT("Shift"),TEXT("L3"),true},
            {TEXT("Fire standard gun"),TEXT("Left mouse"),TEXT("RB"),false},
            {TEXT("Use loot"),TEXT("Right mouse"),TEXT("LB"),false},
            {TEXT("Select loot"),TEXT("Wheel / 1–3"),TEXT("D-pad ← →"),false},
            {TEXT("Look / recenter"),TEXT("Mouse / middle click"),TEXT("Right stick"),false},
            {TEXT("Switch camera"),TEXT("Tab"),TEXT("—"),false},
            {TEXT("District map / zoom"),TEXT("V / Z"),TEXT("View / Y"),true},
            {TEXT("Right the buggy"),TEXT("Backspace"),TEXT("B"),false},
            {TEXT("Call squad"),TEXT("G"),TEXT("D-pad down"),true},
            {TEXT("Spectate next"),TEXT("E"),TEXT("D-pad up"),true}
        };
        Label(TEXT("ACTION"),40,122,14,Muted,TEXT("Bold"));
        Label(TEXT("KEYBOARD & MOUSE"),390,122,14,Pad?Muted:Mint,TEXT("Bold"));
        Label(TEXT("CONTROLLER"),670,122,14,Pad?Mint:Muted,TEXT("Bold"));
        int32 Row=0;
        for(const auto& Bind:Bindings) {
            if(Bind.Race && School) continue;
            const float Y=145+Row*29;
            if(Row%2==0) Box(26,Y,848,29,Panel);
            Label(Bind.Action,40,Y+5,17,Paper,TEXT("Bold"));
            Label(Bind.Keys,390,Y+5,17,Pad?Muted:Paper);
            Label(Bind.Pad,670,Y+5,17,Pad?Paper:Muted);
            ++Row;
        }
        if(!School) Label(TEXT("Drifts, driving and loot recharge the boost tank."),40,529,16,Ice);
    } else {
        int32 Row=0;
        const FCircuitOption* Focused=nullptr;
        for(const auto& Option:CircuitOptions::Rows()) {
            if(Option.Page!=Page) continue;
            const float Y=122+47*Row++;
            const FName Id=Option.Id;
            const bool Focus=Driver.FocusedOption()==Id;
            if(Focus) Focused=&Option;
            Box(26,Y,848,43,Focus?Color(0x283a48):Panel);
            if(Focus) Box(26,Y,3,43,Amber);
            const bool Editable=!(Id==TEXT("Resolution") && !Driver.WindowSizeEditable()) &&
                !(Id==TEXT("WindowMode") && !Driver.DisplayAvailable());
            Label(Option.Caption,42,Y+12,19,Editable?Paper:Muted,TEXT("Bold"));
            const float Fraction=Driver.OptionFraction(Id);
            if(Fraction>=0.f) {
                Box(424,Y+20,190,4,Rail);
                Box(424,Y+20,190*Fraction,4,Focus?Amber:Mint);
                Box(422+190*Fraction,Y+15,4,14,Paper);
            }
            Label(Driver.OptionValue(Id),758,Y+12,18,Editable?Paper:Muted,TEXT("Bold"),1);
            if(!Editable)continue;
            for(int Side=0;Side<2;++Side){
                const float X=774+Side*50;
                const FName Step(*(FString(Side?TEXT("Next_"):TEXT("Previous_"))+Id.ToString()));
                Box(X,Y+4,46,35,HitBoxesOver.Contains(Step)?Color(0x516472):Rail);
                Label(Side?TEXT("+"):TEXT("−"),X+23,Y+8,23,Paper,TEXT("Bold"),.5f);
                AddHitBox({(L+X)*S,(T+Y+4)*S},{46*S,35*S},Step,true,11);
            }
            AddHitBox({(L+26)*S,(T+Y)*S},{744*S,43*S},Id,true,10);
        }
        if(Page==CircuitOptions::Video && Driver.DisplayChanged()){
            PanelButton(TEXT("ApplyDisplay"),TEXT("Apply display"),Pad?TEXT("A"):TEXT("ENTER"),{L+26,T+416},{264,41},S);
            if(Driver.FocusedOption()==TEXT("ApplyDisplay")) Box(26,459,264,2,Amber);
        }
        Label(Focused?FString(Focused->Help):FString(Pad?TEXT("D-pad  Move and adjust      A  Select"):TEXT("↑ ↓  Move      ← →  Adjust      Enter  Select")),
            28,517,17,Focused?Paper:Muted);
    }
    Box(26,556,848,1,Rail);
    auto Action=[&](FName Id,const FString& Title,const FString& Key,float X,float Width,bool Primary=false){
        PanelButton(Id,Title,Key,{L+X,T+569},{Width,43},S,Primary);
        if(Driver.FocusedOption()==Id) Box(X,615,Width,2,Primary?Paper:Amber);
    };
    Action(TEXT("Resume"),InMenu?TEXT("Back"):TEXT("Resume"),Pad?TEXT("Menu"):TEXT("ESC"),26,215,true);
    if(!InMenu) Action(TEXT("Districts"),IsA<ACircuitPracticeHUD>()?TEXT("Leave school"):TEXT("Leave race"),TEXT("M"),258,200);
    Action(TEXT("Quit"),TEXT("Quit to desktop"),TEXT("Q"),671,203);
}
