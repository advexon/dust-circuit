#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "GameFramework/GameModeBase.h"
#include "CircuitRoadRoute.h"
#include "CircuitGridReadiness.h"
#include "CircuitDamageCue.h"
#include "CircuitRoyale.generated.h"

class AWheeledVehiclePawn;
class ACircuitField;
class USoundBase;
class UStaticMeshComponent;
class UStaticMesh;
enum class ECacheGear : uint8 { Repeater, MissilePod, Scatter, Repair };
enum class ECircuitFormat : uint8 { Solo, Duos, FiveVsFive };
enum class ECircuitBotDifficulty : uint8 { Easy, Medium, Hard };
struct FCircuitItem
{
    ECacheGear Gear = ECacheGear::Repeater;
    int32 Charges = 0;
};

struct FCircuitCache
{
    FVector Position = FVector::ZeroVector;
    TWeakObjectPtr<UStaticMeshComponent> Model;
    ECacheGear Gear = ECacheGear::Repeater;
    int32 Rounds = 0;
    float ReadyAt = 0;
    bool IsSalvage = false, Available = true, AtDepot = false, AtRally = false;
};

struct FCircuitMissile
{
    FVector Position, Direction;
    TWeakObjectPtr<UStaticMeshComponent> Model;
    int32 Owner, Target;
    float Life, TrailAt = 0;
};

struct FCircuitRig
{
    TWeakObjectPtr<AWheeledVehiclePawn> Car;
    FString Name;
    float PrimaryReady = 0;
    FCircuitRoadPlanner RoutePlanner;
    int32 RoutedDecisions = 0, DepotBoxes = 0;
    FVector2D StartExit = FVector2D::ZeroVector;
    FVector StartingSpot = FVector::ZeroVector, LastSeenPoint = FVector::ZeroVector, NoisePoint = FVector::ZeroVector;
    FVector SearchPoint = FVector::ZeroVector;
    float LastSeenAt = -100, NoiseAt = -100, HeardAt = -100;
    int32 SeenTargets = 0, CoverRejections = 0, MemoryDecisions = 0, HeardDecisions = 0;
    int32 BotDecisions = 0, BotFirstShots = 0;
    float BotDecisionSeconds = 0, BotFirstShotSeconds = 0, BotMinFirstShotSeconds = MAX_flt;
    bool MeasuredShotForLock = false;
    bool ReachedRally = false;
    int32 RallyBoxesBroken = 0;
    int32 StandardShots = 0;
    float Hull = 100, FireReady = 0, ThinkAt = 0, ReversingUntil = 0, CheckAt = 0, AimSince = 0;
    FCircuitDamageCue DamageCue;
    FCircuitStrike Strike;
    float DamageDealt=0.f;
    float EscapeUntil=0;
    FVector EscapeDirection=FVector::ZeroVector;
    int32 RecoveryAttempts=0, TrafficYields=0;
    int32 PursuedCache=INDEX_NONE, AvoidedCache=INDEX_NONE, CacheDetours=0;
    float CacheProgressAt=0.f, CacheDistance=0.f, AvoidCacheUntil=0.f;
    float EliminatedAt=-1.f;
    FString EliminatedBy;
    float RecoverySteer = 1, PreferSide = 1, LastConfirm = -10, DistanceDriven = 0;
    float DetourSide = 0, DetourUntil = 0;
    int32 ObstacleDetours = 0, ObstacleBrakes = 0;
    FVector LastCheck = FVector::ZeroVector, LastPosition = FVector::ZeroVector;
    FVector ApproachVelocity = FVector::ZeroVector;
    // Each planted instance is a separate obstacle even when the entire
    // district shares one actor for this species.
    using FContactKey=TPair<TWeakObjectPtr<AActor>,int32>;
    TMap<FContactKey,float> RecentContacts;
    int32 TreeContacts=0, TreeBreaks=0, RockContacts=0;
    TWeakObjectPtr<class UCircuitBodyDamage> BodyDamage;
    TWeakObjectPtr<class UCircuitDriveAudio> DriveAudio;
    int32 Target = INDEX_NONE, Sighted = INDEX_NONE, Kills = 0, Shots = 0, Hits = 0, Place = 0;
    TWeakObjectPtr<UStaticMeshComponent> PrimaryMount, GunMount, ScatterMount, PodMount, RackMount;
    static constexpr int SlotCount = 3;
    FCircuitItem Slots[SlotCount];
    int32 Selected = 0, Team = 0, BoxesBroken = 0, PeakSlots = 0, ItemsUsed[4]{}, Granted[4]{}, Discarded[4]{}, Dropped[4]{};
    int32 Occupied() const;
    int32 Ammo(ECacheGear Kind) const;
    int32 FirstEmpty() const;
    void NextItem(int Direction=1);
    int32 GunPickups = 0, PodPickups = 0, Salvaged = 0;
    int32 FullRackBreaks = 0, SalvageBreaks = 0;
    void RetireChassis();
    int32 GunShots = 0, GunHits = 0, MissilesLaunched = 0, MissileHits = 0;
    int32 GunReceived = 0, MissilesReceived = 0, GunLeftAtKO = 0, MissilesLeftAtKO = 0;
    float MissileReady = 0, LootFlashUntil = 0;
    TArray<float> AppliedGrip;
    float LastContactTime = -1, AirDescent = 0, ContactGrip = 1;
    float RearSlide = 0, LooseDrag = 0;
    bool BoostRequest=false, BoostActive=false, BoostLocked=false;
    float BoostCharge=100.f, BoostRamp=0.f, BoostReadyAt=0.f;
    int32 BoostStarts=0;
    float BoostSeconds=0.f, BoostSpent=0.f, BoostFromRoad=0.f, BoostFromDrift=0.f, BoostFromLoot=0.f;
    float AddBoost(float Points);
    FString LootMessage;
    bool Alive() const { return Hull > 0 && Car.IsValid(); }
    FVector Position() const;
};

