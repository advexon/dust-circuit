#include "CircuitOnline.h"
#include "CircuitMountainCamera.h"
#include "Camera/CameraComponent.h"
#include "CircuitDriveAudio.h"
#include "CircuitBodyDamage.h"
#include "CircuitField.h"
#include "Net/UnrealNetwork.h"
#include "WheeledVehiclePawn.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerInput.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Misc/ConfigCacheIni.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Text/STextBlock.h"
#include "Framework/Application/SlateApplication.h"
#include "Misc/FileHelper.h"
#include "ImageUtils.h"
#include "UnrealClient.h"
#include "RHI.h"
#include "HAL/FileManager.h"

void UCircuitSession::Init(){
    Super::Init();
    LoadDriverRecords();
    LoadLivery();
    FailureHandle=GEngine->OnNetworkFailure().AddUObject(this,&UCircuitSession::NetworkFailure);
}
void UCircuitSession::Shutdown(){
    if(GEngine)GEngine->OnNetworkFailure().Remove(FailureHandle);
    Super::Shutdown();
}
void UCircuitSession::NetworkFailure(UWorld* World,UNetDriver*,ENetworkFailure::Type Type,const FString& Error){
    if(World && World->GetGameInstance()!=this)return;
    Message=Error.IsEmpty()?TEXT("Connection closed. You can host or join another match."):FString(TEXT("Connection: "))+Error.Left(85);
}
void ACircuitOnlineDriver::BeginPlay(){
    Super::BeginPlay();
    if(IsLocalController() && GetNetMode()==NM_Client){
        bAutoManageActiveCameraTarget=false;
        if(auto* S=GetGameInstance<UCircuitSession>()){
            S->Message.Reset();
            if(!S->PendingEndpoint.IsEmpty()){
                GConfig->SetString(TEXT("DustCircuit.Multiplayer"),TEXT("RecentHost"),*S->PendingEndpoint,GGameUserSettingsIni);
                GConfig->Flush(false,GGameUserSettingsIni);
                S->PendingEndpoint.Reset();
            }
        }
    }
}
void ACircuitOnlineDriver::EndPlay(const EEndPlayReason::Type Reason){
    CloseAddress();Lan.Stop();
    Super::EndPlay(Reason);
}
void ACircuitOnlineDriver::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const {
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);DOREPLIFETIME_CONDITION(ACircuitOnlineDriver,Seat,COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(ACircuitOnlineDriver,SquadSite,COND_OwnerOnly);
}
void ACircuitOnlineDriver::Host(){
    auto* G=GetWorld()->GetAuthGameMode<ACircuitRoyale>();
    if(!IsLocalController() || !G || G->Stage!=ECircuitStage::Selection)return;
    GetGameInstance<UCircuitSession>()->Message.Reset();
    G->FinishRoll();
    G->OpenDistrict(G->SelectedVenue,true,true);
}
void ACircuitOnlineDriver::CloseAddress(){
    if(!JoinPanel.IsValid())return;
    if(GetWorld() && GetWorld()->GetGameViewport())GetWorld()->GetGameViewport()->RemoveViewportWidgetContent(JoinPanel.ToSharedRef());
    JoinPanel.Reset();LanRows.Reset();DrawnRevision=INDEX_NONE;
}
void ACircuitOnlineDriver::Leave(){
    CloseAddress();
    if(const auto* Net=GetWorld()->GetGameState<ACircuitOnlineState>()) BankGuestResult(*Net);
    FCircuitDeployment::Begin(FCircuitDeployment::EKind::Menu,0);
    UGameplayStatics::OpenLevel(this,TEXT("/Game/DustCircuit/Districts/Royale/CinderBasin"),true);
}
void ACircuitOnlineDriver::Join(const FString& Input){
    FString Address=Input.TrimStartAndEnd();
    auto* Session=GetGameInstance<UCircuitSession>();
    bool Valid=!Address.IsEmpty() && Address.Len()<=253;
    FString HostPart=Address,Port;
    if(Address.Split(TEXT(":"),&HostPart,&Port)){
        Valid &= !Port.IsEmpty() && Port.Len()<=5 && FCString::Atoi(*Port)>0 && FCString::Atoi(*Port)<=65535;
        for(TCHAR C:Port) Valid &= C>=TEXT('0') && C<=TEXT('9');
    }
    Valid &= !HostPart.IsEmpty();
    for(TCHAR C:HostPart)Valid &= FChar::IsAlnum(C)||C=='.'||C=='-';
    CloseAddress();
    if(!Valid){
        Session->Message=TEXT("Enter a host name or IPv4 address, optionally followed by a port.");
        if(auto* G=GetWorld()->GetAuthGameMode<ACircuitRoyale>())G->UpdatePointerMode();
        return;
    }
    if(auto* G=GetWorld()->GetAuthGameMode<ACircuitRoyale>())G->UpdatePointerMode();
    Session->PendingEndpoint=Address;
    Session->Message=TEXT("Connecting to ")+Address;
    FCircuitDeployment::Begin(FCircuitDeployment::EKind::Join);
    ClientTravel(Address,TRAVEL_Absolute);
}
void ACircuitOnlineDriver::AskAddress(){
    if(!IsLocalController() || JoinOpen() || !GetWorld()->GetGameViewport())return;
    TSharedPtr<SEditableTextBox> Edit;
    const auto Cancel=[this](){CloseAddress();if(auto* G=GetWorld()->GetAuthGameMode<ACircuitRoyale>())G->UpdatePointerMode();return FReply::Handled();};
    const auto Commit=[this](const FText& Value,ETextCommit::Type T){if(T==ETextCommit::OnEnter)Join(Value.ToString());};
    FString RecentHost;
    GConfig->GetString(TEXT("DustCircuit.Multiplayer"),TEXT("RecentHost"),RecentHost,GGameUserSettingsIni);
    auto Field=SAssignNew(Edit,SEditableTextBox).MinDesiredWidth(370).Text(FText::FromString(RecentHost)).HintText(FText::FromString(TEXT("Host name or IP address"))).OnTextCommitted_Lambda(Commit);
    JoinPanel=SNew(SOverlay)
        +SOverlay::Slot()[SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(0,0,0,.72f))]
        +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
        [SNew(SBox).WidthOverride(530)[SNew(SBorder).Padding(24).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(.028,.048,.052,1))
        [SNew(SVerticalBox)
            +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,16)[SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold",24)).Text(FText::FromString(TEXT("Join a grid")))]
            +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,5)[SNew(STextBlock).Text(FText::FromString(TEXT("Nearby lobbies")))]
            +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,16)[SNew(SBox).MaxDesiredHeight(220)[SNew(SScrollBox)+SScrollBox::Slot()[SAssignNew(LanRows,SVerticalBox)]]]
            +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,5)[SNew(STextBlock).Text(FText::FromString(TEXT("Direct connection")))]
            +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,14)[Field]
            +SVerticalBox::Slot().AutoHeight()[SNew(SHorizontalBox)
                +SHorizontalBox::Slot().AutoWidth()[SNew(SButton).Text(FText::FromString(TEXT("Connect"))).OnClicked_Lambda([this,Edit](){Join(Edit->GetText().ToString());return FReply::Handled();})]
                +SHorizontalBox::Slot().AutoWidth().Padding(10,0)[SNew(SButton).Text(FText::FromString(TEXT("Back"))).OnClicked_Lambda(Cancel)]]]]];
    GetWorld()->GetGameViewport()->AddViewportWidgetContent(JoinPanel.ToSharedRef(),100);
    FInputModeUIOnly Mode;Mode.SetWidgetToFocus(Edit);SetInputMode(Mode);bShowMouseCursor=true;
    FSlateApplication::Get().SetKeyboardFocus(Edit,EFocusCause::SetDirectly);
}
void ACircuitOnlineDriver::JoinListing(const FCircuitLobbyListing& Listing)
{
    GetGameInstance<UCircuitSession>()->DiscoveredPort=Listing.Port;
    Join(Listing.Endpoint);
}

