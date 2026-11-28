#include "CircuitHUD.h"
#include "CircuitMountainCamera.h"
#include "CircuitSoundscape.h"
#include "CircuitInterface.h"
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
    if(FParse::Param(FCommandLine::Get(),TEXT("CircuitControllerDriveCheck"))) RunControllerDriveCheck();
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
    auto Pressed=[this](FKey Key){return IsInputKeyDown(Key) || WasInputKeyJustPressed(Key);};
    return (Pressed(EKeys::LeftMouseButton) ? Primary : 0)
        | (Pressed(EKeys::RightMouseButton) ? Loot : 0)
        | (Pressed(EKeys::F) ? Keyboard : 0);
}

void ACircuitDriver::TogglePauseMenu()
{
    if(GetNetMode()!=NM_Standalone)return;
    if(DisplayPreviewing()){FinishDisplay(false);return;}
    const bool Opening=!IsPaused();
    if(!SetPause(Opening))return;
    if(Opening) {OptionCursor=0;ReadDisplay();}
    if(auto* Game=GetWorld()->GetAuthGameMode<ACircuitRoyale>()) Game->UpdatePointerMode();
    else {
        bShowMouseCursor=Opening;bEnableClickEvents=Opening;bEnableMouseOverEvents=Opening;
        if(Opening){FInputModeGameAndUI Mode;Mode.SetHideCursorDuringCapture(false);SetInputMode(Mode);}
        else SetInputMode(FInputModeGameOnly());
    }
}
void ACircuitDriver::PauseDistricts()
{
    if(!IsPaused() || DisplayPreviewing())return;
    if(auto* Course=GetWorld()->GetAuthGameMode<ACircuitPractice>()){SetPause(false);Course->ReturnToBriefing();return;}
    if(auto* G=GetWorld()->GetAuthGameMode<ACircuitRoyale>()){SetPause(false);G->OpenDistrict(G->Venue,false);}
}
void ACircuitDriver::ExitToDesktop()
{
    if(DisplayPreviewing())return;
    auto* G=GetWorld()->GetAuthGameMode<ACircuitRoyale>();
    if(IsPaused() || (G && (G->Stage==ECircuitStage::Selection || G->Stage==ECircuitStage::Results)))UKismetSystemLibrary::QuitGame(this,this,EQuitPreference::Quit,false);
}
FString ACircuitDriver::QualityLabel() const
{
    const TCHAR* Names[]={TEXT("Low"),TEXT("Medium"),TEXT("High"),TEXT("Ultra"),TEXT("Cinematic")};
    const int32 Q=GEngine->GetGameUserSettings()->GetOverallScalabilityLevel();
    return Q>=0 && Q<5?Names[Q]:TEXT("Custom");
}
void ACircuitDriver::CycleQuality()
{
    if(!IsPaused() || DisplayPreviewing())return;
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
        const FString Photo=FString(TEXT("/Game/DustCircuit/Navigation/Briefing_"))+Key;
        ConstructorHelpers::FObjectFinder<UTexture2D> Art(*Photo);
        VenueArt.Add(Art.Object);
    }
}

