#include "CircuitHUD.h"
#include "CircuitMountainCamera.h"
#include "CircuitSoundscape.h"
#include "CircuitInterface.h"
#include "CircuitLoading.h"
#include "CircuitRoyale.h"
#include "CircuitOnline.h"
#include "CircuitPractice.h"
#include "WheeledVehiclePawn.h"
#include "EnhancedInputSubsystems.h"
#include "InputMappingContext.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "Misc/CommandLine.h"
#include "Components/InputComponent.h"
#include "GameFramework/GameUserSettings.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Engine/Texture2D.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "UObject/ConstructorHelpers.h"
#include "CircuitLivery.h"

namespace
{
void UpgradeLegacyRenderScale()
{
    bool Upgraded=false;
    const TCHAR* Section=TEXT("DustCircuit.Display");
    GConfig->GetBool(Section,TEXT("UpdatedRenderScale"),Upgraded,GGameUserSettingsIni);
    auto* Settings=GEngine->GetGameUserSettings();
    if (Upgraded || !Settings) return;

    const float PreviousScales[]={70.f,83.f,92.f};
    const auto& Current=Settings->ScalabilityQuality;
    const int32 Tier=Current.ViewDistanceQuality;
    if (Tier>=0 && Tier<UE_ARRAY_COUNT(PreviousScales) && FMath::IsNearlyEqual(Current.ResolutionQuality,PreviousScales[Tier]))
    {
        Scalability::FQualityLevels Preset;
        Preset.SetFromSingleQualityLevel(Tier);
        auto WithNewScale=Current;
        WithNewScale.ResolutionQuality=Preset.ResolutionQuality;
        if (WithNewScale==Preset)
        {
            Settings->SetResolutionScaleValueEx(Preset.ResolutionQuality);
            Settings->ApplyNonResolutionSettings();
            Settings->SaveSettings();
        }
    }
    GConfig->SetBool(Section,TEXT("UpdatedRenderScale"),true,GGameUserSettingsIni);
    GConfig->Flush(false,GGameUserSettingsIni);
}
}

ACircuitDriver::ACircuitDriver()
{
    PlayerCameraManagerClass=ACircuitMountainCamera::StaticClass();
    static ConstructorHelpers::FObjectFinder<UInputMappingContext> Mapping(TEXT("/Game/VehicleTemplate/Input/IMC_Default"));
    DrivingKeys=Mapping.Object;
}

