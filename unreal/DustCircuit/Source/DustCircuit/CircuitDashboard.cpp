#include "CircuitHUD.h"
#include "CircuitInterface.h"
#include "CircuitRaceView.h"
#include "CircuitOnline.h"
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
    const auto Fill=Primary?(Hover?Paper:Amber):(Hover?Color(0x435453):Color(0x273534));
    DrawRect(Fill,P.X*S,P.Y*S,Size.X*S,Size.Y*S);
    const float Font=Primary?26.f:Size.Y<35?16.f:19.f;
    DrawLabel(Caption,P+FVector2D(Primary?16:11,(Size.Y-Font)*.5f-1),Font,S,Primary?Carbon:Paper,TEXT("Bold"));
    const float Badge=FMath::Max(22.f,10.f+Key.Len()*8.f);
    const FVector2D Cap=P+FVector2D(Size.X-8-Badge,(Size.Y-22)*.5f);
    DrawRect(Primary?Color(0x272d2c):Carbon,Cap.X*S,Cap.Y*S,Badge*S,22*S);
    DrawLabel(Key,Cap+FVector2D(Badge*.5f,3),14,S,Primary?Paper:Muted,TEXT("Bold"),.5f);
    if(Interactive) AddHitBox(P*S,Size*S,Id,true,10);
}

