#include "CircuitHUD.h"
#include "CircuitInterface.h"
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
    const auto* Driver=Cast<ACircuitDriver>(PlayerOwner);
    const bool Pad=Driver && Driver->UsingGamepad();
    const bool Contrast=Driver && Driver->HighContrast();
    const float L=24,T=Canvas->SizeY/S-152;
    auto Box=[&](float X,float Y,float W,float H,FLinearColor C){DrawRect(C,(L+X)*S,(T+Y)*S,W*S,H*S);};
    auto Label=[&](const FString& Str,float X,float Y,float Font,FLinearColor C,FName Face=TEXT("Bold"),float Anchor=0.f){
        DrawLabel(Str,{L+X,T+Y},Font,S,C,Face,Anchor);
    };
    const FLinearColor Glass=Color(0x091116,Contrast?.98f:.84f);
    const FLinearColor Shade=Color(0x091116,Contrast?.96f:.68f);
    constexpr float Hub=65.f;
    constexpr float Fascia=141.f;
    constexpr float Span=193.f;
    const float Hull=FMath::Clamp(Rig.Hull,0.f,100.f);
    const auto Signal=Hull<30?Danger:(Hull<55?Amber:Mint);
    const int32 Speed=FMath::RoundToInt(Rig.Car->GetVelocity().Size2D()*.036);
    float Rpm=0.f;
    int Gear=0;
    if(const auto* Wheels=Cast<UChaosWheeledVehicleMovementComponent>(Rig.Car->GetVehicleMovementComponent())){
        Gear=Wheels->GetCurrentGear();
        const float Limit=Wheels->GetEngineMaxRotationSpeed();
        if(Limit>0) Rpm=FMath::Clamp(Wheels->GetEngineRotationSpeed()/Limit,0.f,1.f);
    }
    const bool ShowBoost=!IsA<ACircuitPracticeHUD>();
    const bool Boosting=ShowBoost && Rig.BoostActive;
    // Draw the charge cells, dial and shift mark in the same canvas batch.
    const FVector2D Center(L+Hub,T+Hub);
    TArray<FCanvasUVTri> Mesh;
    Mesh.Reserve(336);
    auto Triangle=[&](FVector2D A,FVector2D B,FVector2D C,FLinearColor Ink) {
        auto& Tri=Mesh.AddDefaulted_GetRef();
        Tri.V0_Pos=A*S; Tri.V1_Pos=B*S; Tri.V2_Pos=C*S;
        Tri.V0_UV=Tri.V1_UV=Tri.V2_UV=FVector2D::ZeroVector;
        Tri.V0_Color=Tri.V1_Color=Tri.V2_Color=Ink;
    };
    if(ShowBoost) {
        // Spectators see the watched car's energy, without an input prompt.
        const bool OwnCar=Live && Race.Watched==Race.LocalId;
        const bool Locked=Rig.BoostLocked;
        const float Charge=FMath::Clamp(Rig.BoostCharge,0.f,100.f);
        const auto Accent=Locked?Amber:Ice;
        constexpr float Row=-33.f;
        DrawScrim({L,T+Row},{Fascia+Span,28},S,Boosting?Color(0x123b50,.97f):Glass,Glass,true);
        Box(0,Row,3,28,Accent);
        if(OwnCar) {
            Box(8,Row+4,44,20,Boosting?Ice:Rail);
            Label(Pad?TEXT("L3"):TEXT("SHIFT"),30,Row+6,13,Boosting?Carbon:Paper,TEXT("Bold"),.5f);
        }
        const auto Caption=Locked?TEXT("CHARGING"):Boosting?TEXT("BOOSTING"):TEXT("BOOST");
        Label(Caption,OwnCar?59:10,Row+5,14,Boosting?Paper:Accent,TEXT("Bold Italic"));
        Label(FString::Printf(TEXT("%d%%"),FMath::FloorToInt(Charge)),Fascia+Span-8,Row+3,18,
            Locked?Amber:Paper,TEXT("Bold Italic"),1);

        // Four groups of four. The first gap marks the restart threshold.
        const float Start=OwnCar?135.f:89.f;
        const float Pitch=(274.f-Start)/16.f;
        const auto Empty=Color(Contrast?0x40525b:0x33454e);
        const auto Cell=[&](float X,float Width,FLinearColor Tint) {
            const FVector2D A(L+X,T+Row+20),B=A+FVector2D(4,-12),Edge(Width,0);
            Triangle(A,B,B+Edge,Tint);
            Triangle(A,B+Edge,A+Edge,Tint);
        };
        for(int I=0;I<16;++I) {
            const float X=Start+Pitch*I;
            const float Width=Pitch-(I%4==3?3.5f:1.6f);
            const float Fill=FMath::Clamp(Charge*.16f-I,0.f,1.f);
            if(Fill<1) Cell(X,Width,Empty);
            if(Fill>0) Cell(X,Width*Fill,Boosting && Fill<1?Paper:Accent);
        }
        if(Locked) {
            const FVector2D Tip(L+Start+Pitch*4+2,T+Row+8);
            Triangle(Tip+FVector2D(-4,-5),Tip+FVector2D(4,-5),Tip,Amber);
        }
    }
    auto Unit=[](double Degrees) {
        double Sin,Cos;
        FMath::SinCos(&Sin,&Cos,FMath::DegreesToRadians(Degrees));
        return FVector2D(Sin,-Cos);
    };
    const auto Rim=Color(0x738083,.68f);
    auto Band=[&](FVector2D A,FVector2D B,double Inner,double Outer,FLinearColor Ink) {
        Triangle(Center+A*Inner,Center+A*Outer,Center+B*Outer,Ink);
        Triangle(Center+B*Outer,Center+B*Inner,Center+A*Inner,Ink);
    };
    static const TArray<FVector2D> RimTable=[Unit]{
        TArray<FVector2D> D;
        for(int Index=0;Index<=64;++Index) D.Add(Unit(Index*360./64.));
        return D;
    }();
    for(int I=0;I<64;++I){
        const auto& A=RimTable[I];
        const auto& B=RimTable[I+1];
        Triangle(Center,Center+A*63.,Center+B*63.,Glass);
        if(Boosting) Band(A,B,62.,65.,Ice);
        else Band(A,B,63.,64.,Rim);
    }
    for(int I=0;I<32;++I){
        const auto A=Unit(-136.+8.5*I),B=Unit(-129.2+8.5*I);
        const bool Lit=Rpm*32.f>I+.5f;
        const auto Ink=Lit?(I>=28?Danger:I>=24?Amber:Paper):(I>=28?Color(0x8e4234):Color(0x465459));
        Band(A,B,I%4==0?49.:53.,59.,Ink);
    }
    const auto Peak=Unit(-136.+272.*Rpm);
    const FVector2D Across(-Peak.Y,Peak.X);
    Triangle(Center+Peak*47.,Center+Peak*61.-Across*2.5,Center+Peak*61.+Across*2.5,Amber);
    FCanvasTriangleItem Gauge(Mesh,GWhiteTexture);
    Gauge.BlendMode=SE_BLEND_Translucent;
    Canvas->DrawItem(Gauge);
    Label(FString::FromInt(Speed),Hub-1,31,48,Boosting?Ice:Paper,TEXT("Bold Italic"),.5f);
    Label(TEXT("KM/H"),Hub,80,12,Muted,TEXT("Bold"),.5f);
    const FString GearText=Gear<0?FString(TEXT("R")):Gear>0?FString::FromInt(Gear):FString(TEXT("N"));
    Box(Hub-13,99,26,22,Rpm>.87f?Danger:Amber);
    Label(GearText,Hub,99,18,Carbon,TEXT("Bold"),.5f);

    // Keep the permanent readouts above the three removable equipment slots.
    const float Top=Live?5.f:41.f;
    DrawScrim({L+Fascia,T+Top},{Span,43},S,Glass,Shade,true);
    const FString Name=Race.TeamSize()==1?Rig.Name:Rig.Name+TEXT(" / ")+Race.TeamName(Rig.Team);
    if(!Live) {
        Box(Fascia,Top-22,Span,20,Glass);
        Label(TEXT("WATCHING"),Fascia+9,Top-20,13,Muted);
    }
    Label(Name.ToUpper(),Fascia+9,Top+4,Name.Len()>14?11:12,Paper);
    Label(Hull<30?TEXT("LOW"):TEXT("HULL"),Fascia+129,Top+6,11,Hull<30?Danger:Muted,TEXT("Bold"),1);
    Label(FString::Printf(TEXT("%d%%"),FMath::CeilToInt(Hull)),Fascia+Span-8,Top+1,19,Signal,TEXT("Bold Italic"),1);
    for(int I=0;I<10;++I){
        const float X=Fascia+9+I*17.7f;
        Box(X,Top+28,15.7f,7,Rail);
        const float Fill=FMath::Clamp(Hull*.1f-I,0.f,1.f);
        if(Fill>0) Box(X,Top+28,15.7f*Fill,7,Signal);
    }
    if(!Live) return;
    for(int I=0;I<Local.SlotCount;++I) {
        const auto& Slot=Local.Slots[I];
        const bool Active=Local.Selected==I;
        const float X=Fascia+I*65;
        Box(X,51,63,48,Slot.Charges||Contrast?Glass:Shade);
        Box(X,51,63,Active?3:1,Active?Amber:Rim);
        Label(FString::FromInt(I+1),X+5,56,12,Active?Amber:Muted);
        if(Slot.Charges) {
            Label(FString::Printf(TEXT("×%d"),Slot.Charges),X+58,55,14,Paper,TEXT("Bold"),1);
            if(LoadoutAtlas) {
                const float Tile=static_cast<uint8>(Slot.Gear)*.25f;
                DrawTexture(LoadoutAtlas,(L+X+5)*S,(T+70)*S,53*S,26.5f*S,Tile,0,.25f,1);
            }
        } else {
            Box(X+26,79,11,1.5f,Rim);
        }
    }
    const auto& Current=Local.Slots[FMath::Clamp(Local.Selected,0,Local.SlotCount-1)];
    if(Current.Charges || Local.Occupied() || Race.Clock<7.f) {
        DrawScrim({L+Fascia,T+101},{Span,24},S,Glass,Shade,true);
        Label(Current.Charges?Race.ItemName(Current.Gear):TEXT("Empty"),Fascia+8,104,14,Current.Charges?Amber:Muted);
        Label(Pad?TEXT("D-pad   LB Use"):TEXT("Wheel   RMB Use"),Fascia+Span-7,106,12,Paper,TEXT("Bold"),1);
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
    if(!Pad) {
        Label(TEXT("Mouse / MMB"),567,347,16,Paper,TEXT("Bold"));
        Label(TEXT("Look / recenter"),694,347,16,Muted);
        Label(TEXT("Tab"),567,379,16,Paper,TEXT("Bold"));
        Label(TEXT("Switch camera"),694,379,16,Muted);
    }
    if(Driver.DisplayChanged()){
        PanelButton(TEXT("ApplyDisplay"),TEXT("Apply display"),Pad?TEXT("A"):TEXT("ENTER"),{L+26,T+499},{243,39},S);
        if(Driver.FocusedOption()==TEXT("ApplyDisplay")) Box(26,540,243,2,Amber);
    }
    if(!IsA<ACircuitPracticeHUD>()) {
        Label(Pad?TEXT("L3 (left stick)"):TEXT("Shift"),567,411,16,Paper,TEXT("Bold"));
        Label(TEXT("Hold to boost"),694,411,16,Ice);
        Label(TEXT("Drifts and loot recharge boost faster."),567,440,15,Muted);
    }
    Label(Pad?TEXT("D-pad  Move / adjust     A  Select"):TEXT("↑ ↓  Select     ← →  Adjust     Enter  Select"),567,478,15,Muted);
    Box(26,548,848,1,Rail);
    auto Action=[&](FName Id,const FString& Title,const FString& Key,float X,float Width,bool Primary=false){
        PanelButton(Id,Title,Key,{L+X,T+568},{Width,43},S,Primary);
        if(Driver.FocusedOption()==Id) Box(X,614,Width,2,Amber);
    };
    Action(TEXT("Resume"),InMenu?TEXT("Back"):TEXT("Resume"),Pad?TEXT("Menu"):TEXT("ESC"),26,215,true);
    if(!InMenu) Action(TEXT("Districts"),TEXT("District selection"),TEXT("M"),258,228);
    Action(TEXT("Quit"),TEXT("Quit to desktop"),TEXT("Q"),671,203);
}
