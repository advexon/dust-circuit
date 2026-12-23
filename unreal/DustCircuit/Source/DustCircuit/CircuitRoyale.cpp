#include "CircuitRoyale.h"
#include "CircuitField.h"
#include "CircuitPractice.h"
#include "CircuitSoundscape.h"
#include "CircuitBodyDamage.h"
#include "CircuitLivery.h"
#include "CircuitDriveAudio.h"
#include "CircuitHUD.h"
#include "CircuitDeployment.h"
#include "CircuitOnline.h"
#include "CircuitMountainCamera.h"
#include "Engine/Engine.h"
#include "DynamicRHI.h"
#include "RenderTimer.h"
#include "Engine/NetDriver.h"
#include "IPAddress.h"
#include "SocketSubsystem.h"
#include "GameFramework/GameUserSettings.h"
#include "AIController.h"
#include "Engine/TargetPoint.h"
#include "WheeledVehiclePawn.h"
#include "ChaosVehicleMovementComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/AudioComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Sound/SoundBase.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#endif
#include "HAL/IConsoleManager.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
#include "DistrictCharts.inl"
void SignalReady()
{
#if PLATFORM_WINDOWS
    const FString ReadyEvent=FPlatformMisc::GetEnvironmentVariable(TEXT("DUST_CIRCUIT_READY_EVENT"));
    if(ReadyEvent.StartsWith(TEXT("Local\\DustCircuitReady_"))){
        if(HANDLE Ready=::OpenEventW(EVENT_MODIFY_STATE,false,*ReadyEvent)){
            ::SetEvent(Ready);::CloseHandle(Ready);
        }
    }
#endif
}
const TCHAR* Names[] = {TEXT("Rig 07"),TEXT("Sidewinder"),TEXT("Dust Devil"),TEXT("Copperhead"),TEXT("Switchback"),TEXT("Grit"),TEXT("Redline"),TEXT("Drifter"),TEXT("Scorch"),TEXT("Jackal"),TEXT("Vandal"),TEXT("Outrider")};
const TCHAR* Levels[]={TEXT("CinderBasin"),TEXT("WhiteoutRelay"),TEXT("TidebreakPort"),TEXT("EmberCaldera"),TEXT("Terrain001"),TEXT("Terrain002"),TEXT("OsmicRally"),TEXT("SmallCircuit")};
const TCHAR* Venues[]={TEXT("Cinder Basin"),TEXT("Whiteout Relay"),TEXT("Tidebreak Port"),TEXT("Ember Caldera"),TEXT("Granite Pass"),TEXT("Slate Highlands"),TEXT("Osmic Rally"),TEXT("Pavel Circuit")};
const TCHAR* Briefs[]={TEXT("Sunset mesas, quarry roads and mine headframes"),TEXT("Frozen lakes, spruce groves and relay dishes"),TEXT("Rainswept quays, container yards and ship cranes"),TEXT("Lava fields below an erupting volcano"),TEXT("Open mountain trails and high quarry passes"),TEXT("Slate ridges and linked valley roads"),TEXT("A rolling gravel circuit with wooded bends"),TEXT("Walled asphalt, hairpins and a pit straight")};
constexpr float ChartWidths[]={200000,200000,200000,200000,400000,400000,80000,60000};
constexpr float OpeningRadii[]={90000,90000,90000,90000,165000,165000,39000,28500};
static_assert(UE_ARRAY_COUNT(Levels)==UE_ARRAY_COUNT(OpeningRadii) && UE_ARRAY_COUNT(Levels)==UE_ARRAY_COUNT(ChartSites) && UE_ARRAY_COUNT(Levels)==UE_ARRAY_COUNT(ChartWidths));
constexpr float DuelWarningSeconds=12.f;
constexpr float DuelRampSeconds=4.f;
constexpr float DuelStormRate=3.f;

constexpr TCHAR DifficultySection[]=TEXT("DustCircuit.Player");
constexpr TCHAR DifficultyKey[]=TEXT("SoloBotDifficulty");

ECircuitBotDifficulty ReadBotDifficulty(const FString& Name)
{
    if(Name.Equals(TEXT("Easy"),ESearchCase::IgnoreCase)) return ECircuitBotDifficulty::Easy;
    if(Name.Equals(TEXT("Hard"),ESearchCase::IgnoreCase)) return ECircuitBotDifficulty::Hard;
    return ECircuitBotDifficulty::Medium;
}

float StormTime(float RaceTime,float SurgeAt)
{
    if(RaceTime<=SurgeAt) return RaceTime;
    const float Age=RaceTime-SurgeAt;
    const float Ramp=FMath::Min(Age,DuelRampSeconds);
    const float Extra=(DuelStormRate-1.f)*(Ramp*Ramp/(2.f*DuelRampSeconds)+Age-Ramp);
    return RaceTime+Extra;
}

// Invert the curved timeline so the HUD and escape plans count actual driving seconds.
float RaceTimeAtStormTime(float Scheduled,float SurgeAt)
{
    if(Scheduled<=SurgeAt) return Scheduled;
    const float Ahead=Scheduled-SurgeAt;
    const float RampEnd=DuelRampSeconds*(1.f+DuelStormRate)*.5f;
    if(Ahead>=RampEnd) return SurgeAt+DuelRampSeconds+(Ahead-RampEnd)/DuelStormRate;
    const float Acceleration=(DuelStormRate-1.f)/DuelRampSeconds;
    return SurgeAt+(FMath::Sqrt(1.f+2.f*Acceleration*Ahead)-1.f)/Acceleration;
}

struct FPhase { float Duration, EndRadius, Damage; };
constexpr FPhase Phases[] = {{30,90000,1.5},{48,61000,2},{16,61000,2.5},{40,36000,3},{12,36000,4},{36,16500,5},{10,16500,6},{29,5200,7},{9,5200,9},{24,0,14}};
FVector AimPoint(const FCircuitRig& R) { return R.Position()+FVector(0,0,75); }
FVector Emitter(const FCircuitRig& R)
{
    if(R.PrimaryMount.IsValid()) return R.PrimaryMount->GetSocketLocation(TEXT("Muzzle"));
    return R.Car->GetActorTransform().TransformPositionNoScale(FVector(125,0,88));
}
}
FVector FCircuitRig::Position() const { return Car.IsValid() ? Car->GetActorLocation() : LastPosition; }

int32 ACircuitRoyale::VenueCount(){return UE_ARRAY_COUNT(Levels);}
float ACircuitRoyale::ChartWidth(int32 I){return ChartWidths[I];}
float ACircuitRoyale::OpeningRadius() const{return OpeningRadii[Venue];}
const TCHAR* ACircuitRoyale::VenueName(int32 Index){ return Venues[Index]; }
const TCHAR* ACircuitRoyale::VenueDescription(int32 Index){ return Briefs[Index]; }
const TArray<ACircuitRoyale::FSite>& ACircuitRoyale::PreviewSites(int32 Index) { return ChartSites[Index]; }
void ACircuitRoyale::SelectVenue(int32 Index)
{
    if (Stage==ECircuitStage::Selection && SelectedVenue!=Index && Index>=0 && Index<UE_ARRAY_COUNT(Levels)) {
        SelectedVenue=Index;
        Waypoint=INDEX_NONE;
    }
}
const TCHAR* ACircuitRoyale::BotDifficultyName(ECircuitBotDifficulty Difficulty)
{
    switch(Difficulty) {
        case ECircuitBotDifficulty::Easy: return TEXT("Easy");
        case ECircuitBotDifficulty::Hard: return TEXT("Hard");
        default: return TEXT("Medium");
    }
}

void ACircuitRoyale::SetBotDifficulty(ECircuitBotDifficulty Difficulty)
{
    if(Stage!=ECircuitStage::Selection || Format!=ECircuitFormat::Solo || SelectedBotDifficulty==Difficulty) return;
    SelectedBotDifficulty=Difficulty;
    GConfig->SetString(DifficultySection,DifficultyKey,BotDifficultyName(Difficulty),GGameUserSettingsIni);
    GConfig->Flush(false,GGameUserSettingsIni);
}

void ACircuitRoyale::RollVenue()
{
    if(Stage!=ECircuitStage::Selection || Rolling()) return;
    RollStarted=FPlatformTime::Seconds();
    RollDone=0;
    // Land on any of the other districts, always after at least one full lap.
    FRandomStream Dice{int32(GetTypeHash(FGuid::NewGuid()))};
    RollSteps=VenueCount()+Dice.RandRange(1,VenueCount()-1);
}

void ACircuitRoyale::TickRoll()
{
    if(!Rolling()) return;
    const double T=FMath::Clamp((FPlatformTime::Seconds()-RollStarted)/1.15,0.,1.);
    // Quick at first, then slow into the final card.
    const int32 Step=FMath::Min(RollSteps,FMath::FloorToInt(RollSteps*(1.-FMath::Pow(1.-T,2.4))+.02));
    while(RollDone<Step) {SelectVenue((SelectedVenue+1)%VenueCount());++RollDone;}
    if(T>=1.) RollStarted=-1.;
}