void ACircuitHUD::DrawHUD()
{
    Super::DrawHUD();
    auto* Server=GetWorld()->GetAuthGameMode<ACircuitRoyale>();
    if(!Canvas) return;
    auto* Net=GetWorld()->GetGameState<ACircuitOnlineState>();
    const auto Stage=Server ? Server->Stage : Net ? ECircuitStage(Net->Stage) : ECircuitStage::Assembly;
    if(auto* Audio=GetWorld()->GetSubsystem<UCircuitSoundscape>()){
        const auto Music=Stage==ECircuitStage::Selection ? ECircuitMusic::Briefing :
            Stage==ECircuitStage::Racing ? ECircuitMusic::Race : ECircuitMusic::Silent;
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
        if(Server->Stage==ECircuitStage::Selection) DrawBriefing(*Server,S);
        DrawPausePanel(*Driver,Server->Stage==ECircuitStage::Selection,S);
        return;
    }
    if(Server && Server->Stage==ECircuitStage::Selection) { DrawBriefing(*Server,S); return; }
    auto* Guest=Cast<ACircuitOnlineDriver>(Driver);
    if(!Server && (!Guest || !Net))return;
    const bool Waiting=Server ? Server->WaitingForGrid : Net->Lobby;
    bool Cover=Stage==ECircuitStage::PreparingGrid || Stage==ECircuitStage::Assembly;
    if(!Server){
        const bool Seated=Net->Drivers.IsValidIndex(Guest->Seat);
        // Warm the local view even while the host is waiting in the lobby.
        const bool LocalReady=Seated && GuestGridReadiness.Update(Net->Drivers[Guest->Seat].Car.Get(),Net->GetField());
        Cover|=Waiting || !Seated || (!LocalReady && Stage!=ECircuitStage::Results);
    }
    if(Cover){
        const int32 Venue=FMath::Clamp(Server ? Server->Venue : Net->Venue,0,ACircuitRoyale::VenueCount()-1);
        Box(0,0,W,H,FLinearColor(.012,.017,.02,1));
        const float PhotoW=FMath::Min(W,1280.f),PhotoH=PhotoW*.5625f;
        DrawTexture(VenueArt[Venue],(W-PhotoW)*.5f*S,(H-PhotoH)*.5f*S,PhotoW*S,PhotoH*S,0,0,1,1,FLinearColor::White,BLEND_Opaque);
        DrawScrim({0,H-226},{W,226},S,CircuitInterface::Color(0x0a1111,0),CircuitInterface::Carbon);
        const float Left=(W-PhotoW)*.5f+44;
        DrawLabel(Waiting?TEXT("MULTIPLAYER GRID"):TEXT("DISTRICT DEPLOYMENT"),{Left,H-155},15,S,CircuitInterface::Mint,TEXT("Bold"));
        DrawLabel(FString(ACircuitRoyale::VenueName(Venue)).ToUpper(),{Left-2,H-135},45,S,White,TEXT("Bold Italic"));
        const FString Format=ACircuitRoyale::FormatName(Server?Server->Format:ECircuitFormat(Net->Format));
        DrawLabel(Format+TEXT("   /   10 drivers"),{Left,H-78},18,S,White);
        Box(Left,H-51,PhotoW-88,1,CircuitInterface::Rail);
        FString Status=TEXT("Preparing the starting grid");
        if(Waiting && Server)Status=FString::Printf(TEXT("HOST LOBBY    %s    /    %d of 10 human drivers    /    ENTER  Start    M  Leave"),*Server->LobbyEndpoint,GetWorld()->GetNumPlayerControllers());
        else if(Waiting)Status=FString::Printf(TEXT("ONLINE GRID    %d of 10 human drivers    /    Waiting for host"),Net->Humans);
        else if(Server)Status+=TEXT("    /    M  District selection");
        DrawLabel(Status,{Left,H-40},17,S,Faint);
        return;
    }
    const FCircuitRaceView Race=Server ? FCircuitRaceView{Server->Rigs,Server->Caches,Server->Sites,Server->Feed,Server->TeamPlace,
        Server->Zone,Server->Stage,Server->Format,Server->Venue,0,Server->Watched,Server->Waypoint,Server->AliveCount,
        Server->TeamsAlive,Server->Winner,Server->Lock,Server->Clock,Server->Countdown,Server->ShowAtlas,Server->WideMinimap,Server->SupplySite,Server->SquadOrderFor(0),Server->GetActiveBotDifficulty()}
        : Net->View(Guest->Seat,Guest->Watched,Guest->Waypoint,Guest->Chart,Guest->Wide,Guest->SquadSite);
    if(auto* Audio=GetWorld()->GetSubsystem<UCircuitSoundscape>()) Audio->SetDistrict(Race.Venue);
    const auto* G=&Race;
    if(!G->Rigs.IsValidIndex(G->LocalId) || !G->Rigs.IsValidIndex(G->Watched) || !G->Rigs[G->Watched].Car.IsValid())return;
    RefreshEnemyContacts(Race);
    const auto& Human=G->Rigs[G->LocalId];
    const auto& View=G->Rigs[G->Watched];
    bool End=G->Stage==ECircuitStage::Results;
    if(!End)
    {
        using namespace CircuitInterface;
        Box(24,20,282,74,Panel); Box(24,20,3,74,Amber);
        DrawLabel(Race.MatchTitle(),{38,28},15,S,Amber,TEXT("Bold"));
        const float CountWidth=DrawLabel(FString::Printf(TEXT("%02d"),G->AliveCount),{37,43},37,S,Paper,TEXT("Bold Italic"));
        DrawLabel(TEXT("ALIVE"),{43+CountWidth,62},15,S,Muted,TEXT("Bold"));
        DrawLabel(G->TeamSize()==1 ? FString::Printf(TEXT("%d ELIMS"),Human.Kills) : FString::Printf(TEXT("%d %s"),G->TeamsAlive,G->TeamsAlive==1?TEXT("TEAM"):TEXT("TEAMS")),
                  {291,61},16,S,Paper,TEXT("Bold"),1);
        const bool Outside=G->Outside(G->Watched);
        const FLinearColor Signal=Outside?Danger:(G->Zone.Closing?Amber:Mint);
        Box(W-232,20,208,74,Panel); Box(W-27,20,3,74,Signal);
        DrawLabel(FString::Printf(TEXT("STORM  /  PHASE %d"),G->Zone.Phase),{W-218,28},15,S,Muted,TEXT("Bold"));
        if(G->Zone.DuelIn>=0) {
            Box(W-232,98,208,52,Panel); Box(W-27,98,3,52,Amber);
            DrawLabel(TEXT("FINAL TWO"),{W-218,103},13,S,Amber,TEXT("Bold"));
            const FString Surge=G->Zone.DuelIn>0
                ? FString::Printf(TEXT("Storm surge in %ds"),FMath::CeilToInt(G->Zone.DuelIn)) : TEXT("Storm surge active");
            DrawLabel(Surge,{W-218,122},18,S,Paper,TEXT("Bold"));
        }
        const int Seconds=FMath::Max(0,FMath::CeilToInt(G->Zone.Seconds));
        DrawLabel(FString::Printf(TEXT("%d:%02d"),Seconds/60,Seconds%60),{W-218,46},32,S,Paper,TEXT("Bold Italic"));
        DrawLabel(G->Zone.Closing?TEXT("CLOSING"):TEXT("HOLDING"),{W-38,61},14,S,Signal,TEXT("Bold"),1);
        int32 Row=0;
        for(int I=G->Feed.Num()-1; I>=0 && Row<3;--I,++Row)
        {
            Box(24,104+Row*24,240,21,Ink); Txt(G->Feed[I].Text,34,105+Row*24,15,White);
        }
        const FCircuitCache* Nearby=nullptr;
        double Best=2600;
        for(const auto& Cache:G->Caches)
        {
            if(!Cache.Available) continue;
            const double Distance=FVector::Dist2D(View.Position(),Cache.Position);
            if(Distance>=Best) continue;
            const FVector ToCache=Cache.Position-View.Position();
            if(FVector::DotProduct(View.Car->GetActorForwardVector(),ToCache)>0)
            {Nearby=&Cache; Best=Distance;}
        }
        if(Outside && G->Stage==ECircuitStage::Racing) {
            Box(W/2-154,26,308,35,Ink);
            Txt(FString::Printf(TEXT("OUTSIDE ZONE   /   -%.1f HULL/S"),G->Zone.Damage),W/2,32,19,Red,true);
        }
        DrawInstruments(Race,S);
        if(Human.Alive())
        {
            if(G->Clock<10 && !G->ShowAtlas){
                Box(W/2-161,H-54,322,30,Panel);
                DrawLabel(Driver && Driver->UsingGamepad()?TEXT("RB  Fire     Ram crates for loot     View  Map"):TEXT("LMB  Fire     Ram crates for loot     V  Map"),{W/2,H-49},16,S,Paper,TEXT("Regular"),.5f);
            }
            if(G->Clock<Human.LootFlashUntil)
            {
                Box(W/2-160,H-113,320,31,Ink);
                Txt(Human.LootMessage,W/2,H-108,16,White,true);
            }
            if(Nearby && G->Stage!=ECircuitStage::Results)
            {
                FVector2D P;
                if(PlayerOwner->ProjectWorldLocationToScreen(Nearby->Position+FVector(0,0,115),P))
                {
                    float X=P.X/S,Y=P.Y/S;
                    if(X>110 && X<W-110 && Y>116 && Y<H-180)
                    {
                        const bool Salvage=Nearby->IsSalvage;
                        Box(X-83,Y-9,166,22,Ink);
                        Txt(FString::Printf(TEXT("%s  %dm"),View.FirstEmpty()==INDEX_NONE?TEXT("RACK FULL"):Salvage?TEXT("WRECK CRATE"):TEXT("SUPPLY CRATE"),FMath::RoundToInt(Best*.01)),X,Y-8,14,Gold,true);
                    }
                }
            }
            if(G->TeamSize()>1 && !G->ShowAtlas) for(int I=0;I<G->Rigs.Num();++I) {
                const auto& Ally=G->Rigs[I];
                if(I==G->LocalId || !G->Allied(G->LocalId,I) || !Ally.Alive() || FVector::DistSquared2D(Human.Position(),Ally.Position())>FMath::Square(14000.)) continue;
                FVector2D Point;
                if(!PlayerOwner->ProjectWorldLocationToScreen(Ally.Position()+FVector(0,0,205),Point)) continue;
                const auto P=Point/S;
                if(P.X<65 || P.X>W-65 || P.Y<105 || P.Y>H-155) continue;
                DrawLabel(Ally.Name,P-FVector2D(0,18),14,S,Teal,TEXT("Bold"),.5,true);
                Line(P.X-4,P.Y-3,P.X,P.Y+1,Teal,2);Line(P.X,P.Y+1,P.X+4,P.Y-3,Teal,2);
            }
            if(G->Rigs.IsValidIndex(G->Lock) && G->Rigs[G->Lock].Alive())
            {
                const auto& R=G->Rigs[G->Lock];
                FVector2D Pixel;
                if(PlayerOwner->ProjectWorldLocationToScreen(R.Position()+FVector(0,0,105),Pixel))
                {
                    float X=Pixel.X/S,Y=Pixel.Y/S;
                    Circle({X,Y},18,Gold,20);
                    Txt(R.Name,X,Y-45,15,White,true);
                    Box(X-20,Y+24,40,3,Ink); Box(X-20,Y+24,.4f*R.Hull,3,Gold);
                }
            }
            if(G->Stage==ECircuitStage::Racing) {
                DrawWeaponSight(Race,S);
                if(!G->ShowAtlas) DrawDamageCue(Race,S);
            }
        }
        else Txt(G->TeamSize()==1?FString::Printf(TEXT("PLACED #%d     /     E  Next buggy"),Human.Place):TEXT("BUGGY ELIMINATED     /     E  Next buggy"),W/2,H-50,21,White,true);
        if(G->ShowAtlas) DrawDistrictChart(*G,S);
        else DrawDrivingDial(*G,S);
        if(G->Stage==ECircuitStage::Countdown)
        {
            const float L=W*.5f-162,T=104;
            const int32 Count=FMath::Clamp(FMath::CeilToInt(G->Countdown),1,4);
            Box(L,T,324,98,FLinearColor(.012,.02,.022,.94));
            DrawLabel(FString(G->VenueName(G->Venue)).ToUpper(),{L+14,T+8},14,S,Gold,TEXT("Bold"));
            DrawLabel(FString::Printf(TEXT("START IN %d"),Count),{L+14,T+28},30,S,White,TEXT("Bold Italic"));
            DrawLabel(G->TeamSize()==1 ? FString(TEXT("Outlast the other 9 buggies")) : G->TeamName(Human.Team)+TEXT(" squad  /  Last team standing wins"),{L+15,T+67},16,S,Faint);
            for (int32 I=0; I<4; ++I)
                Box(L+204+I*27,T+34,19,14,I<=4-Count?Gold:FLinearColor(.11,.15,.15,1));
        } else if(G->Stage==ECircuitStage::Racing && G->Clock<.85f) {
            Box(W*.5f-49,109,98,43,Teal);
            DrawLabel(TEXT("GO"),{W*.5f,110},35,S,FLinearColor(.014,.035,.038,1),TEXT("Bold Italic"),.5f);
        }
        return;
    }
    DrawResults(Race,S,Server!=nullptr);
}
