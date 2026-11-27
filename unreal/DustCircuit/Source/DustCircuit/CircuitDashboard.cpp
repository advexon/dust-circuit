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
    const float L=24,Width=316,Height=Live?176:85,T=Canvas->SizeY/S-22-Height;
    auto Box=[&](float X,float Y,float W,float H,FLinearColor C){DrawRect(C,(L+X)*S,(T+Y)*S,W*S,H*S);};
    auto Label=[&](const FString& Str,float X,float Y,float Font,FLinearColor C,FName Face=TEXT("Bold"),float Anchor=0.f){
        DrawLabel(Str,{L+X,T+Y},Font,S,C,Face,Anchor);
    };
    Box(0,0,Width,Height,Panel);
    Box(0,0,Width,2,Rail);
    Box(0,0,3,78,Live?Mint:Muted);
    const FString Driver=Live?(Race.TeamSize()==1?Rig.Name:Rig.Name+TEXT("  /  ")+Race.TeamName(Rig.Team)):
                              TEXT("Watching  /  ")+Rig.Name;
    Label(Driver.ToUpper(),12,7,13,Muted);
    const int Speed=FMath::RoundToInt(Rig.Car->GetVelocity().Size2D()*.036);
    const float NumWidth=DrawLabel(FString::FromInt(Speed),{L+10,T+23},45,S,Paper,TEXT("Bold Italic"));
    Label(TEXT("km/h"),16+NumWidth,50,15,Muted);
    if(auto* Wheels=Cast<UChaosWheeledVehicleMovementComponent>(Rig.Car->GetVehicleMovementComponent())){
        const int Gear=Wheels->GetCurrentGear();
        if(Gear || Speed<2){
            Box(123,33,26,27,Carbon);
            Label(Gear<0?FString(TEXT("R")):Gear>0?FString::FromInt(Gear):FString(TEXT("N")),136,35,18,Paper,TEXT("Bold"),.5f);
        }
        const float MaxRpm=Wheels->GetEngineMaxRotationSpeed();
        if(MaxRpm>0) {
            const float Rpm=FMath::Clamp(Wheels->GetEngineRotationSpeed()/MaxRpm,0.f,1.f);
            for(int32 I=0;I<16;++I)
                Box(12+I*8.6f,73,6.9f,3,Rpm>(I+.5f)/16.f?(I>=13?Amber:Mint):Rail);
        }
    }
    Box(156,28,1,43,Rail);
    const float Hull=FMath::Clamp(Rig.Hull,0.f,100.f);
    const auto Signal=Hull<30?Danger:(Hull<55?Amber:Mint);
    Label(TEXT("HULL"),170,32,15,Muted);
    Label(FString::Printf(TEXT("%d%%"),FMath::CeilToInt(Hull)),303,26,23,Signal,TEXT("Bold"),1);
    for(int I=0;I<10;++I){
        Box(170+I*13.4f,60,11,6,Rail);
        const float Fill=FMath::Clamp(Hull*.1f-I,0.f,1.f);
        if(Fill>0) Box(170+I*13.4f,60,11*Fill,6,Signal);
    }
    if(!Live) return;
    Box(12,80,292,1,Rail);
    Label(TEXT("LOOT"),12,85,13,Muted);
    const auto* PadDriver=Cast<ACircuitDriver>(PlayerOwner);
    Label(PadDriver && PadDriver->UsingGamepad()?TEXT("D-pad  Select     LB  Use"):TEXT("Wheel  Select     RMB  Use"),303,85,13,Muted,TEXT("Regular"),1);
    for(int I=0;I<Local.SlotCount;++I){
        const auto& Slot=Local.Slots[I];
        const bool Active=Local.Selected==I;
        const float X=10+I*100;
        Box(X,105,96,62,Active?Color(0x344340):Carbon);
        if(Active) Box(X,105,3,62,Amber);
        Label(FString::FromInt(I+1),X+8,108,14,Active?Amber:Muted);
        if(Slot.Charges) {
            Label(FString::Printf(TEXT("×%d"),Slot.Charges),X+89,107,14,Paper,TEXT("Bold"),1);
            if(LoadoutAtlas) {
                const float Tile=static_cast<uint8>(Slot.Gear)*.25f;
                DrawTexture(LoadoutAtlas,(L+X+16)*S,(T+113)*S,58*S,29*S,Tile,0,.25f,1);
            }
        }
        Label(Slot.Charges?Race.ItemName(Slot.Gear):TEXT("Empty"),X+8,143,17,Slot.Charges?Paper:Muted,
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

void ACircuitHUD::DrawResults(const FCircuitRaceView& Race,float S,bool Host)
{
    using namespace CircuitInterface;
    const auto& Local=Race.Rigs[Race.LocalId];
    if(!Race.Rigs.IsValidIndex(Race.Winner) || !Race.TeamPlace.IsValidIndex(Local.Team)) return;
    const auto& Winner=Race.Rigs[Race.Winner];
    const bool Solo=Race.TeamSize()==1;
    const int Rank=Race.TeamPlace[Local.Team];
    const float W=Canvas->SizeX/S,H=Canvas->SizeY/S,L=(W-866)*.5f,T=(H-484)*.5f;
    auto Box=[&](float X,float Y,float A,float B,FLinearColor C){DrawRect(C,(L+X)*S,(T+Y)*S,A*S,B*S);};
    auto Label=[&](const FString& Str,float X,float Y,float Font,FLinearColor C,FName Face=TEXT("Regular"),float Anchor=0.f){
        DrawLabel(Str,{L+X,T+Y},Font,S,C,Face,Anchor);
    };
    DrawRect(Color(0x080d0d,.55f),0,0,Canvas->SizeX,Canvas->SizeY);
    Box(0,0,866,484,Carbon);
    if(VenueArt.IsValidIndex(Race.Venue) && VenueArt[Race.Venue])
        DrawTexture(VenueArt[Race.Venue],L*S,T*S,390*S,261*S,.13f,.09f,.68f,.82f,FLinearColor::White,BLEND_Opaque);
    DrawScrim({L,T},{390,261},S,Color(0x0b171b,.89f),Color(0x0b171b,.68f),true);
    DrawScrim({L,T+147},{390,115},S,Color(0x101819,0),Carbon);
    Box(0,0,866,4,Rank==1?Amber:Mint); Box(391,24,1,373,Rail);
    Label(Race.MatchTitle(),25,22,17,Amber,TEXT("Bold"));
    Label(Solo?TEXT("YOUR FINISH"):TEXT("SQUAD FINISH"),25,80,15,Muted,TEXT("Bold"));
    Label(FString::Printf(TEXT("#%d"),Rank),21,91,82,Rank==1?Amber:Paper,TEXT("Bold Italic"));
    Label(Rank==1?(Solo?TEXT("Victory"):TEXT("Squad victory")):TEXT("Match complete"),25,185,30,Paper,TEXT("Bold"));
    Label(TEXT("Winner   ")+(Solo?Winner.Name:Race.TeamName(Winner.Team)+TEXT(" squad")),25,227,20,Mint);
    Box(25,271,338,1,Rail);
    const TCHAR* Captions[]={TEXT("Eliminations"),TEXT("Hits / shots"),TEXT("Crates broken"),TEXT("Match time")};
    const FString Values[]={FString::FromInt(Local.Kills),FString::Printf(TEXT("%d / %d"),Local.Hits,Local.Shots),
        FString::FromInt(Local.BoxesBroken),FString::Printf(TEXT("%d:%02d"),int(Race.Clock)/60,int(Race.Clock)%60)};
    for(int I=0;I<4;++I){
        Label(Captions[I],25,281+27*I,17,Muted);
        Label(Values[I],362,280+27*I,18,Paper,TEXT("Bold"),1);
    }
    if(const auto* Session=GetGameInstance<UCircuitSession>()) {
        const auto& Record=Session->DriverRecords[int32(Race.Format)];
        if(Record.Finishes) Label(FString::Printf(TEXT("Driver record     %d wins in %d finishes"),Record.Wins,Record.Finishes),25,387,15,Mint,TEXT("Bold"));
    }
    Label(TEXT("Standings"),416,21,31,Paper,TEXT("Bold"));
    Label(TEXT("POS"),428,73,13,Muted,TEXT("Bold"));
    Label(Solo?TEXT("DRIVER"):TEXT("SQUAD"),485,73,13,Muted,TEXT("Bold"));
    Label(TEXT("ELIMS"),827,73,13,Muted,TEXT("Bold"),1);
    for(int Place=1;Place<=Race.TeamPlace.Num();++Place){
        const int Team=Race.TeamPlace.IndexOfByKey(Place);
        if(Team==INDEX_NONE) continue;
        const bool Mine=Team==Local.Team;
        const float Row=96+(Place-1)*(Solo?29:Race.TeamSize()==2?55:151);
        FString Name=Race.TeamName(Team);
        int Kills=0;
        for(const auto& R:Race.Rigs) if(R.Team==Team){Kills+=R.Kills;if(Solo) Name=R.Name;}
        Box(416,Row,427,27,Mine?Color(0x2a3e39):((Place%2)?Panel:Carbon));
        if(Mine) Box(416,Row,3,27,Mint);
        Label(FString::Printf(TEXT("%02d"),Place),428,Row+3,17,Place==1?Amber:Muted,TEXT("Bold"));
        Label(Name,485,Row+3,18,Paper,TEXT("Bold"));
        if(Mine) Label(Solo?TEXT("YOU"):TEXT("YOUR SQUAD"),757,Row+5,13,Mint,TEXT("Bold"),1);
        Label(FString::FromInt(Kills),827,Row+3,17,Paper,TEXT("Bold"),1);
        if(Race.TeamSize()==2){
            TArray<FString> Members;
            for(const auto& R:Race.Rigs) if(R.Team==Team) Members.Add(R.Name);
            Label(FString::Join(Members,TEXT("   /   ")),485,Row+29,15,Muted);
        }else if(Race.TeamSize()==5){
            int Member=0;
            for(const auto& R:Race.Rigs) if(R.Team==Team){
                const float Top=Row+28+Member++*23;
                Label(R.Name,485,Top,16,(&R==&Local)?Mint:Muted);
                Label(FString::FromInt(R.Kills),827,Top,16,Muted,TEXT("Regular"),1);
            }
        }
    }
    Box(0,411,866,1,Rail);
    if(Host){
        PanelButton(TEXT("ResultReplay"),TEXT("Play again"),TEXT("ENTER"),{L+24,T+426},{225,42},S,true);
        PanelButton(TEXT("ResultDistricts"),TEXT("District selection"),TEXT("M"),{L+261,T+426},{222,42},S);
        PanelButton(TEXT("ResultQuit"),TEXT("Quit"),TEXT("Q"),{L+714,T+426},{128,42},S);
    }else{
        PanelButton(TEXT("ResultDistricts"),TEXT("Leave match"),TEXT("M"),{L+24,T+426},{224,42},S);
        Label(TEXT("Waiting for the host to start a rematch"),271,437,17,Muted);
    }
}