void ACircuitDriver::BeginPlay()
{
    Super::BeginPlay();
    if(!IsLocalController())return;
    if (FApp::IsGame()) UpgradeLegacyRenderScale();
    RecoverDisplay();
    LoadPreferences();
    if(auto* Input=ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
        Input->AddMappingContext(DrivingKeys,0);
    SetInputMode(FInputModeGameOnly());
    if(FParse::Param(FCommandLine::Get(),TEXT("CircuitMenuCheck"))) RunMenuCheck();
    if(FParse::Param(FCommandLine::Get(),TEXT("CircuitDisplayCheck"))) RunDisplayCheck();
    if(FParse::Param(FCommandLine::Get(),TEXT("CircuitPreferencesCheck"))) RunPreferencesCheck();
    if(FParse::Param(FCommandLine::Get(),TEXT("CircuitLeaveCheck"))) RunLeaveCheck();
    if(GetNetMode()==NM_Client && FParse::Param(FCommandLine::Get(),TEXT("CircuitLiveMenuCheck"))) RunLiveMenuCheck();
    if(FParse::Param(FCommandLine::Get(),TEXT("CircuitControllerDriveCheck"))) RunControllerDriveCheck();
    if(FParse::Param(FCommandLine::Get(),TEXT("CircuitLookCheck"))) RunLookCheck();
    if(FParse::Param(FCommandLine::Get(),TEXT("CircuitLiveryCheck"))) RunLiveryCheck();
}

void ACircuitDriver::SetupInputComponent()
{
    Super::SetupInputComponent();
    InputComponent->BindKey(EKeys::Escape,IE_Pressed,this,&ACircuitDriver::TogglePauseMenu).bExecuteWhenPaused=true;
    InputComponent->BindKey(EKeys::M,IE_Pressed,this,&ACircuitDriver::PauseDistricts).bExecuteWhenPaused=true;
    InputComponent->BindKey(EKeys::Q,IE_Pressed,this,&ACircuitDriver::ExitToDesktop).bExecuteWhenPaused=true;
    InputComponent->BindKey(EKeys::G,IE_Pressed,this,&ACircuitDriver::CycleQuality).bExecuteWhenPaused=true;
}
uint8 ACircuitDriver::WeaponButtons() const
{
    if(MenuOpen()) return 0;
    auto Pressed=[this](FKey Key){return IsInputKeyDown(Key) || WasInputKeyJustPressed(Key);};
    return (Pressed(EKeys::LeftMouseButton) ? Primary : 0)
        | (Pressed(EKeys::RightMouseButton) ? Loot : 0)
        | (Pressed(EKeys::F) ? Keyboard : 0);
}

void ACircuitDriver::RefreshPointer()
{
    // A guest's pointer follows MenuOpen() on its next tick.
    if(auto* Game=GetWorld()->GetAuthGameMode<ACircuitRoyale>()) Game->UpdatePointerMode();
}
void ACircuitDriver::TogglePauseMenu()
{
    if(Prompt!=ECircuitPrompt::None){ResolvePrompt(false);return;}
    if(DisplayPreviewing()){FinishDisplay(false);return;}
    const bool Opening=!MenuOpen();
    if(GetNetMode()==NM_Standalone) {
        if(!SetPause(Opening))return;
    } else LiveMenu=Opening; // Other drivers are racing. Never hold their match.
    if(Opening) {Page=0;Focus=TEXT("Resume");ReadDisplay();}
    RefreshPointer();
}
void ACircuitDriver::OpenPrompt(ECircuitPrompt Kind)
{
    if(Prompt!=ECircuitPrompt::None || DisplayPreviewing())return;
    if(GetNetMode()==NM_Standalone && !IsPaused()) PromptPaused=SetPause(true);
    Prompt=Kind;
    RefreshPointer();
}
void ACircuitDriver::ClosePrompt()
{
    Prompt=ECircuitPrompt::None;
    if(PromptPaused) SetPause(false);
    PromptPaused=false;
    RefreshPointer();
}
void ACircuitDriver::ResolvePrompt(bool Accept)
{
    const auto Kind=Prompt;
    if(Kind==ECircuitPrompt::None)return;
    ClosePrompt();
    if(!Accept)return;
    if(Kind==ECircuitPrompt::Leave) {LeaveNow();return;}
    if(auto* Game=GetWorld()->GetAuthGameMode<ACircuitRoyale>()) Game->BankResult();
    else if(auto* Guest=Cast<ACircuitOnlineDriver>(this))
        if(const auto* Net=GetWorld()->GetGameState<ACircuitOnlineState>()) Guest->BankGuestResult(*Net);
    UKismetSystemLibrary::QuitGame(this,this,EQuitPreference::Quit,false);
}
void ACircuitDriver::LeaveNow()
{
    LiveMenu=false;
    if(IsPaused()) SetPause(false);
    if(auto* Course=GetWorld()->GetAuthGameMode<ACircuitPractice>()) Course->ReturnToBriefing();
    else if(auto* Game=GetWorld()->GetAuthGameMode<ACircuitRoyale>()) Game->LeaveMatch();
    else if(auto* Guest=Cast<ACircuitOnlineDriver>(this)) Guest->Leave();
}
bool ACircuitDriver::LeavingForfeits() const
{
    if(const auto* Game=GetWorld()->GetAuthGameMode<ACircuitRoyale>())
        return !Game->IsA<ACircuitPractice>() && Game->LeavingCostsResult();
    const auto* Net=GetWorld()->GetGameState<ACircuitOnlineState>();
    const auto* Guest=Cast<ACircuitOnlineDriver>(this);
    if(!Net || !Guest || Net->Lobby || !Net->Drivers.IsValidIndex(Guest->Seat)) return false;
    const auto Stage=ECircuitStage(Net->Stage);
    const int32 Team=Net->Drivers[Guest->Seat].Team;
    return (Stage==ECircuitStage::Racing || Stage==ECircuitStage::Countdown) &&
        (!Net->Places.IsValidIndex(Team) || Net->Places[Team]==0);
}
void ACircuitDriver::AskLeave()
{
    if(Prompt!=ECircuitPrompt::None)return;
    if(LeavingForfeits()) OpenPrompt(ECircuitPrompt::Leave);
    else LeaveNow();
}
void ACircuitDriver::PauseDistricts()
{
    if(!MenuOpen() || DisplayPreviewing())return;
    AskLeave();
}
void ACircuitDriver::ExitToDesktop()
{
    if(DisplayPreviewing())return;
    auto* G=GetWorld()->GetAuthGameMode<ACircuitRoyale>();
    if(MenuOpen() || (G && (G->Stage==ECircuitStage::Selection || G->Stage==ECircuitStage::Results))) OpenPrompt(ECircuitPrompt::Quit);
}
FString ACircuitDriver::QualityLabel() const
{
    const TCHAR* Names[]={TEXT("Low"),TEXT("Medium"),TEXT("High"),TEXT("Ultra"),TEXT("Cinematic")};
    const int32 Q=GEngine->GetGameUserSettings()->GetOverallScalabilityLevel();
    return Q>=0 && Q<5?Names[Q]:TEXT("Custom");
}
void ACircuitDriver::CycleQuality()
{
    if(!MenuOpen() || Prompt!=ECircuitPrompt::None || DisplayPreviewing())return;
    AdjustOption(TEXT("Quality"),1);
}

ACircuitHUD::ACircuitHUD()
{
    for(int32 I=0;I<CircuitLivery::Count;++I){
        const FString Path=I==0?TEXT("/Game/DustCircuit/Art/T_GaragePortrait"):
            FString::Printf(TEXT("/Game/DustCircuit/Art/T_GaragePortrait_%d"),I);
        ConstructorHelpers::FObjectFinderOptional<UTexture2D> Plate(*Path);
        GaragePlates.Add(Plate.Get());
    }
    static ConstructorHelpers::FObjectFinder<UFont> Face(TEXT("/Engine/EngineFonts/Roboto"));
    ChartFont=Face.Object;
    static ConstructorHelpers::FObjectFinder<UTexture2D> Icons(TEXT("/Game/DustCircuit/Armory/T_LoadoutAtlas"));
    LoadoutAtlas=Icons.Object;
    for(const TCHAR* Key:{TEXT("cinder"),TEXT("relay"),TEXT("port"),TEXT("caldera"),TEXT("Terrain001"),TEXT("Terrain002"),TEXT("OsmicRally"),TEXT("SmallCircuit")}){
        const FString Path=FString(TEXT("/Game/DustCircuit/Navigation/Atlas_"))+Key;
        ConstructorHelpers::FObjectFinder<UTexture2D> Chart(*Path);
        Atlases.Add(Chart.Object);
        const FString Whole=FString(TEXT("/Game/DustCircuit/Navigation/Overview_"))+Key;
        ConstructorHelpers::FObjectFinder<UTexture2D> Overview(*Whole);
        Overviews.Add(Overview.Object);
        const FString Photo=FString(TEXT("/Game/DustCircuit/Navigation/Briefing_"))+Key;
        ConstructorHelpers::FObjectFinder<UTexture2D> Art(*Photo);
        VenueArt.Add(Art.Object);
    }
}

void ACircuitHUD::DrawHUD()
{
    Super::DrawHUD();
    if(!Canvas || Canvas->SizeX<=0 || Canvas->SizeY<=0) return;
    CoverDrawnNow=false;
    DrawRace();
    if(!CoverDrawnNow) DrawCoverExit(FMath::Min(Canvas->SizeX/1280.f,Canvas->SizeY/720.f));
    auto* Driver=Cast<ACircuitDriver>(GetOwningPlayerController());
    if(!Driver || !Driver->MenuOpen()) return;
    const auto* Game=GetWorld()->GetAuthGameMode<ACircuitRoyale>();
    DrawPausePanel(*Driver,Game && Game->Stage==ECircuitStage::Selection,FMath::Min(Canvas->SizeX/1280.f,Canvas->SizeY/720.f));
}

void ACircuitHUD::DrawRace()
{
    auto* Server=GetWorld()->GetAuthGameMode<ACircuitRoyale>();
    auto* Net=GetWorld()->GetGameState<ACircuitOnlineState>();
    const auto Stage=Server ? Server->Stage : Net ? ECircuitStage(Net->Stage) : ECircuitStage::Assembly;
    if(auto* Audio=GetWorld()->GetSubsystem<UCircuitSoundscape>()){
        const auto Music=Stage==ECircuitStage::Selection ? ECircuitMusic::Briefing :
            Stage==ECircuitStage::Racing || Stage==ECircuitStage::Countdown ? ECircuitMusic::Race : ECircuitMusic::Silent;
        Audio->SetMusic(Music);
    }
    const float S=FMath::Min(Canvas->SizeX/1280.f,Canvas->SizeY/720.f);
    const float W=Canvas->SizeX/S,H=Canvas->SizeY/S;
    const FLinearColor Ink(.022,.031,.039,.9), White(.98,.97,.91,1), Faint(.64,.71,.72,1), Teal(.23,.91,.86,1), Gold(1,.64,.22,1), Red(1,.30,.17,1);
    auto Box=[&](float X,float Y,float Width,float Height,FLinearColor C){DrawRect(C,X*S,Y*S,Width*S,Height*S);};
    auto Line=[&](float X,float Y,float A,float B,FLinearColor C,float T=1){DrawLine(X*S,Y*S,A*S,B*S,C,T*S);};
    auto Txt=[&](const FString& Str,float X,float Y,float Size,FLinearColor C,bool Center=false)
    {
        DrawLabel(Str,{X,Y},Size,S,C,TEXT("Regular"),Center ? .5f : 0.f);
    };
    auto Circle=[&](FVector2D C,float Radius,FLinearColor Color,int Segments)
    {
        FVector2D Prev=C+FVector2D(Radius,0);
        for(int I=1;I<=Segments;++I)
        {
            float A=2*PI*I/Segments; FVector2D Next=C+FVector2D(FMath::Cos(A),FMath::Sin(A))*Radius;
            Line(Prev.X,Prev.Y,Next.X,Next.Y,Color,1.3); Prev=Next;
        }
    };
    auto* Driver=Cast<ACircuitDriver>(GetOwningPlayerController());
    if(Server && Driver && Driver->IsPaused()){
        // A paused options panel must not fast-forward the map replay on resume.
        Replay.LastUpdate=0.;
        if(Server->Stage==ECircuitStage::Selection) DrawBriefing(*Server,S);
        if(Server->Stage!=ECircuitStage::Results) return;
    }
    if(Server && Server->Stage==ECircuitStage::Selection) { DrawBriefing(*Server,S); return; }
    auto* Guest=Cast<ACircuitOnlineDriver>(Driver);
    if(!Server && (!Guest || !Net))return;
    const bool Waiting=Server ? Server->WaitingForGrid : Net->Lobby;
    bool Covered=Stage==ECircuitStage::PreparingGrid || Stage==ECircuitStage::Assembly;
    if(!Server){
        const bool Seated=Net->Drivers.IsValidIndex(Guest->Seat);
        // A late guest may be eliminated before the first frame. Check the
        // current spectator car instead of waiting for an unseen wreck.
        const bool Spectating=Seated && Net->Drivers[Guest->Seat].Hull<=0;
        const int32 ViewSeat=Spectating ? Guest->Watched : Guest->Seat;
        auto* ViewCar=Net->Drivers.IsValidIndex(ViewSeat) ? Net->Drivers[ViewSeat].Car.Get() : nullptr;
        bool LocalReady=GuestGridReadiness.Update(ViewCar,Net->GetField());
        if(!LocalReady && Stage==ECircuitStage::Racing && IsValid(ViewCar) &&
           (Spectating || GuestGridReadiness.WaitSeconds>=10.)) {
            // A missing screen timestamp must never cover a live online match.
            GuestGridReadiness.UsedFallback=true;
            GuestGridReadiness.Ready=LocalReady=true;
        }
        Covered|=Waiting || !Seated || (!LocalReady && Stage!=ECircuitStage::Results);
    }
    if(Covered){DrawCover(S);return;}
    const FCircuitRaceView Race=Server ? FCircuitRaceView{Server->Rigs,Server->Caches,Server->Sites,Server->Feed,Server->TeamPlace,
        Server->Zone,Server->Stage,Server->Format,Server->Venue,0,Server->Watched,Server->Waypoint,Server->AliveCount,
        Server->TeamsAlive,Server->Winner,Server->Lock,Server->Clock,Server->Countdown,Server->ShowAtlas,Server->WideMinimap,Server->SupplySite,Server->SquadOrderFor(0),Server->GetActiveBotDifficulty()}
        : Net->View(Guest->Seat,Guest->Watched,Guest->Waypoint,Guest->Chart,Guest->Wide,Guest->SquadSite);
    const auto* G=&Race;
    if(!G->Rigs.IsValidIndex(G->LocalId)) return;
    const bool End=G->Stage==ECircuitStage::Results;
    if(!End && (!G->Rigs.IsValidIndex(G->Watched) || !G->Rigs[G->Watched].Car.IsValid()))return;
    const auto& Human=G->Rigs[G->LocalId];
    if(auto* Audio=GetWorld()->GetSubsystem<UCircuitSoundscape>()){
        Audio->SetDistrict(Race.Venue);
        Audio->MatchCues(Race);
    }
    Replay.Record(Race);
    if(const auto* Camera=Cast<ACircuitMountainCamera>(PlayerOwner->PlayerCameraManager);Camera && Camera->ShotPlaying() && !G->ShowAtlas) {
        DrawCinematic(Race,*Camera,S);
        return;
    }
    if(!End)
    {
        RefreshEnemyContacts(Race);
        const auto& View=G->Rigs[G->Watched];
        using namespace CircuitInterface;
        DrawRaceStatus(Race,S);
        DrawInstruments(Race,S);
        if(G->ShowAtlas) {
            DrawDistrictChart(*G,S);
            return;
        }

        DrawDrivingDial(*G,S);
        DrawStartLights(Race,S);
        DrawCombatFeedback(Race,S);
        const bool Gamepad=Driver && Driver->UsingGamepad();
        if(!Human.Alive()) {
            const FString Place=G->TeamSize()==1 ? FString::Printf(TEXT("PLACED #%d"),Human.Place) : FString(TEXT("BUGGY OUT"));
            const FString Source=Human.EliminatedBy.IsEmpty() ? FString() : TEXT("    /    ")+Human.EliminatedBy;
            const bool Final=G->TeamPlace.IsValidIndex(Human.Team) && G->TeamPlace[Human.Team]>0;
            const float Half=Final?272.f:204.f;
            Box(W*.5f-Half,H-62,Half*2,40,Panel);
            DrawLabel(Place+Source,{W*.5f-Half+14,H-53},17,S,Paper,TEXT("Bold"));
            const FString Keys=FString(Gamepad?TEXT("D-pad up   Next buggy"):TEXT("E   Next buggy"))+
                (Final?(Gamepad?TEXT("      Menu   Leave"):TEXT("      M   Leave")):TEXT(""));
            DrawLabel(Keys,{W*.5f+Half-14,H-51},15,S,Mint,TEXT("Bold"),1);
            return;
        }
        // Keep transients near their instruments and away from the driving line.
        constexpr float NoticeInset=221.f;
        auto Tip=[&](const TCHAR* Message,FLinearColor Tint) {
            DrawScrim({24,H-NoticeInset},{334,29},S,Color(0x091116,.92f),Color(0x091116,.78f),true);
            DrawLabel(Message,{191,H-NoticeInset+5},15,S,Tint,TEXT("Bold"),.5f);
        };
        if(G->Stage!=ECircuitStage::Racing) {
            if(G->Stage==ECircuitStage::Countdown)
                Tip(Gamepad?TEXT("Hold L3 while accelerating to boost"):TEXT("Hold Shift while accelerating to boost"),Ice);
            return;
        }
        if(G->Clock<Human.LootFlashUntil) {
            const float Remaining=Human.LootFlashUntil-G->Clock;
            const float Y=H-NoticeInset+FMath::Clamp(Remaining-1.82f,0.f,.18f)*27.f;
            const auto Surface=Color(0x091116,.85f);
            DrawScrim({165,Y},{193,29},S,Surface,Color(0x091116,.65f),true);
            Box(165,Y,2,29,Amber);
            DrawLabel(Human.LootMessage,{175,Y+5},15,S,Paper,TEXT("Bold"));
            Box(167,Y+27,191*FMath::Clamp(Remaining*.5f,0.f,1.f),2,Amber);
        } else if(Human.BoostLocked) {
            Tip(TEXT("Drive to recharge. Boost returns at 25%."),Amber);
        } else if(G->Clock<4.f && Human.Occupied()==0 && !G->Outside(G->Watched)) {
            Tip(Gamepad?TEXT("RB   Fire     Ram crates for loot     View   Map"):TEXT("LMB   Fire     Ram crates for loot     V   Map"),Paper);
        }

        const FCircuitCache* Nearby=nullptr;
        double Best=2600;
        const auto Forward=View.Car->GetActorForwardVector();
        for(const auto& Cache:G->Caches) {
            if(!Cache.Available) continue;
            const FVector ToCache=Cache.Position-View.Position();
            const double Distance=ToCache.Size2D();
            if(Distance<Best && FVector::DotProduct(Forward,ToCache)>0) {
                Nearby=&Cache;
                Best=Distance;
            }
        }
        FVector2D Pixel;
        if(Nearby && PlayerOwner->ProjectWorldLocationToScreen(Nearby->Position+FVector(0,0,155),Pixel)) {
            const float X=Pixel.X/S,Y=Pixel.Y/S;
            const bool UnderStatus=(X<321 || X>W-336) && Y<286;
            const bool UnderMap=X>W-342 && Y>H-373;
            const bool UnderDash=X<365 && Y>H-NoticeInset-5;
            if(!UnderStatus && !UnderMap && !UnderDash && X>110 && X<W-110 && Y>116 && Y<H-208) {
                const bool Full=View.FirstEmpty()==INDEX_NONE;
                const bool Charge=Full && !Nearby->IsSalvage && View.BoostCharge<99.5f;
                const auto Caption=Full ? (Charge?TEXT("BOOST"):TEXT("SMASH")) : Nearby->IsSalvage ? TEXT("SALVAGE") : TEXT("LOOT");
                const auto Marker=Charge?Ice:Amber;
                // A small offset label leaves the road, crate and sight visible.
                const float Side=X>W*.68f?-1.f:1.f;
                const float Span=Full?91.f:Nearby->IsSalvage?98.f:78.f;
                const float Left=X+Side*16-(Side<0?Span:0);
                const float Top=Y-28;
                Box(Left,Top,Span,20,Color(0x091116,.78f));
                DrawLabel(FString::Printf(TEXT("%s  %d m"),Caption,FMath::RoundToInt(Best*.01)),
                    {Left+Span*.5f,Top+2},13,S,Marker,TEXT("Bold"),.5f);
                Line(X,Y,X+Side*16,Top+10,Carbon,3);
                Line(X,Y,X+Side*16,Top+10,Marker,1.35f);
                Box(X-3,Y-3,6,6,Carbon);
                Box(X-2,Y-2,4,4,Marker);
            }
        }
        if(G->TeamSize()>1) for(int I=0;I<G->Rigs.Num();++I) {
            const auto& Ally=G->Rigs[I];
            if(I==G->LocalId || !G->Allied(G->LocalId,I) || !Ally.Alive() || FVector::DistSquared2D(Human.Position(),Ally.Position())>FMath::Square(14000.)) continue;
            FVector2D Point;
            if(!PlayerOwner->ProjectWorldLocationToScreen(Ally.Position()+FVector(0,0,205),Point)) continue;
            const auto P=Point/S;
            if(P.X<65 || P.X>W-65 || P.Y<105 || P.Y>H-205) continue;
            if((P.X<292 && P.Y<222) || (P.X>W-311 && (P.Y<301 || P.Y>H-373)) ||
               (P.X<420 && P.Y>H-NoticeInset-5)) continue;
            DrawLabel(Ally.Name,P-FVector2D(0,18),14,S,Teal,TEXT("Bold"),.5,true);
            Line(P.X-4,P.Y-3,P.X,P.Y+1,Teal,2);Line(P.X,P.Y+1,P.X+4,P.Y-3,Teal,2);
        }
        if(G->Rigs.IsValidIndex(G->Lock) && G->Rigs[G->Lock].Alive()) {
            const auto& Rival=G->Rigs[G->Lock];
            if(PlayerOwner->ProjectWorldLocationToScreen(Rival.Position()+FVector(0,0,105),Pixel)) {
                const float X=Pixel.X/S,Y=Pixel.Y/S;
                Circle({X,Y},18,Gold,20);
                Txt(Rival.Name,X,Y-45,15,White,true);
                Box(X-20,Y+24,40,3,Ink);
                Box(X-20,Y+24,.4f*Rival.Hull,3,Gold);
            }
        }
        DrawWeaponSight(Race,S);
        DrawDamageCue(Race,S);
        return;
    }
    DrawResults(Race,S,Server!=nullptr);
}