struct FCircuitZone
{
    FVector2D Center = FVector2D::ZeroVector, Forecast = FVector2D::ZeroVector;
    static constexpr float OpeningRadius = 90000.f;
    float Radius = OpeningRadius, NextRadius = OpeningRadius, Seconds = 0, Damage = 0;
    int32 Phase = 1;
    bool Closing = false;
    float DuelIn = -1; // Negative for ordinary play, countdown for the final two, zero during the surge.
};

struct FCircuitFeed { FString Text; float Until; };
struct FCircuitElimination { FString Victim, Source; float Time; int32 Place; };
enum class ECircuitStage : uint8 { Assembly, Selection, PreparingGrid, Countdown, Racing, Results };

UCLASS()
class DUSTCIRCUIT_API ACircuitRoyale : public AGameModeBase
{
    GENERATED_BODY()
public:
    ACircuitRoyale();
    virtual void BeginPlay() override;
    virtual void Tick(float Dt) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    TArray<FCircuitRig> Rigs;
    TArray<FCircuitFeed> Feed;
    TArray<FCircuitCache> Caches;
    FCircuitZone Zone;
    static constexpr int Entrants = 10;
    ECircuitFormat Format = ECircuitFormat::Solo;
    static const TCHAR* FormatName(ECircuitFormat Mode);
    static const TCHAR* BotDifficultyName(ECircuitBotDifficulty Difficulty);
    ECircuitBotDifficulty GetSelectedBotDifficulty() const { return SelectedBotDifficulty; }
    ECircuitBotDifficulty GetActiveBotDifficulty() const {
        return Format==ECircuitFormat::Solo ? SelectedBotDifficulty : ECircuitBotDifficulty::Medium;
    }
    int32 GetSelectedLivery() const;
    void SetSelectedLivery(int32 Index);
    int32 GridLivery(int32 Seat) const;
    void RemoteLivery(class ACircuitOnlineDriver& Guest,uint8 Index);
    void SetBotDifficulty(ECircuitBotDifficulty Difficulty);
    static const TCHAR* ItemName(ECacheGear Kind);
    static FString TeamName(int32 Team);
    int32 TeamSize() const;
    bool Allied(int32 A,int32 B) const;
    int32 TeamsAlive = 0;
    TArray<int32> MembersAlive, TeamPlace;
    ECircuitStage Stage = ECircuitStage::Assembly;
    float Clock = 0, Countdown = 4, LastHazardSound = -8;
    int32 AliveCount = 0, Winner = INDEX_NONE, Watched = 0, Lock = INDEX_NONE;
    FVector2D Destination;
    struct FSite { FString Name; FVector Position; };
    TArray<FSite> Sites;
    int32 Venue = 0, SelectedVenue = 0, Waypoint = INDEX_NONE;
    static const TArray<FSite>& PreviewSites(int32 Index);
    void SelectVenue(int32 Index);
    void CycleWaypoint();
    static FString NearestLandmark(int32 Venue,FVector2D Spot);
    // Spins through the districts and settles on a different one.
    void RollVenue();
    // Jumps straight to the district a running draw will land on.
    void FinishRoll();
    // Any choice the driver makes replaces a running draw.
    void PickVenue(int32 Index) { RollStarted=-1.; SelectVenue(Index); }
    void PickWaypoint(int32 Index) { RollStarted=-1.; Waypoint=Waypoint==Index ? INDEX_NONE : Index; }
    bool Rolling() const { return RollStarted>=0.; }
    int32 SquadOrderFor(int32 Driver) const;
    void CallSquadRally(int32 Driver,int32 PinnedLandmark);
    void ToggleChart();
    void UpdatePointerMode();
    bool ShowAtlas = false;
    bool WideMinimap = false;
    int32 MapZoomRest = 0;
    bool TriggerNeedsRelease = false;
    static int32 VenueCount();
    static float ChartWidth(int32 I);
    float OpeningRadius() const;
    static const TCHAR* VenueName(int32 Index);
    static const TCHAR* VenueDescription(int32 Index);
    int32 SupplySite = INDEX_NONE;
    bool Mountain() const { return Venue==4 || Venue==5; }
    int32 PropCount = 0, DepotCount = 0;
    float SpawnSpan = 0;
    void OpenDistrict(int32 Index,bool Race,bool Host=false);
    int32 HostPort() const {return ListenPort;}
    // Pays the local driver as soon as their placement is final, exactly once.
    void BankResult();
    void LeaveMatch();
    bool LeavingCostsResult() const;
    int32 Guests() const;
    bool WaitingForGrid=false;
    FString LobbyEndpoint;
    int32 FreeSeat() const;
    void AssignRemoteSeats();
    void ApplyRemoteInput(int32 Id,class ACircuitOnlineDriver& Driver);
    void RemoteSquad(class ACircuitOnlineDriver& Driver,int32 Site);
    void RemoteSlot(class ACircuitOnlineDriver& Driver,uint8 Action);
    void RemoteTriggers(class ACircuitOnlineDriver& Driver);
    virtual void PreLogin(const FString& Options,const FString& Address,const FUniqueNetIdRepl& UniqueId,FString& ErrorMessage) override;
    virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;
    virtual void Logout(AController* Leaving) override;
    bool Outside(int32 Id) const;
    void TestCapture(const TCHAR* Label,const TCHAR* Folder=nullptr);
    bool TestClick(FName Name);
    bool IsPlaytest() const { return !RunName.IsEmpty(); }

private:
    friend class ACircuitPractice;
    ECircuitBotDifficulty SelectedBotDifficulty = ECircuitBotDifficulty::Medium;
    UFUNCTION() void ChassisHit(UPrimitiveComponent* Chassis,AActor* Other,UPrimitiveComponent* OtherPart,
        FVector Impulse,const FHitResult& Contact);
    struct FCrashRecord { int32 A,B; float Speed,LossA,LossB; bool Marked; };
    TArray<FCrashRecord> CrashRecords;
    int32 WallHits=0, RamHits=0;
    bool CheckCrashes=false;
    bool CheckScenery=false;
    FVector SceneryFace=FVector::ZeroVector, SceneryHeading=FVector::ZeroVector;
    float ClosestApproach=0.f;
    void TickSceneryCheck(float Dt);
    bool CapturedContact=false;
    bool CheckMouse=false, EmptyLootSilent=false, PrimaryKeptLoot=false, WheelForward=false, WheelBack=false;
    int32 MouseStep=0, MouseOrigin=0, MouseNext=0, MouseRounds=0, MouseAmmo=0;
    bool TestMouseLoadout(FCircuitRig& Rig);
    void TickCrashCheck(float Dt);
    void TickHandlingCheck(float Dt);
    void TickDriveAudioCheck(float Dt);
    bool CheckDriveAudio=false;
    float NextDriveAudioSample=0.f;
    double DriveAudioStart=0, DriveAudioFinished=0;
    FVector DriveAudioHeading=FVector::ForwardVector;
    FString DriveAudioSamples;
    bool CheckHandling=false;
    int32 HandlingCase=0;
    float HandlingAge=0, CoastEntry=0, PeakSideslip=0, PeakRearSlide=0, LastRearSlide=0;
    float MinFrontGrip=1, MinRearGrip=1;
    double DragSum=0;
    TArray<TSharedPtr<class FJsonValue>> HandlingTrials;
    int32 CrashTrial=-1, TrialStartRecord=0;
    float TrialAge=0, FirstContactAt=-1;
    TWeakObjectPtr<AActor> TrialWall,TrialCamera;
    TArray<TSharedPtr<class FJsonValue>> TrialResults;
    int32 ListenPort = 0;
    TMap<int32,TWeakObjectPtr<class ACircuitOnlineDriver>> RemoteSeats;
    UPROPERTY() TObjectPtr<ACircuitField> Field;
    UPROPERTY() TObjectPtr<USoundBase> AlertSound;
    UPROPERTY() TObjectPtr<USoundBase> LootSound;
    UPROPERTY() TObjectPtr<UStaticMesh> RackModel;
    UPROPERTY() TObjectPtr<UStaticMesh> StandardModel;
    UPROPERTY() TArray<TObjectPtr<UStaticMesh>> GridPlates;
    UPROPERTY() TObjectPtr<UStaticMesh> GunModel;
    UPROPERTY() TObjectPtr<UStaticMesh> ScatterModel;
    UPROPERTY() TObjectPtr<UStaticMesh> PodModel;
    UPROPERTY() TObjectPtr<UStaticMesh> RocketModel;
    UPROPERTY() TObjectPtr<UStaticMesh> CrateModel;
    void SampleTires();
    void UpdateBoost(FCircuitRig& Rig,float Dt);
    void TickBoostCheck(float Dt);
    void TickLootCheck(float Dt);
    bool CheckLoot=false;
    bool CheckBoost=false, TookBoostShot=false;
    float LastTireSample = -1, NextWakeAt = 0;
    int32 TireSamples = 0, RoadContacts = 0, LooseContacts = 0, HardLandings = 0;
    float LowestGrip = 1.f, HighestGrip = 0;
    bool TookSurfaceShot = false;
    TArray<FCircuitMissile> Missiles;
    int32 WreckDrops = 0, CachesReopened = 0, MissileCoverImpacts = 0;
    bool TookLoadoutShot = false, TookMissileShot = false;
    bool TookWideMapShot = false, TookLocalMapShot = false, TookSurgeShot = false;
    bool TookOutsideMapShot = false, TookSpectatorMapShot = false;
    FRandomStream Rand;
    int32 Seed = 0;
    float FieldAt = -1, ClimateAt = -1, ResultAge = 0;
    bool ResultBanked=false, TookFinaleShot=false, TookWreckShot=false;
    int32 IntroShots=0;
    FString RunName;
    TArray<double> FrameMs, OpeningMs;
    TArray<double> GameThreadMs, RenderThreadMs, GpuFrameMs;
    float NextThreadSample=0;
#if !UE_BUILD_SHIPPING
    bool RecordedProfileCapture=false;
#endif
    TArray<FCircuitElimination> Eliminations;
    double LastFrameWall = 0;
    float TurnCaptureSpeed=0.f, TurnCaptureYawRate=0.f;
    bool CheckedReplay=false;
    bool WroteReport = false, TookHorizonShot = false, TookDriveShot = false, TookRingShot = false, TookResultShot = false;
    bool TookCombatShot = false, TookAtlasShot = false;
    TSet<FKey> TestKeys;
    int32 TestInputEdges = 0;
    bool CheckArmory=false, ArmoryPicked=false, ArmorySelected=false, ArmoryEmptied=false, ArmoryFinalStroke=false, ArmoryRecovered=false;
    int32 ArmoryStep=0;
    float NextArmoryStep=0;
    void TickArmoryCheck(float Dt);
    bool CheckSquad=false;
    bool CheckBriefing=false, TestClicksOK=true, TestWaypointEdited=false;
    int32 TestFormat=0, TestHumans=2;
    int32 BriefingTestStep=0, TestVenue=0, InitialWaypoint=INDEX_NONE;
    bool CheckResultDestination();
    void TestBriefingInput();
    void TestBotMenuInput();
    void SetTestKey(const FKey& Key, bool Down);
    float LastActiveRadius = FCircuitZone::OpeningRadius;
    float MenuAge = 0, AssemblyAge = 0;
    FCircuitGridReadiness GridReadiness;
    bool SuppressedMenuWorld = false;
    bool Assemble(APlayerController* PC);
    void UpdateZone();
    bool AuthoredStart() const;
    double RecentStartGap(FVector2D Spot,int32 Memory) const;
    void ChooseDestination();
    bool ClearLaunch(FVector2D XY,FVector2D Toward,FVector& Spot) const;
    bool BuildOpenGrid(TArray<FVector>& Slots,TArray<float>& Heading);
    void WriteStartCheck();
    double GridShownAt=-1.;
    int32 MovedDepots=0, RolledFrom=INDEX_NONE;
    double RollStarted=-1.;
    int32 RollSteps=0, RollDone=0;
    void TickRoll();
    bool BuildMountainGrid(TArray<FVector>& Slots,TArray<float>& Heading);
    void StockRally();
    void SampleMountainContest(float Dt);
    int32 PerceiveRival(int32 Id,FVector Pos,FVector Fwd);
    UPROPERTY() TObjectPtr<UStaticMeshComponent> MountainSurface;
    struct FSquadOrder { int32 Site=INDEX_NONE; int32 Caller=INDEX_NONE; float Expires=0; float Changed=-1; };
    TMap<int32,FSquadOrder> SquadOrders;
    int32 SquadOrderCalls=0, SquadOrderCancels=0, WingmanRouteDecisions=0;
    int32 RallyCrates = 0;
    float DuelWarningAt = -1, DuelActivatedAt = -1, StormScheduleTime = 0;
    float RallyContestedSeconds = 0, FirstCombatAt = -1, LastCombatAt = -1, FinalPairAt = -1, FinalPairCombatAt = -1;
    void Drive(int32 Id, float Dt);
    bool BareRoad(FVector2D XY, FVector& Surface) const;
    bool CacheClear(const FVector& Ground) const;
    bool ClearShot(int32 Id, int32 Other) const;
    int32 AimTarget(int32 Id, float Angle, float Range) const;
    void Fire(int32 Id, int32 Aim, ECacheGear Gear, bool Loaded);
    void UseItem(int32 Id,int32 Aim);
    void PullTriggers(int32 Id,int32 Aim,uint8 Buttons,bool& Spent);
    void DiscardItem(int32 Id);
    int32 TacticalSlot(int32 Id,int32 Aim) const;
    void MountStandardGun(FCircuitRig& Rig,int32 GridSeat=0);
    void SyncLootMounts(FCircuitRig& Rig);
    void PopulateCaches();
    void PlaceCache(FVector Spot,ECacheGear Gear,int32 Rounds,bool IsSalvage);
    void CheckPickups(int32 Id);
    int32 DesiredCache(int32 Id) const;
    void DropLoadout(int32 Id);
    void LaunchMissile(int32 Id,int32 Aim);
    void TickArmory(float Dt);
    void ClearMissiles();
    void Hurt(int32 Victim,float Damage,int32 Attacker,ECircuitDamageCause Cause,const FVector& Incoming=FVector::ZeroVector);
    void Spectate(APlayerController* PC, bool Advance);
    void EndRound();
    void PlayRackCue(int32 Id, float Pitch=1.f) const;
    void PlayCue(USoundBase* Cue, const FVector& Source, float Volume, float Pitch = 1) const;
    bool CapturedRally=false;
    TArray<FString> PendingCaptures;
    void SaveTestPixels(int32 Width,int32 Height,const TArray<FColor>& Pixels);
    void WriteReport() const;
};