void ACircuitHUD::DrawInstruments(const FCircuitRaceView& Race,float S)
{
    using namespace CircuitInterface;
    const auto& Local=Race.Rigs[Race.LocalId];
    const auto& Rig=Race.Rigs[Race.Watched];
    const bool Live=Local.Alive();
    const float L=24,Width=310,Height=Live?171:82,T=Canvas->SizeY/S-22-Height;
    auto Box=[&](float X,float Y,float W,float H,FLinearColor C){DrawRect(C,(L+X)*S,(T+Y)*S,W*S,H*S);};
    auto Label=[&](const FString& Str,float X,float Y,float Font,FLinearColor C,FName Face=TEXT("Bold"),float Anchor=0.f){
        DrawLabel(Str,{L+X,T+Y},Font,S,C,Face,Anchor);
    };
    const auto Surface=Color(0x10191b,.92f);
    const float Hull=FMath::Clamp(Rig.Hull,0.f,100.f);
    const auto Signal=Hull<30?Danger:(Hull<55?Amber:Mint);
    Box(0,0,Width,82,Surface);
    Box(0,0,3,82,Live?Signal:Muted);
    const FString Driver=Live?(Race.TeamSize()==1?Rig.Name:Rig.Name+TEXT("  /  ")+Race.TeamName(Rig.Team)):
                              TEXT("Watching  /  ")+Rig.Name;
    Label(Driver.ToUpper(),12,6,13,Muted);
    const int32 Speed=FMath::RoundToInt(Rig.Car->GetVelocity().Size2D()*.036);
    Label(FString::FromInt(Speed),10,18,48,Paper,TEXT("Bold Italic"));
    Label(TEXT("KM/H"),92,46,13,Muted);
    if(auto* Wheels=Cast<UChaosWheeledVehicleMovementComponent>(Rig.Car->GetVehicleMovementComponent())){
        const int Gear=Wheels->GetCurrentGear();
        const FString GearText=Gear<0?FString(TEXT("R")):Gear>0?FString::FromInt(Gear):FString(TEXT("N"));
        Box(132,31,25,28,Rail);
        Label(GearText,144,33,19,Paper,TEXT("Bold"),.5f);
        const float MaxRpm=Wheels->GetEngineMaxRotationSpeed();
        if(MaxRpm>0) {
            const float Rpm=FMath::Clamp(Wheels->GetEngineRotationSpeed()/MaxRpm,0.f,1.f);
            for(int32 I=0;I<16;++I)
                Box(12+I*9.2f,70,7.2f,4,Rpm>(I+.5f)/16.f?(I>=13?Amber:Mint):Rail);
        }
    }
    Box(167,11,1,62,Rail);
    Label(Hull<30 ? TEXT("CRITICAL") : TEXT("HULL"),179,8,13,Hull<30?Danger:Muted);
    Label(FString::Printf(TEXT("%d%%"),FMath::CeilToInt(Hull)),298,24,30,Signal,TEXT("Bold Italic"),1);
    for(int I=0;I<10;++I){
        Box(179+I*12,63,10,9,Rail);
        const float Fill=FMath::Clamp(Hull*.1f-I,0.f,1.f);
        if(Fill>0) Box(179+I*12,63,10*Fill,9,Signal);
    }
    if(!Live) return;
    Box(0,86,Width,24,Surface);
    const auto* PadDriver=Cast<ACircuitDriver>(PlayerOwner);
    const bool Pad=PadDriver && PadDriver->UsingGamepad();
    Label(TEXT("LOADOUT"),10,90,13,Muted);
    Label(Pad?TEXT("D-pad  Select     LB  Use"):TEXT("Wheel  Select     RMB  Use"),299,90,13,Paper,TEXT("Regular"),1);
    for(int I=0;I<Local.SlotCount;++I) {
        const auto& Slot=Local.Slots[I];
        const bool Active=Local.Selected==I;
        const float X=I*104;
        Box(X,111,102,60,Active?Color(0x39413c,.96f):Surface);
        if(Active) Box(X,111,102,3,Amber);
        Label(FString::FromInt(I+1),X+7,117,14,Active?Amber:Muted);
        if(Slot.Charges) {
            Label(FString::Printf(TEXT("×%d"),Slot.Charges),X+95,116,15,Paper,TEXT("Bold"),1);
            if(LoadoutAtlas) {
                const float Tile=static_cast<uint8>(Slot.Gear)*.25f;
                DrawTexture(LoadoutAtlas,(L+X+17)*S,(T+118)*S,54*S,27*S,Tile,0,.25f,1);
            }
        }
        Label(Slot.Charges?Race.ItemName(Slot.Gear):TEXT("Empty"),X+8,146,17,Slot.Charges?Paper:Muted,
              Slot.Charges?TEXT("Bold"):TEXT("Regular"));
    }
}
void ACircuitHUD::DrawPausePanel(ACircuitDriver& Driver,bool InMenu,float S)
{
    using namespace CircuitInterface;
    const float W=Canvas->SizeX/S,H=Canvas->SizeY/S,L=(W-900)*.5f,T=(H-628)*.5f;
    auto Box=[&](float X,float Y,float A,float B,FLinearColor C){DrawRect(C,(L+X)*S,(T+Y)*S,A*S,B*S);};
    auto Label=[&](const FString& Str,float X,float Y,float Font,FLinearColor C,FName Face=TEXT("Regular"),float Anchor=0.f){
        DrawLabel(Str,{L+X,T+Y},Font,S,C,Face,Anchor);
    };
    DrawRect(Color(0x050a0b,.82f),0,0,Canvas->SizeX,Canvas->SizeY);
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
    Label(InMenu?TEXT("Options"):TEXT("Match paused"),26,14,40,Paper,TEXT("Bold Italic"));
    Label(TEXT("DISPLAY, AUDIO & COMFORT"),28,81,16,Mint,TEXT("Bold"));
    Label(Pad?TEXT("CONTROLLER"):TEXT("DRIVING CONTROLS"),567,81,16,Mint,TEXT("Bold"));
    Box(26,65,848,1,Rail);Box(540,81,1,423,Rail);
    const FName Ids[]={TEXT("Quality"),TEXT("FrameLimit"),TEXT("Volume"),TEXT("Music"),TEXT("Shake"),TEXT("Contrast"),TEXT("WindowMode"),TEXT("Resolution"),TEXT("VSync")};
    const TCHAR* Captions[]={TEXT("Graphics quality"),TEXT("Frame limit"),TEXT("Master volume"),TEXT("Music volume"),TEXT("Impact camera shake"),TEXT("HUD text"),TEXT("Window mode"),TEXT("Resolution"),TEXT("Vertical sync")};
    for(int I=0;I<UE_ARRAY_COUNT(Ids);++I){
        const float Y=104+I*43;
        const bool Focus=Driver.FocusedOption()==Ids[I];
        Box(26,Y,487,40,Focus?Color(0x31423e):Panel);
        if(Focus) Box(26,Y,3,40,Amber);
        const bool Editable=!(Ids[I]==TEXT("Resolution") && !Driver.WindowSizeEditable()) &&
            !(Ids[I]==TEXT("WindowMode") && !Driver.DisplayAvailable());
        Label(Captions[I],40,Y+11,18,Editable?Paper:Muted,TEXT("Bold"));
        Label(Driver.OptionValue(Ids[I]),397,Y+11,17,Paper,TEXT("Bold"),1);
        if(!Editable)continue;
        for(int Side=0;Side<2;++Side){
            const float X=407+Side*50;
            FName Id(*(FString(Side?TEXT("Next_"):TEXT("Previous_"))+Ids[I].ToString()));
            Box(X,Y+4,46,36,HitBoxesOver.Contains(Id)?Color(0x546560):Rail);
            Label(Side?TEXT("+"):TEXT("−"),X+23,Y+8,23,Paper,TEXT("Bold"),.5f);
            AddHitBox({(L+X)*S,(T+Y+4)*S},{46*S,36*S},Id,true,11);
        }
        AddHitBox({(L+26)*S,(T+Y)*S},{379*S,40*S},Ids[I],true,10);
    }
    const TCHAR* KeyboardKeys[]={TEXT("W A S D"),TEXT("Space"),TEXT("LMB / RMB"),TEXT("Wheel / 1–3"),TEXT("V / Z"),TEXT("Backspace"),TEXT("E")};
    const TCHAR* ControllerKeys[]={TEXT("RT / LT"),TEXT("Left stick"),TEXT("A"),TEXT("RB / LB"),TEXT("D-pad  ← →"),TEXT("View / Y"),TEXT("B")};
    const TCHAR* KeyboardActions[]={TEXT("Drive"),TEXT("Handbrake"),TEXT("Fire / use loot"),TEXT("Select loot"),TEXT("Map / zoom"),TEXT("Right buggy"),TEXT("Spectate next")};
    const TCHAR* ControllerActions[]={TEXT("Accelerate / brake"),TEXT("Steer"),TEXT("Handbrake"),TEXT("Fire / use loot"),TEXT("Select loot"),TEXT("Map / zoom"),TEXT("Right buggy")};
    for(int I=0;I<UE_ARRAY_COUNT(KeyboardKeys);++I){
        Label(Pad?ControllerKeys[I]:KeyboardKeys[I],567,123+32*I,16,Paper,TEXT("Bold"));
        Label(Pad?ControllerActions[I]:KeyboardActions[I],694,123+32*I,16,Muted);
    }
    if(Driver.DisplayChanged()){
        PanelButton(TEXT("ApplyDisplay"),TEXT("Apply display"),Pad?TEXT("A"):TEXT("ENTER"),{L+26,T+499},{243,39},S);
        if(Driver.FocusedOption()==TEXT("ApplyDisplay")) Box(26,540,243,2,Amber);
    }
    Label(Pad?TEXT("D-pad  Move / adjust     A  Select"):TEXT("↑ ↓  Select     ← →  Adjust     Enter  Select"),567,381,15,Muted);
    Box(26,548,848,1,Rail);
    auto Action=[&](FName Id,const FString& Title,const FString& Key,float X,float Width,bool Primary=false){
        PanelButton(Id,Title,Key,{L+X,T+568},{Width,43},S,Primary);
        if(Driver.FocusedOption()==Id) Box(X,614,Width,2,Amber);
    };
    Action(TEXT("Resume"),InMenu?TEXT("Back"):TEXT("Resume"),Pad?TEXT("Menu"):TEXT("ESC"),26,215,true);
    if(!InMenu) Action(TEXT("Districts"),TEXT("District selection"),TEXT("M"),258,228);
    Action(TEXT("Quit"),TEXT("Quit to desktop"),TEXT("Q"),671,203);
}