void ACircuitOnlineDriver::UpdateLan()
{
    auto* G=GetWorld()->GetAuthGameMode<ACircuitRoyale>();
    auto* S=GetGameInstance<UCircuitSession>();
    static const bool AutoBrowse=FParse::Param(FCommandLine::Get(),TEXT("CircuitFindLan")) && FParse::Param(FCommandLine::Get(),TEXT("CircuitGuestCheck"));
    if(AutoBrowse && G && G->Stage==ECircuitStage::Selection && !S->UsedStartupAddress && !JoinOpen())
        AskAddress();
    const bool Advertise=G && G->WaitingForGrid && GetNetMode()==NM_ListenServer && G->Stage==ECircuitStage::PreparingGrid;
    Lan.Update(Advertise,JoinOpen(),G?G->Venue:0,G?int32(G->Format):0,GetWorld()->GetNumPlayerControllers(),G?G->HostPort():0);
    if(!LanRows.IsValid())return;
    if(DrawnRevision!=Lan.Revision){
        DrawnRevision=Lan.Revision;
        LanRows->ClearChildren();
        if(Lan.Listings().IsEmpty()){
            const TCHAR* Status=Lan.Listening()?TEXT("Searching this network for a waiting host…"):TEXT("Local discovery unavailable. Enter a host address below.");
            LanRows->AddSlot().AutoHeight().Padding(0,5)[SNew(STextBlock).Text(FText::FromString(Status))];
        }
        for(const auto& Listing:Lan.Listings()){
            const FString Title=FString::Printf(TEXT("%s   /   %s   /   %d of 10   ·   %s"),ACircuitRoyale::VenueName(Listing.Venue),ACircuitRoyale::FormatName(ECircuitFormat(Listing.Format)),Listing.Humans,*Listing.Endpoint);
            LanRows->AddSlot().AutoHeight().Padding(0,2)[SNew(SButton).Text(FText::FromString(Title)).OnClicked_Lambda([this,Listing](){JoinListing(Listing);return FReply::Handled();})];
        }
    }
    if(AutoBrowse && !S->UsedStartupAddress && !Lan.Listings().IsEmpty()){
        S->UsedStartupAddress=true;
        const auto Listing=Lan.Listings()[0];
        JoinListing(Listing);
    }
}