void ACircuitRoyale::FinishRoll()
{
    if(!Rolling()) return;
    SelectVenue((SelectedVenue+RollSteps-RollDone)%VenueCount());
    RollStarted=-1.;
}

void ACircuitRoyale::CycleWaypoint()
{
    const auto& Landmarks=Stage==ECircuitStage::Selection ? PreviewSites(SelectedVenue) : Sites;
    if (!Landmarks.IsEmpty()) Waypoint=(Waypoint+1)%Landmarks.Num();
}
void ACircuitRoyale::UpdatePointerMode()
{
    auto* PC=GetWorld()->GetFirstPlayerController();
    if (!PC) return;
    const auto* Shots=Cast<ACircuitMountainCamera>(PC->PlayerCameraManager);
    const bool Report=Stage==ECircuitStage::Results && (!Shots || Shots->FinaleFinished());
    const bool Pointer=Stage==ECircuitStage::Selection || Report || ShowAtlas || CastChecked<ACircuitDriver>(PC)->MenuOpen();
    PC->bShowMouseCursor=Pointer;
    PC->bEnableClickEvents=Pointer;
    PC->bEnableMouseOverEvents=Pointer;
    if (Pointer) {
        FInputModeGameAndUI Mode;
        Mode.SetHideCursorDuringCapture(false);
        Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
        PC->SetInputMode(Mode);
    } else PC->SetInputMode(FInputModeGameOnly());
}
void ACircuitRoyale::ToggleChart()
{
    ShowAtlas=!ShowAtlas;
    UpdatePointerMode();
}
void ACircuitRoyale::EndPlay(const EEndPlayReason::Type Reason)
{
    if (SuppressedMenuWorld && GetWorld()->GetGameViewport())
        GetWorld()->GetGameViewport()->bDisableWorldRendering=false;
    Super::EndPlay(Reason);
}
void ACircuitRoyale::OpenDistrict(int32 Index,bool Race,bool Host)
{
    FCircuitDeployment::Begin(Race || Host ? FCircuitDeployment::EKind::Race : FCircuitDeployment::EKind::Menu,Index,int32(Format));
    FString Options=FString::Printf(TEXT("Format=%d"),int(Format));
    if(Race) Options+=FString::Printf(TEXT("?Race=1?BotDifficulty=%s"),BotDifficultyName(SelectedBotDifficulty));
    if (Race && Index==SelectedVenue && PreviewSites(Index).IsValidIndex(Waypoint))
        Options+=FString::Printf(TEXT("?Waypoint=%d"),Waypoint);
    const FString Map=FString(TEXT("/Game/DustCircuit/Districts/Royale/"))+Levels[Index];
    if(Host || (Race && GetNetMode()==NM_ListenServer)) Options+=TEXT("?listen");
    if(Race && GetNetMode()==NM_ListenServer) GetWorld()->ServerTravel(Map+TEXT("?")+Options,true);
    else UGameplayStatics::OpenLevel(this,FName(*Map),true,Options);
}