void ACircuitOnlineDriver::ServerDrive_Implementation(uint8 Flags,int8 Steering,uint8 Throttle,uint8 Brake){
    if(Seat<1)return;
    DriveFlags=Flags&63;PadSteer=Steering;PadThrottle=Throttle;PadBrake=Brake;LastInput=FPlatformTime::Seconds();
}
void ACircuitOnlineDriver::ServerTriggers_Implementation(uint8 Buttons){
    if(Seat<1)return;
    TriggerButtons=Buttons&7;
    LastInput=FPlatformTime::Seconds();
    if(auto* G=GetWorld()->GetAuthGameMode<ACircuitRoyale>())G->RemoteTriggers(*this);
}
void ACircuitOnlineDriver::ServerSlot_Implementation(uint8 Action){
    if(Action<=6)if(auto* G=GetWorld()->GetAuthGameMode<ACircuitRoyale>())G->RemoteSlot(*this,Action);
}
bool ACircuitOnlineDriver::InputKey(const FInputKeyParams& Params)
{
    MarkInputDevice(Params);
    const FKey Look=Params.Key;
    if(LookGain()!=1.f || InvertLook()) {
        // Scale the device sample once so the orbit and vertical look agree.
        const bool Vertical=Look==EKeys::MouseY || Look==EKeys::Gamepad_RightY;
        if(Vertical || Look==EKeys::MouseX || Look==EKeys::Gamepad_RightX) {
            FInputKeyParams Scaled=Params;
            Scaled.Delta*=LookGain()*(Vertical && InvertLook()?-1.:1.);
            return Super::InputKey(Scaled);
        }
    }
    if(Params.Event==IE_Pressed && IsLocalController() && !MenuOpen() && !JoinOpen())
        if(auto* RaceHUD=Cast<ACircuitHUD>(GetHUD()); RaceHUD && RaceHUD->HandleReplayKey(Params.Key)) return true;
    if(!JoinOpen() && IsLocalController() && HandleControllerKey(Params))return true;
    // Slate sends a press and release for each wheel notch, often within one game frame.
    const bool Forward=Params.Key==EKeys::MouseScrollDown;
    if(Params.Event==IE_Pressed && (Forward || Params.Key==EKeys::MouseScrollUp) && IsLocalController() && !MenuOpen()) {
        if(GetNetMode()==NM_Client) {
            const auto* Match=GetWorld()->GetGameState<ACircuitOnlineState>();
            if(Match && ECircuitStage(Match->Stage)==ECircuitStage::Racing && !Chart
                && Match->Drivers.IsValidIndex(Seat) && Match->Drivers[Seat].Hull>0) {
                ServerSlot(Forward?3:5);
                return true;
            }
        } else if(auto* Match=GetWorld()->GetAuthGameMode<ACircuitRoyale>()) {
            if(Match->Stage==ECircuitStage::Racing && !Match->ShowAtlas && !Match->Rigs.IsEmpty() && Match->Rigs[0].Alive()) {
                Match->Rigs[0].NextItem(Forward?1:-1);
                return true;
            }
        }
    }
    return Super::InputKey(Params);
}

void ACircuitOnlineDriver::PlayerTick(float Dt){
    Super::PlayerTick(Dt);
    if(!IsLocalController())return;
    UpdateLan();
    if(GetNetMode()==NM_Client){
        if(auto* Net=GetWorld()->GetGameState<ACircuitOnlineState>())GuestTick(Dt,*Net);
    }
}
void ACircuitOnlineDriver::BankGuestResult(const ACircuitOnlineState& Net)
{
    if(GetNetMode()!=NM_Client || RecordedGuestFinish || !Net.Drivers.IsValidIndex(Seat)) return;
    const auto& Mine=Net.Drivers[Seat];
    if(!Net.Places.IsValidIndex(Mine.Team) || Net.Places[Mine.Team]<=0) return;
    RecordedGuestFinish=true;
    FCircuitMatchResult Match;
    Match.Format=Net.Format;
    Match.Place=Net.Places[Mine.Team];
    Match.Teams=Net.Places.Num();
    Match.Kills=Mine.Kills;
    Match.Hits=Mine.Hits;
    Match.Crates=Mine.Boxes;
    Match.Difficulty=Net.BotDifficulty;
    Match.Damage=Mine.Damage;
    Match.Metres=Mine.FinalMetres;
    Match.Seconds=Mine.EliminatedAt>=0.f?Mine.EliminatedAt:Net.Clock;
    GetGameInstance<UCircuitSession>()->RecordFinish(Match);
}
void ACircuitOnlineDriver::GuestTick(float Dt,ACircuitOnlineState& Net){
    if(WasInputKeyJustPressed(EKeys::M)){AskLeave();if(!MenuOpen())return;}
    PeakHumans=FMath::Max(PeakHumans,Net.Humans);
    if(Seat!=INDEX_NONE)
    {
        const int32 Preferred=GetGameInstance<UCircuitSession>()->GetLivery();
        if(Preferred!=LastSentLivery) { ServerChooseLivery(Preferred); LastSentLivery=Preferred; }
    }
    if(!Net.Drivers.IsValidIndex(Seat))return;
    const auto& Mine=Net.Drivers[Seat];
    const bool Results=ECircuitStage(Net.Stage)==ECircuitStage::Results;
    if(!Results) RecordedGuestFinish=false;
    else if(Net.Drivers.IsValidIndex(Net.Winner)) BankGuestResult(Net);
    static const bool CheckingGuest=FParse::Param(FCommandLine::Get(),TEXT("CircuitGuestCheck"));
    if(CheckingGuest) {
        SawSurgeWarning |= Net.DuelIn>0;
        SawActiveSurge |= Net.DuelIn==0;
    }
    if(Mine.Hull>0 && !Results)Watched=Seat;
    else if(Results && Net.Drivers.IsValidIndex(Net.Winner))Watched=Net.Winner;
    else if(!Net.Drivers.IsValidIndex(Watched) || Net.Drivers[Watched].Hull<=0 || WasInputKeyJustPressed(EKeys::E)){
        const bool TeamAlive=Net.Drivers.ContainsByPredicate([&](const FOnlineRig& R){return R.Team==Mine.Team && R.Hull>0;});
        for(int I=1;I<=Net.Drivers.Num();++I){
            int J=(FMath::Max(0,Watched)+I)%Net.Drivers.Num();
            if(Net.Drivers[J].Hull>0 && (!TeamAlive || Net.Drivers[J].Team==Mine.Team)){Watched=J;break;}
        }
    }
    if(Net.Drivers.IsValidIndex(Watched) && IsValid(Net.Drivers[Watched].Car.Get()) && GetViewTarget()!=Net.Drivers[Watched].Car)
        SetViewTarget(Net.Drivers[Watched].Car);
    if(Results) Chart=false;
    else if(WasInputKeyJustPressed(EKeys::V)) Chart=!Chart;
    const auto* Shots=Cast<ACircuitMountainCamera>(PlayerCameraManager);
    const bool Pointer=Chart || (Results && (!Shots || Shots->FinaleFinished())) || MenuOpen();
    if(bool(bShowMouseCursor)!=Pointer){
        bShowMouseCursor=Pointer;bEnableClickEvents=Pointer;bEnableMouseOverEvents=Pointer;
        if(Pointer){FInputModeGameAndUI Mode;Mode.SetHideCursorDuringCapture(false);SetInputMode(Mode);}
        else SetInputMode(FInputModeGameOnly());
    }
    if(!Results && !MenuOpen() && Mine.Hull>0 && Net.Format!=uint8(ECircuitFormat::Solo) &&
       (WasInputKeyJustPressed(EKeys::G) || WasInputKeyJustPressed(EKeys::Gamepad_DPad_Down))) ServerCallSquad(Waypoint);
    if(Chart && WasInputKeyJustPressed(EKeys::P)){
        const int32 Count=ACircuitRoyale::PreviewSites(Net.Venue).Num();
        Waypoint=Count ? (Waypoint+1)%Count : INDEX_NONE;
    }
    if(Chart && WasInputKeyJustPressed(EKeys::X))Waypoint=-1;
    if(!Chart && WasInputKeyJustPressed(EKeys::Z))Wide=!Wide;
    // Guests view a server-owned vehicle, so the pawn's enhanced input camera
    // action never runs for them. Change only the local camera components.
    if(!Results && !Chart && WasInputKeyJustPressed(EKeys::Tab) && Net.Drivers.IsValidIndex(Watched)){
        if(auto* TargetCar=Net.Drivers[Watched].Car.Get(); IsValid(TargetCar)){
            TInlineComponentArray<UCameraComponent*> Cameras(TargetCar);
            UCameraComponent *Back=nullptr, *Front=nullptr;
            for(auto* Camera:Cameras){
                const FString Name=Camera->GetName();
                if(Name.StartsWith(TEXT("BackCamera"))) Back=Camera;
                else if(Name.StartsWith(TEXT("FrontCamera"))) Front=Camera;
            }
            if(Back && Front){
                const bool UseFront=Back->IsActive();
                Back->SetActive(!UseFront);
                Front->SetActive(UseFront);
                if(Back->IsActive()!=UseFront && Front->IsActive()==UseFront) ++CameraChanges;
            }
        }
    }
    uint8 Flags=0, Buttons=0, Gas=0, Brake=0;
    int8 Steering=0;
    if(!Chart && ECircuitStage(Net.Stage)==ECircuitStage::Racing && Mine.Hull>0){
        const FKey Drive[]={EKeys::W,EKeys::S,EKeys::A,EKeys::D,EKeys::SpaceBar};
        for(int I=0;I<5;++I)if(IsInputKeyDown(Drive[I]))Flags|=1<<I;
        if(BoostHeld()) Flags|=32;
        const FKey Arrows[]={EKeys::Up,EKeys::Down,EKeys::Left,EKeys::Right};
        for(int I=0;I<4;++I)if(IsInputKeyDown(Arrows[I]))Flags|=1<<I;
        const float Stick=GetInputAnalogKeyState(EKeys::Gamepad_LeftX);
        Steering=FMath::RoundToInt(FMath::Sign(Stick)*FMath::Clamp((FMath::Abs(Stick)-.18f)/.82f,0.f,1.f)*127.f);
        Gas=FMath::RoundToInt(FMath::Clamp(GetInputAnalogKeyState(EKeys::Gamepad_RightTriggerAxis),0.f,1.f)*255);
        Brake=FMath::RoundToInt(FMath::Clamp(GetInputAnalogKeyState(EKeys::Gamepad_LeftTriggerAxis),0.f,1.f)*255);
        Buttons=WeaponButtons();
        if(WasInputKeyJustPressed(EKeys::BackSpace)) ServerSlot(6);
        const FKey Actions[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::R,EKeys::X};
        for(int I=0;I<5;++I)if(WasInputKeyJustPressed(Actions[I]))ServerSlot(I);
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("CircuitGuestCheck")))TestGuest(Net,Dt,Flags,Buttons);
    if(Buttons!=LastButtons){ServerTriggers(Buttons);LastButtons=Buttons;}
    SendAt-=Dt;
    if(!Results && (SendAt<=0 || Flags!=LastSent)){ServerDrive(Flags,Steering,Gas,Brake);LastSent=Flags;SendAt=.045f;}
}
void ACircuitOnlineDriver::SaveGuestPixels(int32 Width,int32 Height,const TArray<FColor>& Pixels){
    const FString Dir=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Playtests/Network"));
    IFileManager::Get().MakeDirectory(*Dir,true);
    TArray64<uint8> Png;
    FImageUtils::PNGCompressImageArray(Width,Height,Pixels,Png);
    FFileHelper::SaveArrayToFile(Png,*FPaths::Combine(Dir,TEXT("guest.png")));
    UGameViewportClient::OnScreenshotCaptured().RemoveAll(this);
}
void ACircuitOnlineDriver::TestGuest(ACircuitOnlineState& Net,float Dt,uint8& Flags,uint8& Buttons){
    const auto& R=Net.Drivers[Seat];auto* Car=R.Car.Get();if(!Car || TestWrote)return;
    SawGuestBoost|=(R.Boost&FOnlineRig::Active)!=0;
    LeastGuestBoost=FMath::Min(LeastGuestBoost,R.Boost&255);
    if(auto* Audio=Car->FindComponentByClass<UCircuitDriveAudio>()){
        HeardLocalEngine|=Audio->IsVoicePlaying(0) || Audio->IsVoicePlaying(1);
        for(int32 Voice=2; Voice<=4; ++Voice) HeardLocalTires|=Audio->IsVoicePlaying(Voice);
    }
    SawSquadOrder|=SquadSite!=INDEX_NONE;
    if(FParse::Param(FCommandLine::Get(),TEXT("CircuitSquadCheck")) && ECircuitStage(Net.Stage)==ECircuitStage::Racing && Net.Clock>.1f) {
        if(!TestSquadPressed) {InputKey(FInputKeyParams(EKeys::G,IE_Pressed,1.,false));TestSquadPressed=true;}
        else if(!TestSquadReleased && SawSquadOrder) {InputKey(FInputKeyParams(EKeys::G,IE_Released,0.,false));TestSquadReleased=true;}
    }
    if(TestCameraStep<4 && ECircuitStage(Net.Stage)==ECircuitStage::Racing && Net.Clock>(TestCameraStep<2?.5f:2.f)){
        const bool Pressed=(TestCameraStep++%2)==0;
        InputKey(FInputKeyParams(EKeys::Tab,Pressed?IE_Pressed:IE_Released,Pressed?1.:0.,false));
    }
    if(!TestTicks){TestStart=Car->GetActorLocation();++TestTicks;}
    if(!CapturedGuest && FApp::CanEverRender() && Net.Clock>5 && GetViewTarget()==Car){
        UGameViewportClient::OnScreenshotCaptured().AddUObject(this,&ACircuitOnlineDriver::SaveGuestPixels);
        FScreenshotRequest::RequestScreenshot(false);CapturedGuest=true;
    }
    TestDistance=FMath::Max(TestDistance,float(FVector::Dist2D(TestStart,Car->GetActorLocation())));
    if(R.Hull>0 && ECircuitStage(Net.Stage)==ECircuitStage::Racing){
        const auto Here=Car->GetActorLocation();
        FVector Goal(Net.Center,Here.Z);double Best=DBL_MAX;
        if(R.Boxes<2)for(const auto& Box:Net.Boxes){
            const double D=FVector::DistSquared2D(Here,Box.Position);
            if(Box.Available && D<Best){Goal=Box.Position;Best=D;}
        }
        if(Best==DBL_MAX)for(const auto& Other:Net.Drivers){
            if(!Other.Car || Other.Team==R.Team || Other.Hull<=0)continue;
            const double D=FVector::DistSquared2D(Here,Other.Car->GetActorLocation());
            if(D<Best){Goal=Other.Car->GetActorLocation();Best=D;}
        }
        const FVector Dir=(Goal-Here).GetSafeNormal2D();const double Side=FVector::DotProduct(Dir,Car->GetActorRightVector());
        Flags=(Car->GetVelocity().Size2D()<2100?1:0)|(Side>.09?8:Side<-.09?4:0);
        if(FParse::Param(FCommandLine::Get(),TEXT("CircuitBoostCheck")) && (Flags&1) &&
           Net.Clock>1.f && Net.Clock<8.f && FMath::Abs(Side)<.65) Flags|=32;
        if(FMath::Fmod(Net.Clock,1.3f)<.8f)Buttons|=Primary|Loot;
        if(R.Boxes && TestTicks==1) {
            InputKey(FInputKeyParams(EKeys::MouseScrollDown,IE_Pressed,1.,false));
            InputKey(FInputKeyParams(EKeys::MouseScrollDown,IE_Released,0.,false));
            ++TestTicks;
        }
    }
    if(ECircuitStage(Net.Stage)==ECircuitStage::Results && Net.Drivers.IsValidIndex(Net.Winner)){
        const auto* RaceHUD=Cast<ACircuitHUD>(GetHUD());
        // GuestTick precedes DrawHUD. Wait for the rendered report before
        // comparing the final replay sample to the authoritative standings.
        if(RaceHUD && FApp::CanEverRender() && !GUsingNullRHI && RaceHUD->FinalReplayMask()==INDEX_NONE){
            const double Now=FPlatformTime::Seconds();
            if(TestResultsSince==0.) TestResultsSince=Now;
            if(Now-TestResultsSince<.65) return;
        }
        const FString Dir=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Playtests/Network"));
        IFileManager::Get().MakeDirectory(*Dir,true);
        const auto* Field=Net.GetField();
        int32 ResolvedWrecks=0,BlockingWrecks=0;
        for(const auto& SeatState:Net.Drivers) {
            if(SeatState.Hull>0 || !IsValid(SeatState.Car.Get())) continue;
            ++ResolvedWrecks;
            if(SeatState.Car->GetActorEnableCollision() ||
                SeatState.Car->GetMesh()->GetCollisionEnabled()!=ECollisionEnabled::NoCollision)
                ++BlockingWrecks;
        }
        FString Record=FString::Printf(TEXT("{\"seat\":%d,\"entrants\":%d,\"humans\":%d,\"winner\":%d,\"teams\":%d,\"shots\":%d,\"boxes\":%d,\"distanceM\":%.1f,\"clock\":%.2f,\"localTireClouds\":%d,\"localCrateEffects\":%d,\"nearbyCrashes\":%d,\"nearbyWreckBlasts\":%d,\"nearbyDischarges\":%d,\"spottedSamples\":%d,\"viewResolved\":%s}"),Seat,Net.Drivers.Num(),PeakHumans,Net.Winner,Net.Teams,R.Shots,R.Boxes,TestDistance*.01,Net.Clock,Field?Field->RenderedTireClouds:0,Field?Field->RenderedCrates:0,Field?Field->SeenCrashes:0,Field?Field->SeenWrecks:0,Field?Field->SeenDischarges:0,RaceHUD?RaceHUD->SpottedSamples:0,GetViewTarget()==Net.Drivers[Net.Winner].Car?TEXT("true"):TEXT("false"));
        Record=Record.LeftChop(1)+FString::Printf(TEXT(",\"supplySite\":%d,\"surgeWarning\":%s,\"surgeActive\":%s}"),Net.SupplySite,SawSurgeWarning?TEXT("true"):TEXT("false"),SawActiveSurge?TEXT("true"):TEXT("false"));
        Record=Record.LeftChop(1)+FString::Printf(TEXT(",\"damageHudEvents\":%d,\"damageHudKinds\":%d}"),RaceHUD?RaceHUD->DamageHudEvents:0,RaceHUD?int32(RaceHUD->DamageHudKinds):0);
        Record=Record.LeftChop(1)+FString::Printf(TEXT(",\"sawSquadRally\":%s}"),SawSquadOrder?TEXT("true"):TEXT("false"));
        Record=Record.LeftChop(1)+FString::Printf(TEXT(",\"visibleWeaponKicks\":%d,\"visibleWeaponKinds\":%d,\"restoredWeaponKicks\":%d,\"unresolvedWeaponKicks\":%d}"),Field?Field->VisibleWeaponKicks:0,Field?int32(Field->VisibleWeaponKinds):0,Field?Field->RestoredWeaponKicks:0,Field?Field->UnresolvedWeaponKicks:0);
        Record=Record.LeftChop(1)+FString::Printf(TEXT(",\"localEngineAudio\":%s,\"localTireAudio\":%s}"),HeardLocalEngine?TEXT("true"):TEXT("false"),HeardLocalTires?TEXT("true"):TEXT("false"));
        if(FParse::Param(FCommandLine::Get(),TEXT("CircuitNetworkLiveries")))
        {
            const auto* HostBody=Net.Drivers[0].Car ? Net.Drivers[0].Car->FindComponentByClass<UCircuitBodyDamage>() : nullptr;
            const auto* GuestBody=Car->FindComponentByClass<UCircuitBodyDamage>();
            Record=Record.LeftChop(1)+FString::Printf(TEXT(",\"hostLivery\":%d,\"hostLiveryVisible\":%s,\"ownLivery\":%d,\"ownLiveryVisible\":%s}"),
                HostBody ? HostBody->GetLivery() : INDEX_NONE, HostBody && HostBody->HasExpectedLivery() ? TEXT("true") : TEXT("false"),
                GuestBody ? GuestBody->GetLivery() : INDEX_NONE, GuestBody && GuestBody->HasExpectedLivery() ? TEXT("true") : TEXT("false"));
        }
        if(FApp::CanEverRender() && !GUsingNullRHI)
            Record=Record.LeftChop(1)+FString::Printf(TEXT(",\"replayFrames\":%d,\"replayAliveMask\":%d}"),
                RaceHUD?RaceHUD->ReplayFrameCount():0,RaceHUD?RaceHUD->FinalReplayMask():INDEX_NONE);
        Record=Record.LeftChop(1)+FString::Printf(TEXT(",\"guestCameraSwitches\":%d,\"sawGuestBoost\":%s,\"leastGuestBoost\":%d}"),
            CameraChanges,SawGuestBoost?TEXT("true"):TEXT("false"),LeastGuestBoost);
        Record=Record.LeftChop(1)+FString::Printf(TEXT(",\"resolvedWrecks\":%d,\"blockingWrecks\":%d}"),
            ResolvedWrecks,BlockingWrecks);
        using EShot=ACircuitMountainCamera::EShot;
        if(const auto* Shots=Cast<ACircuitMountainCamera>(PlayerCameraManager))
            Record=Record.LeftChop(1)+FString::Printf(TEXT(",\"introShots\":%d,\"wreckShots\":%d,\"finaleShots\":%d}"),
                Shots->ShotCount(EShot::Intro),Shots->ShotCount(EShot::Wreck),Shots->ShotCount(EShot::Finale));
        const int32 LanPort=GetGameInstance<UCircuitSession>()->DiscoveredPort;
        if(LanPort)Record=Record.LeftChop(1)+FString::Printf(TEXT(",\"discoveredGamePort\":%d}"),LanPort);
        FFileHelper::SaveStringToFile(Record,*FPaths::Combine(Dir,TEXT("guest.json")));TestWrote=true;
        FPlatformMisc::RequestExit(false);
    }
}