ACircuitRoyale::ACircuitRoyale()
{
    // Plate variants share one enamel atlas and draw their three faces as a single mesh.
    for(int32 Number : {7,12,19,24,31,38,46,53,64,72}) {
        const FString Path=FString::Printf(TEXT("/Game/DustCircuit/Grid/SM_Plate%02d"),Number);
        ConstructorHelpers::FObjectFinder<UStaticMesh> Plate(*Path);
        GridPlates.Add(Plate.Object);
    }
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickGroup=TG_PrePhysics;
    PlayerControllerClass = ACircuitOnlineDriver::StaticClass();
    GameStateClass = ACircuitOnlineState::StaticClass();
    HUDClass = ACircuitHUD::StaticClass();
    static ConstructorHelpers::FClassFinder<APawn> Buggy(TEXT("/Game/VehicleTemplate/Blueprints/OffroadCar/OffroadCar_Pawn"));
    DefaultPawnClass = Buggy.Class;
    static ConstructorHelpers::FObjectFinder<USoundBase> Alert(TEXT("/Game/DustCircuit/Art/S_Alert"));
    AlertSound=Alert.Object;
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Standard(TEXT("/Game/DustCircuit/Armory/SM_Standard"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Gun(TEXT("/Game/DustCircuit/Armory/SM_Repeater"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Scatter(TEXT("/Game/DustCircuit/Armory/SM_Scatter"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Rack(TEXT("/Game/DustCircuit/Loot/SM_RoofRack"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Pod(TEXT("/Game/DustCircuit/Armory/SM_Launcher"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Rocket(TEXT("/Game/DustCircuit/Loot/SM_ArcMissile"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> MysteryBox(TEXT("/Game/DustCircuit/Loot/SM_MysteryCrate"));
    static ConstructorHelpers::FObjectFinder<USoundBase> Pickup(TEXT("/Game/DustCircuit/RaceAudio/S_LootEquip"));
    StandardModel=Standard.Object; ScatterModel=Scatter.Object;
    RackModel=Rack.Object; GunModel=Gun.Object; PodModel=Pod.Object; RocketModel=Rocket.Object;
    CrateModel=MysteryBox.Object;
    LootSound=Pickup.Object;
}

void ACircuitRoyale::BeginPlay()
{
    Super::BeginPlay();
    FParse::Value(FCommandLine::Get(),TEXT("CircuitPlaytest="),RunName);
    RunName=FPaths::MakeValidFileName(FPaths::GetCleanFilename(RunName));
    Format=ECircuitFormat(FMath::Clamp(UGameplayStatics::GetIntOption(OptionsString,TEXT("Format"),0),0,2));
    FString Difficulty;
    GConfig->GetString(DifficultySection,DifficultyKey,Difficulty,GGameUserSettingsIni);
    if(UGameplayStatics::HasOption(OptionsString,TEXT("BotDifficulty")))
        Difficulty=UGameplayStatics::ParseOption(OptionsString,TEXT("BotDifficulty"));
    else if(IsPlaytest() && !UGameplayStatics::HasOption(OptionsString,TEXT("Race")))
        FParse::Value(FCommandLine::Get(),TEXT("CircuitBotDifficulty="),Difficulty);
    SelectedBotDifficulty=ReadBotDifficulty(Difficulty);
    // Rand() only offers 32,768 matches on Windows. Draw a full seed for every grid.
    Seed=int32(GetTypeHash(FGuid::NewGuid()));
    if(IsPlaytest())
    {
        FParse::Value(FCommandLine::Get(),TEXT("CircuitSeed="),Seed);
        FParse::Value(FCommandLine::Get(),TEXT("CircuitTestHumans="),TestHumans);
        TestHumans=FMath::Clamp(TestHumans,2,Entrants);
        CheckArmory=GetNetMode()==NM_Standalone && FParse::Param(FCommandLine::Get(),TEXT("CircuitArmoryCheck"));
        CheckSquad=FParse::Param(FCommandLine::Get(),TEXT("CircuitSquadCheck"));
        CheckBriefing=FParse::Param(FCommandLine::Get(),TEXT("CircuitBriefingCheck"));
        CheckMouse=FParse::Param(FCommandLine::Get(),TEXT("CircuitMouseCheck"));
        CheckHandling=GetNetMode()==NM_Standalone && FParse::Param(FCommandLine::Get(),TEXT("CircuitHandlingCheck"));
        CheckBoost=GetNetMode()==NM_Standalone && FParse::Param(FCommandLine::Get(),TEXT("CircuitBoostCheck"));
        CheckLoot=GetNetMode()==NM_Standalone && FParse::Param(FCommandLine::Get(),TEXT("CircuitLootCheck"));
        CheckDriveAudio=GetNetMode()==NM_Standalone && FParse::Param(FCommandLine::Get(),TEXT("CircuitDriveAudioCheck"));
        CheckCrashes=GetNetMode()==NM_Standalone && FParse::Param(FCommandLine::Get(),TEXT("CircuitCollisionCheck"));
        CheckScenery=GetNetMode()==NM_Standalone && FParse::Param(FCommandLine::Get(),TEXT("CircuitSceneryCheck"));
        int32 Preset;
        if (FParse::Value(FCommandLine::Get(),TEXT("CircuitQuality="),Preset) && Preset>=0 && Preset<=(PLATFORM_DESKTOP ? 4 : 3))
        {
            auto* Settings=GEngine->GetGameUserSettings();
            Settings->SetOverallScalabilityLevel(Preset);
            Settings->ApplyNonResolutionSettings();
        }
        // Historical benchmarks use native resolution. Preset tests use the same scale as players.
        for(const TCHAR* Var : {TEXT("r.DynamicRes.OperationMode"),TEXT("r.VSync"),TEXT("t.MaxFPS")})
            if(auto* C=IConsoleManager::Get().FindConsoleVariable(Var)) C->Set(0,ECVF_SetByCode);
        if(!FParse::Param(FCommandLine::Get(),TEXT("CircuitProfileResolution")))
            if(auto* C=IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenPercentage"))) C->Set(100,ECVF_SetByCode);
    }
    WaitingForGrid=GetNetMode()==NM_ListenServer;
    if (WaitingForGrid)
    {
        UNetDriver* Driver = GetWorld()->GetNetDriver();
        auto Address = Driver->GetLocalAddr();
        ListenPort = Address.IsValid() ? Address->GetPort() : GetWorld()->URL.Port;
        if (!Address.IsValid() || !Address->IsValid())
        {
            bool CanBindAll = false;
            Address = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)->GetLocalHostAddr(*GLog, CanBindAll);
        }
        LobbyEndpoint = FString::Printf(TEXT("UDP %d"), ListenPort);
        if (Address.IsValid() && Address->IsValid() && Address->GetProtocolType() == FNetworkProtocolTypes::IPv4)
            LobbyEndpoint = FString::Printf(TEXT("LAN %s:%d"), *Address->ToString(false), ListenPort);
    }
    Rand.Initialize(Seed);
    const FString Map=UGameplayStatics::GetCurrentLevelName(this,true);
    for(int32 I=0;I<VenueCount();++I) if(Map==Levels[I]) Venue=I;
    SelectedVenue=Venue;
    if(!GetWorld()->GetOutermost()->GetName().Contains(TEXT("/Districts/Royale/"))){
        OpenDistrict(Venue,UGameplayStatics::HasOption(OptionsString,TEXT("Race")));return;
    }
    if (!UGameplayStatics::HasOption(OptionsString,TEXT("Race"))) {
        Stage=ECircuitStage::Selection;
        if (IsPlaytest()) {
            FString Target;
            FParse::Value(FCommandLine::Get(),TEXT("CircuitArena="),Target);
            for (int32 I=0; I<UE_ARRAY_COUNT(Levels); ++I) if(Target==Levels[I]) SelectVenue(I);
            TestVenue=SelectedVenue;
            FParse::Value(FCommandLine::Get(),TEXT("CircuitTestFormat="),TestFormat);
            TestFormat=FMath::Clamp(TestFormat,0,2);
            if(!CheckBriefing) Format=ECircuitFormat(TestFormat);
        }
        return;
    }
    TArray<AActor*> Markers;
    UGameplayStatics::GetAllActorsWithTag(this,TEXT("DistrictSite"),Markers);
    for(AActor* A:Markers) if(A->Tags.Num()>1) Sites.Add({A->Tags[1].ToString(),A->GetActorLocation()});
    Sites.Sort([](const FSite& A,const FSite& B){return A.Name<B.Name;});
    const int32 Pin=UGameplayStatics::GetIntOption(OptionsString,TEXT("Waypoint"),INDEX_NONE);
    if (PreviewSites(Venue).IsValidIndex(Pin))
        Waypoint=Sites.IndexOfByPredicate([&](const FSite& Site){return Site.Name==PreviewSites(Venue)[Pin].Name;});
    InitialWaypoint=Waypoint;
    LastActiveRadius=OpeningRadius();
    if(Sites.IsEmpty()){OpenDistrict(Venue,false);return;}
    if(Mountain()) {
        UGameplayStatics::GetAllActorsWithTag(this,TEXT("PrimaryRoad"),Markers);
        if(!Markers.IsEmpty()) MountainSurface=Markers[0]->FindComponentByClass<UStaticMeshComponent>();
    }
    ChooseDestination();
    if(IsPlaytest()){
        UGameplayStatics::GetAllActorsWithTag(this,TEXT("DistrictProp"),Markers);PropCount=Markers.Num();
    }
}

bool ACircuitRoyale::BareRoad(FVector2D XY,FVector& Surface) const
{
    FHitResult Hit;
    if(MountainSurface) {
        // Query the surveyed drivable mesh directly. Road paint and scenery can overlap its surface.
        const auto& Bounds=MountainSurface->Bounds;
        if(MountainSurface->LineTraceComponent(Hit,FVector(XY,Bounds.Origin.Z+Bounds.BoxExtent.Z+3000.),
                FVector(XY,Bounds.Origin.Z-Bounds.BoxExtent.Z-3000.),FCollisionQueryParams(SCENE_QUERY_STAT(MountainGround),true))) {
            Surface=Hit.ImpactPoint;
            return true;
        }
    }
    FVector Point(XY,0);
    if(!GetWorld()->LineTraceSingleByObjectType(Hit,Point+FVector(0,0,Venue>=4?260000:5500),Point-FVector(0,0,Venue>=4?25000:2200),FCollisionObjectQueryParams(ECC_WorldStatic),FCollisionQueryParams(SCENE_QUERY_STAT(BasinGround),true))) return false;
    const auto* C=Cast<UStaticMeshComponent>(Hit.GetComponent());
    if(!C || !C->GetOwner()->ActorHasTag(TEXT("DistrictGround"))) return false;
    Surface=Hit.ImpactPoint;
    return true;
}

bool ACircuitRoyale::Assemble(APlayerController* PC)
{
    auto* Player=Cast<AWheeledVehiclePawn>(PC->GetPawn());
    if(!Player) return false;
    if(IsPlaytest() && FCString::Strifind(FCommandLine::Get(),TEXT("CircuitStartCheck="))) {WriteStartCheck();return false;}
    TArray<FVector> Slots{Player->GetActorLocation()};
    TArray<float> Heading;
    const bool Authored=AuthoredStart();
    const bool Dealt=SupplySite!=INDEX_NONE ? BuildMountainGrid(Slots,Heading) : !Authored && BuildOpenGrid(Slots,Heading);
    if(Dealt) {
        const FRotator StartYaw(0,Heading[0],0);
        Player->SetActorLocationAndRotation(Slots[0],StartYaw,false,nullptr,ETeleportType::TeleportPhysics);
        PC->SetControlRotation(StartYaw);
        if(!Authored) if(auto* Session=GetGameInstance<UCircuitSession>()) Session->RememberStart(Venue,FVector2D(Slots[0]));
    } else if(Venue>=4) {
        // Fall back to the surveyed grid if no random layout is clear.
        TArray<AActor*> Grid;
        UGameplayStatics::GetAllActorsWithTag(this,TEXT("DistrictGrid"),Grid);
        if(Grid.Num()!=Entrants || Grid.ContainsByPredicate([](const AActor* A){return !A || A->Tags.Num()<2;}))
            return false;
        Grid.Sort([](const AActor& A,const AActor& B){return FCString::Atoi(*A.Tags[1].ToString())<FCString::Atoi(*B.Tags[1].ToString());});
        for(int I=0;I<Grid.Num();++I) {
            if(I) Slots.Add(Grid[I]->GetActorLocation());
            Heading.Add(Grid[I]->GetActorRotation().Yaw);
        }
    }
    TArray<AActor*> GroundActors;
    UGameplayStatics::GetAllActorsWithTag(this,TEXT("DistrictGround"),GroundActors);
    FCollisionQueryParams LaunchQuery(SCENE_QUERY_STAT(CircuitLaunch),false);
    LaunchQuery.AddIgnoredActors(GroundActors);
    const float StartAngle=FMath::Atan2(Slots[0].Y,Slots[0].X);
    for(int32 I=Slots.Num(); I<Entrants; ++I)
    {
        bool Found=false;
        for(int32 J=0; J<150 && !Found; ++J)
        {
            const int Team=I/TeamSize(), Member=I%TeamSize();
            float A=StartAngle+Team*2*PI/(Entrants/TeamSize())+Rand.FRandRange(-.09f,.09f);
            float R=Rand.FRandRange(53800,80700);
            FVector2D XY(R*FMath::Cos(A),R*FMath::Sin(A));
            if(Member) {
                const auto& Leader=Slots[I-Member];
                const float Arc=2*PI*(Member-1)/FMath::Max(1,TeamSize()-1)+A+Rand.FRandRange(-.65f,.65f);
                XY=FVector2D(Leader)+FVector2D(FMath::Cos(Arc),FMath::Sin(Arc))*Rand.FRandRange(3200,7600+J*130);
            }
            FVector Spot, Edge;
            if(!BareRoad(XY,Spot) || !BareRoad(XY+FVector2D(300,0),Edge) || !BareRoad(XY-FVector2D(300,0),Edge) ||
               !BareRoad(XY+FVector2D(0,300),Edge) || !BareRoad(XY-FVector2D(0,300),Edge)) continue;
            // Five clear ground samples can still straddle a gap between containers.
            // Check the full chassis and first 14 m of travel against physics collision.
            const FVector Inward=(-Spot).GetSafeNormal2D();
            FVector Exit;
            if(!BareRoad(XY+FVector2D(Inward)*1400.,Exit) || FMath::Abs(Exit.Z-Spot.Z)>350.) continue;
            const FVector Lift(0,0,118);
            if(GetWorld()->SweepTestByObjectType(Spot+Lift,Exit+Lift,Inward.Rotation().Quaternion(),
                FCollisionObjectQueryParams(ECC_WorldStatic),FCollisionShape::MakeBox(FVector(255,195,118)),LaunchQuery)) continue;
            Found=!Slots.ContainsByPredicate([&](FVector Other){return FVector::DistSquared2D(Other,Spot)<FMath::Square(2200.f);});
            if(Found) Slots.Add(Spot+FVector(0,0,125));
        }
        if(!Found) return false;
    }
    // The local driver keeps their call sign. Shuffle who else turns up.
    TArray<int32> CallSigns;
    for(int32 I=0;I<UE_ARRAY_COUNT(Names);++I) CallSigns.Add(I);
    for(int32 I=1;I<CallSigns.Num()-1;++I) CallSigns.Swap(I,Rand.RandRange(I,CallSigns.Num()-1));
    FActorSpawnParameters Spawn;
    Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    for(int32 I=0;I<Entrants;++I)
    {
        auto* Car=I ? GetWorld()->SpawnActor<AWheeledVehiclePawn>(DefaultPawnClass,Slots[I],FRotator(0,Heading.IsEmpty()?(-Slots[I]).Rotation().Yaw:Heading[I],0),Spawn) : Player;
        if(!Car) { for(int32 J=1;J<Rigs.Num();++J) Rigs[J].Car->Destroy(); Rigs.Reset(); return false; }
        if(GetNetMode()==NM_ListenServer){Car->SetReplicates(true);Car->SetReplicateMovement(true);Car->bAlwaysRelevant=true;Car->SetNetUpdateFrequency(30);}
        if(I && !Car->GetController()) Car->SpawnDefaultController();
        auto& R=Rigs.AddDefaulted_GetRef();
        R.Name=Names[CallSigns[I]]; R.Team=I/TeamSize(); R.Car=Car; R.StartingSpot=R.LastCheck=R.LastPosition=Car->GetActorLocation();
        R.BodyDamage=UCircuitBodyDamage::Install(Car,GridLivery(I));
        R.DriveAudio=UCircuitDriveAudio::Install(Car);
        Car->GetMesh()->SetNotifyRigidBodyCollision(true);
        Car->GetMesh()->SetAllBodiesNotifyRigidBodyCollision(true);
        Car->GetMesh()->SetUseCCD(true);
        Car->GetMesh()->OnComponentHit.AddDynamic(this,&ACircuitRoyale::ChassisHit);
        if(Venue>=4) R.StartExit=FCircuitRoadPlanner::GridExit(Venue,FVector2D(R.Position()),FVector2D(Car->GetActorForwardVector()));
        R.PreferSide=Rand.FRand()>.5f?1.f:-1.f;
        MountStandardGun(R,I);
        R.PrimaryReady=R.FireReady=Rand.FRandRange(.6f,2);
        if(!I)R.PrimaryReady=R.FireReady=0;
        R.ThinkAt=I*.013f;
        Car->GetVehicleMovementComponent()->SetHandbrakeInput(true);
    }
    Field=GetWorld()->SpawnActor<ACircuitField>();
    if(!Field) {
        for(int32 J=1;J<Rigs.Num();++J) if(Rigs[J].Car.IsValid()) Rigs[J].Car->Destroy();
        Rigs.Reset();
        return false;
    }
    Field->SetClimate(Venue);
    for(auto* A:GroundActors) {
        if(auto* C=A->FindComponentByClass<UStaticMeshComponent>()){
            Field->Surfaces.Add(C);
            if(!Field->Ground || A->ActorHasTag(TEXT("PrimaryRoad"))) Field->Ground=C;
        }
    }
    for(const FVector& A:Slots) for(const FVector& B:Slots) SpawnSpan=FMath::Max(SpawnSpan,(float)FVector::Dist2D(A,B));
    TeamsAlive=Entrants/TeamSize();
    MembersAlive.Init(TeamSize(),TeamsAlive); TeamPlace.Init(0,TeamsAlive);
    PopulateCaches();
    if(SupplySite!=INDEX_NONE) StockRally();
    if(TeamsAlive==2) FinalPairAt=0;
    AliveCount=Rigs.Num(); Stage=ECircuitStage::PreparingGrid; UpdatePointerMode(); UpdateZone();
    Field->SetBoundary(Zone,false);
    if(WaitingForGrid && IsPlaytest()){
        const FString Dir=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Playtests/Network"));
        IFileManager::Get().MakeDirectory(*Dir,true);
        FFileHelper::SaveStringToFile(FString::FromInt(ListenPort),*FPaths::Combine(Dir,TEXT("listening.txt")));
    }
    SignalReady();
    return true;
}

void ACircuitRoyale::UpdateZone()
{
    const float Opening=OpeningRadius(), Scale=Opening/FCircuitZone::OpeningRadius;
    const bool Duel=DuelWarningAt>=0.f;
    const float SurgeAt=DuelWarningAt+DuelWarningSeconds;
    Zone.DuelIn=Duel?FMath::Max(0.f,SurgeAt-Clock):-1.f;
    StormScheduleTime=Duel?StormTime(Clock,SurgeAt):Clock;
    if(Duel && Zone.DuelIn==0.f && DuelActivatedAt<0.f) DuelActivatedAt=Clock;
    float T=StormScheduleTime, R=Opening;
    for(int32 I=0;I<UE_ARRAY_COUNT(Phases);++I)
    {
        auto P=Phases[I];
        P.EndRadius*=Scale;
        if(Venue>=6) P.Duration*=.72f;
        else if(Venue>=4) P.Duration*=1.30f;
        if(T<P.Duration)
        {
            Zone.Radius=FMath::Lerp(R,P.EndRadius,T/P.Duration);
            Zone.Closing=P.EndRadius<R;
            Zone.NextRadius=Zone.Closing ? P.EndRadius : Phases[I+1].EndRadius*Scale;
            Zone.Center=Destination*(1-Zone.Radius/Opening);
            Zone.Forecast=Destination*(1-Zone.NextRadius/Opening);
            const float Remaining=P.Duration-T;
            Zone.Seconds=Duel?FMath::Max(0.f,RaceTimeAtStormTime(StormScheduleTime+Remaining,SurgeAt)-Clock):Remaining;
            Zone.Damage=P.Damage; Zone.Phase=1+I/2;
            return;
        }
        T-=P.Duration; R=P.EndRadius;
    }
    Zone={Destination,Destination,0,0,0,40,5,true,Zone.DuelIn};
}

bool ACircuitRoyale::Outside(int32 Id) const
{
    return Rigs.IsValidIndex(Id) && (Zone.Radius<=0 || FVector2D::Distance(FVector2D(Rigs[Id].Position()),Zone.Center)>Zone.Radius);
}

bool ACircuitRoyale::ClearShot(int32 Id,int32 Other) const
{
    FHitResult H;
    const auto Start=Emitter(Rigs[Id]),End=AimPoint(Rigs[Other]);
    if(TeamSize()>1) for(int J=0;J<Rigs.Num();++J) {
        if(J!=Id && Rigs[J].Alive() && Allied(Id,J) && FMath::PointDistToSegmentSquared(AimPoint(Rigs[J]),Start,End)<10000.) return false;
    }
    return !GetWorld()->LineTraceSingleByObjectType(H,Start,End,
        FCollisionObjectQueryParams(ECC_WorldStatic),FCollisionQueryParams(SCENE_QUERY_STAT(CircuitCover),true));
}

int32 ACircuitRoyale::AimTarget(int32 Id,float Angle,float Range) const
{
    const auto& R=Rigs[Id];
    const FVector F=R.Car->GetActorForwardVector().GetSafeNormal2D();
    const float Cone=FMath::Cos(FMath::DegreesToRadians(Angle));
    int32 Best=INDEX_NONE; float Score=-1.e9f;
    for(int32 J=0;J<Rigs.Num();++J)
    {
        if(Allied(Id,J) || !Rigs[J].Alive()) continue;
        const FVector D=Rigs[J].Position()-R.Position();
        const float Dist=D.Size2D(), Facing=FVector::DotProduct(F,D.GetSafeNormal2D());
        const float S=Facing*2.2f-Dist/Range*.38f;
        if(Dist<Range && Facing>Cone && S>Score && ClearShot(Id,J)) { Score=S; Best=J; }
    }
    return Best;
}

void ACircuitRoyale::PlayCue(USoundBase* Cue,const FVector& Source,float Volume,float Pitch) const
{
    auto* PC=GetWorld()->GetFirstPlayerController();
    if(!Cue || !PC || !PC->PlayerCameraManager) return;
    for(const auto& Pair:RemoteSeats) if(auto* Guest=Pair.Value.Get()){
        if(Rigs.IsValidIndex(Pair.Key) && FVector::DistSquared(Rigs[Pair.Key].Position(),Source)<FMath::Square(10000.f))
            Guest->ClientPlaySoundAtLocation(Cue,Source,Volume,Pitch);
    }
    const float Dist=FVector::Distance(Source,PC->PlayerCameraManager->GetCameraLocation());
    const float Gain=Volume*FMath::Clamp(1.f-Dist/8000.f,0.f,1.f);
    if(Gain>.025f) UGameplayStatics::PlaySound2D(this,Cue,Gain,Pitch);
}

void ACircuitRoyale::PlayRackCue(int32 Id,float Pitch) const
{
    APlayerController* Driver=Id==0 ? GetWorld()->GetFirstPlayerController() : RemoteSeats.FindRef(Id).Get();
    if(Driver && LootSound) Driver->ClientPlaySound(LootSound,.50f,Pitch);
}

void ACircuitRoyale::Fire(int32 Id,int32 Aim,ECacheGear Gear,bool Loaded)
{
    auto& R=Rigs[Id];
    float& Ready=Loaded ? R.FireReady : R.PrimaryReady;
    if(!R.Alive() || Ready>Clock || TeamsAlive<=1) return;
    const bool Scatter=Loaded && Gear==ECacheGear::Scatter;
    if(!Loaded) ++R.StandardShots;
    const bool Bot=Id!=0 && !RemoteSeats.Contains(Id);
    Ready=Clock+(Scatter?.81f:Loaded?(Bot?.29f:.18f):(Bot?.99f:.55f));
    if(Loaded && !Scatter) ++R.GunShots;
    ++R.Shots; R.NoiseAt=Clock;R.NoisePoint=R.Position();
    auto* Mount=(Loaded ? (Scatter?R.ScatterMount:R.GunMount) : R.PrimaryMount).Get();
    const auto Start=Mount ? Mount->GetSocketLocation(TEXT("Muzzle")) : Emitter(R);
    const float Range=Scatter?3400.f:6900.f;
    const auto Center=Rigs.IsValidIndex(Aim) ? (AimPoint(Rigs[Aim])-Start).GetSafeNormal() : R.Car->GetActorForwardVector();
    TArray<FCircuitShotHit> Hits;
    bool Confirmed=false;
    for(int Pellet=0;Pellet<(Scatter?5:1) && TeamsAlive>1;++Pellet) {
        const auto Dir=Scatter ? Center.RotateAngleAxis((Pellet-2)*2.5f,FVector::UpVector) : Center;
        FHitResult Wall;
        const bool Blocked=GetWorld()->LineTraceSingleByObjectType(Wall,Start,Start+Dir*Range,FCollisionObjectQueryParams(ECC_WorldStatic),FCollisionQueryParams(SCENE_QUERY_STAT(PulseCover),true));
        float Nearest=Blocked?Wall.Distance:Range;
        int Hit=INDEX_NONE;
        for(int J=0;J<Rigs.Num();++J) {
            if(Id==J || !Rigs[J].Alive()) continue;
            const auto Offset=AimPoint(Rigs[J])-Start;
            const double Along=FVector::DotProduct(Offset,Dir), Side=(Offset-Dir*Along).SizeSquared();
            if(Along<0 || Side>10000) continue;
            const float Entry=FMath::Max(0.,Along-FMath::Sqrt(10000.-Side));
            if(Entry<Nearest){Nearest=Entry;Hit=J;}
        }
        const FVector End=Start+Dir*Nearest;
        const FVector Normal=Hit!=INDEX_NONE ? (End-AimPoint(Rigs[Hit])).GetSafeNormal(UE_SMALL_NUMBER,-Dir) : Wall.ImpactNormal;
        auto& Impact=Hits.AddDefaulted_GetRef();
        Impact.End=End;
        Impact.Normal=Hit!=INDEX_NONE || Blocked ? Normal : -Dir;
        if(Hit!=INDEX_NONE) Impact.Surface=ECircuitImpact::Metal;
        else if(Blocked) {
            Impact.Surface=Wall.GetActor() && Wall.GetActor()->ActorHasTag(TEXT("DistrictGround")) ? ECircuitImpact::Ground : ECircuitImpact::Scenery;
            if(const auto* Prop=Cast<UStaticMeshComponent>(Wall.GetComponent())) {
                const UStaticMesh* Mesh=Prop->GetStaticMesh();
                static const TSet<FName> Metal={TEXT("SM_Container"),TEXT("SM_Forklift"),TEXT("SM_Headframe"),TEXT("SM_Tank"),
                    TEXT("SM_Field_FreightBox"),TEXT("SM_Field_Drum"),TEXT("SM_Field_GasBottle"),TEXT("SM_Field_Genset")};
                if(Mesh && Metal.Contains(Mesh->GetFName())) Impact.Surface=ECircuitImpact::Metal;
            }
        }
        if(Hit!=INDEX_NONE && !Allied(Id,Hit)) {
            Confirmed=true;
            Hurt(Hit,Scatter?11.f:Loaded?10.f:14.f,Id,ECircuitDamageCause::Gun,-Dir);
        }
    }
    Field->Discharge(Start,Center,Scatter?ECircuitDischarge::Scatter:
        Loaded?ECircuitDischarge::Repeater:ECircuitDischarge::Standard,Hits,Venue,Mount,Scatter?ScatterModel.Get():Loaded?GunModel.Get():StandardModel.Get());
    if(CheckMouse && !Id && !Loaded && R.StandardShots==1) TestCapture(TEXT("muzzle"));
    if(Confirmed) {
        ++R.Hits;if(Loaded && !Scatter) ++R.GunHits;
        R.LastConfirm=Clock;
        if(!TookCombatShot && !Id && IsPlaytest()){TestCapture(TEXT("engagement"));TookCombatShot=true;}
    }
}

void ACircuitRoyale::Hurt(int32 Victim,float Damage,int32 Attacker,ECircuitDamageCause Cause,const FVector& Incoming)
{
    if(TeamsAlive<=1 || Allied(Victim,Attacker)) return;
    auto& R=Rigs[Victim];
    if(R.Hull<=0.f || (!R.Car.IsValid() && Cause!=ECircuitDamageCause::Wall)) return;
    if(Rigs.IsValidIndex(Attacker)) {
        if(FirstCombatAt<0) FirstCombatAt=Clock;
        LastCombatAt=Clock;
        if(TeamsAlive==2) FinalPairCombatAt=Clock;
    }
    const float Before=R.Hull;
    R.Hull=FMath::Max(0.f,R.Hull-Damage);
    if(Rigs.IsValidIndex(Attacker) && Attacker!=Victim) {
        Rigs[Attacker].DamageDealt+=Before-R.Hull;
        Rigs[Attacker].Strike.Add(Clock,Victim,Before-R.Hull,R.Hull<=0.f);
    }
    if(R.BodyDamage.IsValid()) R.BodyDamage->SetHull(R.Hull);
    if(Cause!=ECircuitDamageCause::Storm) R.DamageCue.Set(Clock,Cause,Incoming);
    if(R.Hull>0) return;
    R.BoostActive=R.BoostRequest=false;
    R.Place=AliveCount--;
    if(--MembersAlive[R.Team]==0) {
        TeamPlace[R.Team]=TeamsAlive--;
        if(TeamsAlive==2) FinalPairAt=Clock;
    }
    if(Mountain() && AliveCount==2 && TeamsAlive==2 && DuelWarningAt<0.f) {
        DuelWarningAt=Clock;
        Zone.DuelIn=DuelWarningSeconds;
    }
    R.LastPosition=R.Position();
    if(Attacker!=INDEX_NONE) ++Rigs[Attacker].Kills;
    const FString Source=Attacker!=INDEX_NONE?Rigs[Attacker].Name:(Cause==ECircuitDamageCause::Storm?TEXT("Storm"):TEXT("Crash"));
    R.EliminatedAt=Clock;
    R.EliminatedBy=Source;
    Feed.Add({Source+TEXT("  >  ")+R.Name,Clock+4.5f});
    Eliminations.Add({R.Name,Source,Clock,R.Place});
    DropLoadout(Victim);
    Field->Burst(AimPoint(R),true);
    // Falling below the level can destroy the pawn before the game mode ticks.
    // Its slot, team and loot still need to be settled exactly once.
    if(!R.Car.IsValid()) return;
    R.RetireChassis();
    R.Car->ForceNetUpdate();
    if(R.DriveAudio.IsValid()) R.DriveAudio->StopDriving();
    TInlineComponentArray<UAudioComponent*> Audio(R.Car.Get());
    for(auto* Component:Audio) Component->Stop();
    if(Victim==0) R.Car->DisableInput(GetWorld()->GetFirstPlayerController());
}

void FCircuitRig::RetireChassis()
{
    // Keep the pawn for results and spectator references. Neither its
    // skeletal physics bodies nor its wheel traces can occupy the drop site.
    if(!Car.IsValid()) return;
    auto* Move=Car->GetVehicleMovementComponent();
    Move->SetHandbrakeInput(true);
    Move->Deactivate();
    Move->SetComponentTickEnabled(false);
    auto* Chassis=Car->GetMesh();
    Chassis->SetSimulatePhysics(false);
    Chassis->SetCollisionResponseToAllChannels(ECR_Ignore);
    Chassis->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Car->SetActorEnableCollision(false);
    Car->SetActorHiddenInGame(true);
    Car->SetActorTickEnabled(false);
}

void ACircuitRoyale::Spectate(APlayerController* PC,bool Advance)
{
    if(auto* Camera=Cast<ACircuitMountainCamera>(PC->PlayerCameraManager);Camera && Camera->CurrentShot()==ACircuitMountainCamera::EShot::Wreck) {
        if(IsPlaytest() && Camera->ShotTime()>1.2f && !TookWreckShot) {TestCapture(TEXT("wreck"));TookWreckShot=true;}
        // The first press returns from the wreck to the buggy already being watched.
        if(Advance) {Camera->SkipShot();Advance=false;}
    }
    if(Rigs[0].Alive() || (!Advance && Rigs[Watched].Alive())) return;
    const bool WatchTeam=MembersAlive[Rigs[0].Team]>0;
    for(int32 I=1; I<=Rigs.Num();++I)
    {
        int32 J=(Watched+I)%Rigs.Num(); if(!Rigs[J].Alive() || (WatchTeam && !Allied(0,J))) continue;
        Watched=J; PC->SetViewTargetWithBlend(Rigs[J].Car.Get(),Mountain()?0.f:.35f); return;
    }
}

void ACircuitRoyale::EndRound()
{
    Stage=ECircuitStage::Results;
    for(auto& Rig:Rigs) Rig.BoostActive=Rig.BoostRequest=false;
    for(auto& Rig:Rigs) if(Rig.DriveAudio.IsValid()) Rig.DriveAudio->StopDriving();
    ShowAtlas=false;
    UpdatePointerMode();
    ClearMissiles();
    Winner=Rigs.IndexOfByPredicate([](const FCircuitRig& R){return R.Alive();});
    if(Winner!=INDEX_NONE)
    {
        TeamPlace[Rigs[Winner].Team]=1;
        for(auto& Rig:Rigs) if(Rig.Alive()) {Rig.Place=1;Rig.Car->GetVehicleMovementComponent()->SetThrottleInput(0);Rig.Car->GetVehicleMovementComponent()->SetHandbrakeInput(true);}
        auto* Move=Rigs[Winner].Car->GetVehicleMovementComponent();
        Move->SetThrottleInput(0); Move->SetBrakeInput(1); Move->SetHandbrakeInput(true);
        auto* PC=GetWorld()->GetFirstPlayerController();
        if(Winner!=0) PC->SetViewTargetWithBlend(Rigs[Winner].Car.Get(),Mountain()?0.f:.4f);
        if(Rigs[0].Car.IsValid()) Rigs[0].Car->DisableInput(PC);
        Watched=Winner;
        BankResult();
    }
}

int32 ACircuitRoyale::Guests() const
{
    int32 Count=0;
    for(const auto& Pair:RemoteSeats) if(Pair.Value.IsValid()) ++Count;
    return Count;
}

bool ACircuitRoyale::LeavingCostsResult() const
{
    if((Stage!=ECircuitStage::Racing && Stage!=ECircuitStage::Countdown) || Rigs.IsEmpty()) return false;
    return Guests()>0 || !TeamPlace.IsValidIndex(Rigs[0].Team) || TeamPlace[Rigs[0].Team]==0;
}

void ACircuitRoyale::BankResult()
{
    if(ResultBanked || Rigs.IsEmpty() || !TeamPlace.IsValidIndex(Rigs[0].Team)) return;
    const auto& R=Rigs[0];
    const auto* PC=GetWorld()->GetFirstPlayerController();
    auto* Session=GetGameInstance<UCircuitSession>();
    if(!Session || !PC || !PC->IsLocalController() || TeamPlace[R.Team]<=0) return;
    ResultBanked=true;
    FCircuitMatchResult Match;
    Match.Format=int32(Format);
    Match.Place=TeamPlace[R.Team];
    Match.Teams=TeamPlace.Num();
    Match.Kills=R.Kills;
    Match.Hits=R.Hits;
    Match.Crates=R.BoxesBroken;
    Match.Difficulty=int32(GetActiveBotDifficulty());
    Match.Damage=R.DamageDealt;
    Match.Metres=R.DistanceDriven*.01f;
    Match.Seconds=R.EliminatedAt>=0.f?R.EliminatedAt:Clock;
    Session->RecordFinish(Match);
}

void ACircuitRoyale::LeaveMatch()
{
    // An eliminated driver has a final place even while the others race on.
    BankResult();
    OpenDistrict(Venue,false);
}

void ACircuitRoyale::Tick(float Dt)
{
    Super::Tick(Dt);
    auto* PC=GetWorld()->GetFirstPlayerController(); if(!PC) return;
    if(CheckBriefing && CheckResultDestination()) return;
    auto CancelGrid=[this] {
        if(auto* Session=GetGameInstance<UCircuitSession>())
            Session->Message=TEXT("District unavailable. Choose a district to start again.");
        OpenDistrict(Venue,false);
    };
    if(Stage==ECircuitStage::Assembly) {
        AssemblyAge+=Dt;
        if(AssemblyAge>=10.f || PC->WasInputKeyJustPressed(EKeys::M)) {
            if(AssemblyAge>=10.f) CancelGrid();
            else OpenDistrict(Venue,false);
        } else Assemble(PC);
        return;
    }
    if(GetNetMode()==NM_ListenServer) AssignRemoteSeats();
    if(Stage==ECircuitStage::Selection)
    {
        if (MenuAge==0) {
            UpdatePointerMode();
            if (auto* Viewport=GetWorld()->GetGameViewport(); Viewport && !Viewport->bDisableWorldRendering) {
                Viewport->bDisableWorldRendering=true;
                SuppressedMenuWorld=true;
            }
            SignalReady();
        }
        auto* Driver=Cast<ACircuitOnlineDriver>(PC);
        if(Driver && Driver->JoinOpen()) return;
        if(Driver){
            auto* Session=GetGameInstance<UCircuitSession>();
            if(!Session->UsedStartupAddress && MenuAge>.35f){
                FString Address;
                if(FParse::Value(FCommandLine::Get(),TEXT("CircuitJoin="),Address)){
                    Session->UsedStartupAddress=true; Driver->Join(Address);return;
                }
                if(FParse::Param(FCommandLine::Get(),TEXT("CircuitHost"))){
                    Session->UsedStartupAddress=true; Driver->Host();return;
                }
            }
        }
        if(Driver && PC->WasInputKeyJustPressed(EKeys::H)){Driver->Host();return;}
        if(Driver && PC->WasInputKeyJustPressed(EKeys::J)){Driver->AskAddress();return;}
        MenuAge+=Dt;
        TickRoll();
        if(PC->WasInputKeyJustPressed(EKeys::R)) RollVenue();
        const FKey Keys[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six,EKeys::Seven,EKeys::Eight};
        for(int32 I=0;I<UE_ARRAY_COUNT(Keys);++I) if(PC->WasInputKeyJustPressed(Keys[I])) PickVenue(I);
        if(PC->WasInputKeyJustPressed(EKeys::Up) || PC->WasInputKeyJustPressed(EKeys::Left)) PickVenue((SelectedVenue+VenueCount()-1)%VenueCount());
        if(PC->WasInputKeyJustPressed(EKeys::Down) || PC->WasInputKeyJustPressed(EKeys::Right)) PickVenue((SelectedVenue+1)%VenueCount());
        if(PC->WasInputKeyJustPressed(EKeys::K) || PC->WasInputKeyJustPressed(EKeys::Enter))
            if(auto* Soundscape=GetWorld()->GetSubsystem<UCircuitSoundscape>()) Soundscape->Panel(true);
        if(PC->WasInputKeyJustPressed(EKeys::K)){ ACircuitPractice::Open(*this); return; }
        if(PC->WasInputKeyJustPressed(EKeys::C)) SetSelectedLivery((GetSelectedLivery()+1)%CircuitLivery::Count);
        if(PC->WasInputKeyJustPressed(EKeys::T)) Format=ECircuitFormat((int(Format)+1)%3);
        if(Format==ECircuitFormat::Solo && PC->WasInputKeyJustPressed(EKeys::F))
            SetBotDifficulty(ECircuitBotDifficulty((int(GetSelectedBotDifficulty())+1)%3));
        if(PC->WasInputKeyJustPressed(EKeys::P)) {FinishRoll();CycleWaypoint();}
        if(PC->WasInputKeyJustPressed(EKeys::X)) Waypoint=INDEX_NONE;
        if(CheckBriefing) { TestBriefingInput(); return; }
        if(IsPlaytest() && MenuAge>.65f && !TookDriveShot){TestCapture(TEXT("menu"));TookDriveShot=true;}
        if(PC->WasInputKeyJustPressed(EKeys::Enter) || (IsPlaytest() && MenuAge>1.5f)) {FinishRoll();OpenDistrict(SelectedVenue,true);}
        return;
    }
    if(Stage!=ECircuitStage::Results) {
        if(!IsValid(Field.Get()) || !Rigs.ContainsByPredicate([](const FCircuitRig& R){return R.Alive();})) {
            CancelGrid();return;
        }
        for(int32 Id=0;Id<Rigs.Num();++Id) {
            const auto& R=Rigs[Id];
            if(R.Hull<=0.f || R.Car.IsValid()) continue;
            if(Stage!=ECircuitStage::Racing) {CancelGrid();return;}
            Hurt(Id,R.Hull,INDEX_NONE,ECircuitDamageCause::Wall);
        }
        if(TeamsAlive<=1) {EndRound();return;}
    }
    if(Stage==ECircuitStage::PreparingGrid) {
        if(WaitingForGrid){
            if(PC->WasInputKeyJustPressed(EKeys::M)){OpenDistrict(Venue,false);return;}
            if(PC->WasInputKeyJustPressed(EKeys::Enter) || (IsPlaytest() && RemoteSeats.Num()+1>=TestHumans)) WaitingForGrid=false;
            else return;
        }
        if(PC->WasInputKeyJustPressed(EKeys::M)){OpenDistrict(Venue,false);return;}
        // Leave the deployment card up long enough to read the starting point.
        const double Now=FPlatformTime::Seconds();
        if(GridShownAt<0.) GridShownAt=Now;
        const bool Drawn=GridReadiness.Update(Rigs[0].Car.Get(),Field.Get());
        if(Drawn && Now-GridShownAt>=FCircuitDeployment::LockSeconds+1.15){
            Stage=ECircuitStage::Countdown;
            // The grid opens on a short look at the district. Reduced motion goes straight to the lights.
            if(CastChecked<ACircuitDriver>(PC)->ImpactScale()>0.f) Countdown+=ACircuitMountainCamera::IntroSeconds;
        } else if(GridReadiness.WaitSeconds>60.) CancelGrid();
        return;
    }
    if(PC->WasInputKeyJustPressed(EKeys::M)){CastChecked<ACircuitDriver>(PC)->AskLeave();return;}
    if(!CastChecked<ACircuitDriver>(PC)->MenuOpen() &&
       (PC->WasInputKeyJustPressed(EKeys::G) || PC->WasInputKeyJustPressed(EKeys::Gamepad_DPad_Down)))
        CallSquadRally(0,Waypoint);
    static const bool CheckSkip=FParse::Param(FCommandLine::Get(),TEXT("CircuitSkipCheck"));
    if(CheckSkip && IsPlaytest()) if(const auto* Camera=Cast<ACircuitMountainCamera>(PC->PlayerCameraManager)) {
        // Press the real skip key a second into each shot. The input is read on the next frame.
        using EShot=ACircuitMountainCamera::EShot;
        const FKey Key=Camera->CurrentShot()==EShot::Wreck?EKeys::E:EKeys::Enter;
        const bool Press=Camera->CurrentShot()!=EShot::None && Camera->ShotTime()>1.f;
        if(Press || TestKeys.Contains(Key)) SetTestKey(Key,Press);
        if(!Press && TestKeys.Contains(EKeys::E)) SetTestKey(EKeys::E,false);
    }
    if(Stage!=ECircuitStage::Results && PC->WasInputKeyJustPressed(EKeys::V)) ToggleChart();
    if(ShowAtlas && PC->WasInputKeyJustPressed(EKeys::P)) CycleWaypoint();
    if(ShowAtlas && PC->WasInputKeyJustPressed(EKeys::X)) Waypoint=INDEX_NONE;
    if(!ShowAtlas && PC->WasInputKeyJustPressed(EKeys::Z)) WideMinimap=!WideMinimap;
    if(Stage==ECircuitStage::Countdown)
    {
        Countdown-=Dt;
        auto* Camera=Cast<ACircuitMountainCamera>(PC->PlayerCameraManager);
        if(Camera && Camera->CurrentShot()==ACircuitMountainCamera::EShot::Intro) {
            if(GetNetMode()==NM_Standalone && Countdown>4.f && !CastChecked<ACircuitDriver>(PC)->MenuOpen() &&
               (PC->WasInputKeyJustPressed(EKeys::SpaceBar) || PC->WasInputKeyJustPressed(EKeys::Enter))) {
                Camera->SkipShot();
                Countdown=4.f;
            }
            if(IsPlaytest()) {
                if(IntroShots==0 && Camera->ShotTime()>1.6f) {TestCapture(TEXT("intro-district"));++IntroShots;}
                if(IntroShots==1 && Camera->ShotTime()>3.7f) {TestCapture(TEXT("intro-grid"));++IntroShots;}
            }
        }
        // The first clear view of the grid, once the deployment card has wiped away.
        if(IsPlaytest() && Countdown<3.2f && Countdown+Dt>=3.2f) TestCapture(TEXT("grid-reveal"));
        if(IsPlaytest() && Countdown<2 && !TookHorizonShot){TestCapture(TEXT("horizon")); TookHorizonShot=true;}
        for(auto& R:Rigs){ auto* M=R.Car->GetVehicleMovementComponent(); M->SetBrakeInput(1); M->SetHandbrakeInput(true); }
        if(Countdown<=0)
        {
            for(auto& R:Rigs){auto* M=R.Car->GetVehicleMovementComponent(); M->SetHandbrakeInput(false); M->SetBrakeInput(0);}
            Stage=ECircuitStage::Racing;
            if(IsPlaytest()){
                float Rate=1.f;
                if(FParse::Value(FCommandLine::Get(),TEXT("CircuitTestRate="),Rate))
                    UGameplayStatics::SetGlobalTimeDilation(this,FMath::Clamp(Rate,1.f,3.f));
            }
            LastFrameWall=FPlatformTime::Seconds();
        }
        return;
    }
    if(Stage==ECircuitStage::Results)
    {
        // The winner's shot plays before the report and its controls.
        if(auto* Camera=Cast<ACircuitMountainCamera>(PC->PlayerCameraManager);Camera && !Camera->FinaleFinished()) {
            if(IsPlaytest() && Camera->ShotTime()>1.7f && !TookFinaleShot && Camera->ShotPlaying()) {TestCapture(TEXT("finale"));TookFinaleShot=true;}
            if(Camera->ShotTime()>.6f && (PC->WasInputKeyJustPressed(EKeys::Enter) || PC->WasInputKeyJustPressed(EKeys::SpaceBar) ||
               PC->WasInputKeyJustPressed(EKeys::LeftMouseButton))) Camera->SkipShot();
            return;
        }
        if(ResultAge==0.f) UpdatePointerMode();
        ResultAge+=Dt;
        if(PC->WasInputKeyJustPressed(EKeys::Enter)) {OpenDistrict(Venue,true); return;}
        if(IsPlaytest() && ResultAge>.8f && !TookResultShot){TestCapture(TEXT("result")); TookResultShot=true;}
        if(IsPlaytest() && ResultAge>1.35f && !CheckedReplay && PendingCaptures.IsEmpty()){
            if(auto* HUD=Cast<ACircuitHUD>(PC->GetHUD())) HUD->CheckReplay(*this);
            CheckedReplay=true;
        }
        if(IsPlaytest() && ResultAge>2.8f && !WroteReport)
        {
            WriteReport();
            WroteReport=true;
            if(CheckBriefing && GetNetMode()==NM_Standalone && GetWorld()->WorldType!=EWorldType::PIE){
                const FName Action=Format==ECircuitFormat::FiveVsFive?TEXT("ResultReplay"):TEXT("ResultDistricts");
                if(TestClick(Action)){GetGameInstance<UCircuitSession>()->TestResultButton=Action;return;}
            }
            // The editor owns the PIE session and must end play before shutting down Slate.
            if(GetWorld()->WorldType!=EWorldType::PIE)
                FPlatformMisc::RequestExit(false);
        }
        return;
    }
    if(CheckArmory){TickArmoryCheck(Dt);return;}
    if(CheckCrashes){TickCrashCheck(Dt);return;}
    if(CheckScenery){TickSceneryCheck(Dt);return;}
    if(CheckHandling){TickHandlingCheck(Dt);return;}
    if(CheckBoost){TickBoostCheck(Dt);return;}
    if(CheckLoot){TickLootCheck(Dt);return;}
    if(CheckDriveAudio){TickDriveAudioCheck(Dt);return;}
    if(IsPlaytest())
    {
        const double Now=FPlatformTime::Seconds(), Ms=(Now-LastFrameWall)*1000;
        if(CheckSquad && TeamSize()>1) {
            const bool Request=SquadOrderCalls==0 || (Clock>2 && SquadOrderCancels==0) || (Clock>4 && SquadOrderCalls==1 && SquadOrderCancels>0);
            SetTestKey(EKeys::G,Request);
        }
#if !UE_BUILD_SHIPPING
        if(!RecordedProfileCapture && Clock>=18.f && FParse::Param(FCommandLine::Get(),TEXT("CircuitProfileCapture"))){
            RecordedProfileCapture=true;
            GEngine->Exec(GetWorld(),TEXT("MemReport -full"));
            GEngine->Exec(GetWorld(),TEXT("Trace.Stop"));
        }
#endif
        FrameMs.Add(Ms); if(AliveCount==Entrants) OpeningMs.Add(Ms);
        if(Clock>=NextThreadSample){
            NextThreadSample=Clock+.25f;
            if(GGameThreadTime) GameThreadMs.Add(FPlatformTime::ToMilliseconds(GGameThreadTime));
            if(GRenderThreadTime) RenderThreadMs.Add(FPlatformTime::ToMilliseconds(GRenderThreadTime));
            const uint32 GpuCycles=GDynamicRHI ? RHIGetGPUFrameCycles(0) : 0;
            if(GpuCycles) GpuFrameMs.Add(FPlatformTime::ToMilliseconds(GpuCycles));
        }
        LastFrameWall=Now;
        if(CheckBriefing) {
            // Wait for the atlas to draw and for each input to take effect. A screenshot
            // readback at accelerated game speed can skip a short timed keypress.
            SetTestKey(EKeys::V,Clock>8 && ((!TookAtlasShot && !ShowAtlas) || (TestWaypointEdited && ShowAtlas)));
            const bool ClearWaypoint=TookAtlasShot && !TestWaypointEdited && ShowAtlas && Waypoint!=INDEX_NONE;
            SetTestKey(EKeys::X,ClearWaypoint);
            const auto* HUD=PC->GetHUD();
            if(ShowAtlas && !TookAtlasShot && HUD && HUD->GetHitBoxWithName(TEXT("Landmark_2"))) {
                TestClicksOK=TestClick(TEXT("Landmark_2")) && Waypoint==2 && TestClicksOK;
                TestCapture(TEXT("atlas")); TookAtlasShot=true;
            }
            else if(ShowAtlas && TookAtlasShot && !TestWaypointEdited && Waypoint==INDEX_NONE && PendingCaptures.IsEmpty()) {
                TestClicksOK=TestClick(TEXT("Landmark_1")) && Waypoint==1 && TestClicksOK;
                TestWaypointEdited=true;
            }
        } else if(!TookAtlasShot && Clock>9.f){
            ShowAtlas=true;TestCapture(TEXT("atlas"));TookAtlasShot=true;
        }else if(TookAtlasShot)ShowAtlas=false;
        // Wait for the chart to close and for the previous readback to finish before each zoom input.
        const bool CanCheckZoom=Clock>12.f && TookAtlasShot && !ShowAtlas && PendingCaptures.IsEmpty();
        const bool NeedWide=!TookWideMapShot && !WideMinimap;
        const bool NeedLocal=TookWideMapShot && !TookLocalMapShot && WideMinimap;
        SetTestKey(EKeys::Z,CanCheckZoom && (NeedWide || NeedLocal));
        // The dial eases between scales. Photograph it only once it has arrived.
        const auto* DialHUD=Cast<ACircuitHUD>(PC->GetHUD());
        MapZoomRest=DialHUD && DialHUD->MinimapZoomSettled() && !NeedWide && !NeedLocal ? MapZoomRest+1 : 0;
        const bool ZoomRested=MapZoomRest>3;
        if(CanCheckZoom && ZoomRested && !TookWideMapShot && WideMinimap){
            TestCapture(TEXT("minimap-wide")); TookWideMapShot=true;
        }else if(CanCheckZoom && ZoomRested && TookWideMapShot && !TookLocalMapShot && !WideMinimap){
            TestCapture(TEXT("minimap-local")); TookLocalMapShot=true;
        }
        if(!TookDriveShot && Clock>2){ TestCapture(TEXT("drive")); TookDriveShot=true; }
        if(CheckMouse && !ShowAtlas && !CapturedContact && PendingCaptures.IsEmpty()) {
            const auto* HUD=Cast<ACircuitHUD>(PC->GetHUD());
            if(HUD && HUD->HasSpottedEnemy()) {TestCapture(TEXT("contact"));CapturedContact=true;}
        }
        if (!ShowAtlas && TurnCaptureSpeed==0 && PendingCaptures.IsEmpty() && Rigs.IsValidIndex(Watched) && Rigs[Watched].Alive())
        {
            auto* Car=Rigs[Watched].Car.Get();
            const float Kmh=Car->GetVelocity().Size2D()*.036f;
            const float YawRate=FMath::Abs(Car->GetMesh()->GetPhysicsAngularVelocityInDegrees().Z);
            if (Kmh>=30.f && YawRate>=30.f)
            {
                TurnCaptureSpeed=Kmh;
                TurnCaptureYawRate=YawRate;
                TestCapture(TEXT("turn"));
            }
        }
        if(!CapturedRally && Sites.IsValidIndex(SupplySite) && !ShowAtlas && PendingCaptures.IsEmpty() && Rigs.IsValidIndex(Watched)) {
            const auto& Driver=Rigs[Watched];
            const FVector Approach=Sites[SupplySite].Position-Driver.Position();
            if(Driver.Alive() && Approach.Size2D()<14500 && FVector::DotProduct(Driver.Car->GetActorForwardVector(),Approach.GetSafeNormal2D())>.5) {
                TestCapture(TEXT("rally"));
                CapturedRally=true;
            }
        }
        if(!TookSurgeShot && Zone.DuelIn>=0.f && !ShowAtlas && PendingCaptures.IsEmpty()) {
            TestCapture(TEXT("surge")); TookSurgeShot=true;
        }
        if(!TookRingShot && Zone.Closing && Clock>20){ TestCapture(TEXT("contracting")); TookRingShot=true; }
        if(PendingCaptures.IsEmpty() && !ShowAtlas && !TookOutsideMapShot && Outside(Watched)){
            TestCapture(TEXT("minimap-storm")); TookOutsideMapShot=true;
        }
        if(PendingCaptures.IsEmpty() && !ShowAtlas && !TookSpectatorMapShot && Watched!=0){
            TestCapture(TEXT("minimap-spectator")); TookSpectatorMapShot=true;
        }
    }
    Clock+=Dt; UpdateZone();
    if(IsPlaytest() && SupplySite!=INDEX_NONE) SampleMountainContest(Dt);
    for (auto& Rig:Rigs) if (Rig.Alive()) Rig.ApproachVelocity=Rig.Car->GetVelocity();
    SampleTires();
    TickArmory(Dt);
    LastActiveRadius=FMath::Min(Zone.Radius,LastActiveRadius);
    Feed.RemoveAll([this](const FCircuitFeed& F){return F.Until<Clock;});
    for(int32 I=0; I<Rigs.Num() && TeamsAlive>1; ++I)
    {
        auto& R=Rigs[I]; if(!R.Alive()) continue;
        const FVector Pos=R.Position();
        CheckPickups(I);
        R.DistanceDriven+=FVector::Dist2D(R.LastPosition,Pos); R.LastPosition=Pos;
        auto* Remote=RemoteSeats.Find(I);
        if(Remote && Remote->IsValid()) ApplyRemoteInput(I,*Remote->Get());
        else if(I || IsPlaytest()) Drive(I,Dt);
        if(!I) R.BoostRequest=!ShowAtlas && CastChecked<ACircuitDriver>(PC)->BoostHeld();
        UpdateBoost(R,Dt);
        if(!I && IsPlaytest() && !TookBoostShot && R.BoostActive && R.BoostRamp>.6f &&
            PendingCaptures.IsEmpty() && !ShowAtlas)
        {
            TestCapture(TEXT("boost"));
            TookBoostShot=true;
        }
        if(I==0)
        {
            Lock=AimTarget(0,20,6900);
            if(!IsPlaytest()) R.Target=Lock;
            if(!ShowAtlas) {
                const FKey Keys[]={EKeys::One,EKeys::Two,EKeys::Three};
                for(int K=0;K<R.SlotCount;++K) if(PC->WasInputKeyJustPressed(Keys[K])) R.Selected=K;
                if(PC->WasInputKeyJustPressed(EKeys::R)) R.NextItem();
                if(PC->WasInputKeyJustPressed(EKeys::X)) DiscardItem(0);
                PullTriggers(0,Lock,CastChecked<ACircuitDriver>(PC)->WeaponButtons(),TriggerNeedsRelease);
            }
        }
    }
    // Apply storm knockouts in survival-time order if multiple hulls fail in one frame.
    TArray<int32,TInlineAllocator<12>> Exposed;
    for(int32 I=0;I<Rigs.Num();++I) if(Rigs[I].Alive() && Outside(I)) Exposed.Add(I);
    Exposed.Sort([this](int32 A,int32 B){
        if(Rigs[A].Hull!=Rigs[B].Hull) return Rigs[A].Hull<Rigs[B].Hull;
        if(Rigs[A].Kills!=Rigs[B].Kills) return Rigs[A].Kills<Rigs[B].Kills;
        return GetTypeHash(HashCombineFast(uint32(Seed),A))<GetTypeHash(HashCombineFast(uint32(Seed),B));
    });
    for(int32 I:Exposed) Hurt(I,Zone.Damage*Dt,INDEX_NONE,ECircuitDamageCause::Storm);
    Spectate(PC,PC->WasInputKeyJustPressed(EKeys::E));
    if(Outside(0) && Rigs[0].Alive() && Clock-LastHazardSound>3)
    {
        PlayCue(AlertSound,Rigs[0].Position(),.45f,.75f); LastHazardSound=Clock;
    }
    if(Clock>=FieldAt) {
        Field->SetBoundary(Zone,Outside(Watched));
        FieldAt=Clock+1.f/30.f;
    }
    if(Clock>=ClimateAt) { Field->SetClimate(Venue); ClimateAt=Clock+1.f; }
    if(TeamsAlive<=1) EndRound();
}
