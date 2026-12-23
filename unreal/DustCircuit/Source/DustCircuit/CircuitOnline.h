#pragma once
#include "CircuitHUD.h"
#include "CircuitLan.h"
#include "CircuitRaceView.h"
#include "CircuitCareer.h"
#include "GameFramework/GameStateBase.h"
#include "Engine/GameInstance.h"
#include "CircuitOnline.generated.h"

USTRUCT()
struct FOnlineRig
{
    GENERATED_BODY()
    UPROPERTY() TObjectPtr<class AWheeledVehiclePawn> Car;
    UPROPERTY() FString Name;
    UPROPERTY() int32 Team=0;
    UPROPERTY() float Hull=100;
    // Whole percentage in the low byte. Two flag bits share the same update.
    UPROPERTY() uint16 Boost=100;
    static constexpr uint16 Active=0x100, LockedOut=0x200;
    UPROPERTY() float EliminatedAt=-1.f;
    UPROPERTY() FString EliminatedBy;
    UPROPERTY() int32 FinalMetres=0;
    UPROPERTY() int32 Kills=0;
    UPROPERTY() int32 Hits=0;
    UPROPERTY() int32 Shots=0;
    UPROPERTY() int32 Damage=0;
    UPROPERTY() FCircuitStrike Strike;
    UPROPERTY() int32 Place=0;
    UPROPERTY() int32 Selected=0;
    UPROPERTY() int32 Locked=-1;
    UPROPERTY() int32 Boxes=0;
    UPROPERTY() uint16 Slot0=0;
    UPROPERTY() uint16 Slot1=0;
    UPROPERTY() uint16 Slot2=0;
    UPROPERTY() FCircuitDamageCue DamageCue;
    UPROPERTY() float LastConfirm=-10;
    UPROPERTY() float LootUntil=0;
    UPROPERTY() FString LootMessage;
};

USTRUCT()
struct FOnlineBox
{
    GENERATED_BODY()
    UPROPERTY() FVector_NetQuantize Position;
    UPROPERTY() bool Available=true;
    UPROPERTY() bool Salvage=false;
};

UCLASS()
class ACircuitOnlineState : public AGameStateBase
{
    GENERATED_BODY()
public:
    ACircuitOnlineState();
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual void Tick(float Dt) override;
    UPROPERTY(Replicated) TArray<FOnlineRig> Drivers;
    UPROPERTY(Replicated) TArray<FOnlineBox> Boxes;
    UPROPERTY(Replicated) TArray<int32> Places;
    UPROPERTY(Replicated) TArray<FString> Events;
    UPROPERTY(Replicated) uint8 Stage=0;
    UPROPERTY(Replicated) uint8 Format=0;
    UPROPERTY(Replicated) uint8 BotDifficulty=uint8(ECircuitBotDifficulty::Medium);
    UPROPERTY(Replicated) uint8 Venue=0;
    UPROPERTY(Replicated) int32 SupplySite=INDEX_NONE;
    UPROPERTY(Replicated) int32 Remaining=0;
    UPROPERTY(Replicated) int32 Teams=0;
    UPROPERTY(Replicated) int32 Winner=-1;
    UPROPERTY(Replicated) int32 Humans=1;
    UPROPERTY(Replicated) bool Lobby=true;
    UPROPERTY(Replicated) float Clock=0;
    UPROPERTY(Replicated) float Countdown=4;
    UPROPERTY(Replicated) FVector2D Center;
    UPROPERTY(Replicated) FVector2D Forecast;
    UPROPERTY(Replicated) float Radius=90000;
    UPROPERTY(Replicated) float NextRadius=90000;
    UPROPERTY(Replicated) float Seconds=0;
    UPROPERTY(Replicated) float DuelIn=-1;
    UPROPERTY(Replicated) float StormDamage=0;
    UPROPERTY(Replicated) int32 Phase=1;
    UPROPERTY(Replicated) bool Closing=false;
    FCircuitRaceView View(int32 Seat,int32 Watched,int32 Waypoint,bool Chart,bool Wide,int32 SquadSite=INDEX_NONE);
    const class ACircuitField* GetField() const;
private:
    void RefreshDisplay();
    void RefreshField();
    float DisplayClock=-1.f;
    uint8 DisplayStage=255;
    TArray<FCircuitRig> DisplayRigs;
    TArray<FCircuitCache> DisplayBoxes;
    TArray<FCircuitFeed> DisplayFeed;
    TWeakObjectPtr<class ACircuitField> Field;
    float PublishAt=0;
};

struct FCircuitDriverRecord
{
    int32 Finishes=0, Wins=0, BestEliminations=0;
};

UCLASS()
class UCircuitSession : public UGameInstance
{
    GENERATED_BODY()
public:
    virtual void Init() override;
    virtual void Shutdown() override;
    FCircuitDriverRecord DriverRecords[3];
    void LoadDriverRecords();
    int32 GetLivery() const { return SelectedLivery; }
    void SetLivery(int32 Index);
    void RecordFinish(const FCircuitMatchResult& Match);
    FCircuitCareer Career;
    // The local driver's last starting points per district, newest first.
    static constexpr int32 StartMemory=3;
    const TArray<FVector2D>& RecentStarts(int32 Venue);
    void RememberStart(int32 Venue,FVector2D Spot,bool Save=true);
    // Shown on the race report. Reset when the next grid opens.
    FCircuitAward LastAward;
    FString Message;
    bool UsedStartupAddress=false;
    FString PendingEndpoint;
    int32 DiscoveredPort=0;
    FName TestResultButton=NAME_None;
private:
    int32 SelectedLivery=0;
    TMap<int32,TArray<FVector2D>> Starts;
    void LoadLivery();
    void NetworkFailure(UWorld*,UNetDriver*,ENetworkFailure::Type,const FString&);
    FDelegateHandle FailureHandle;
};

UCLASS()
class ACircuitOnlineDriver : public ACircuitDriver
{
    GENERATED_BODY()
public:
    void BankGuestResult(const ACircuitOnlineState& Match);
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void PlayerTick(float Dt) override;
    virtual bool InputKey(const FInputKeyParams& Params) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    UPROPERTY(Replicated) int32 Seat=INDEX_NONE;
    UPROPERTY(Replicated) int32 SquadSite=INDEX_NONE;
    int32 RequestedLivery=INDEX_NONE;
    UFUNCTION(Server,Reliable) void ServerChooseLivery(uint8 Index);
    UFUNCTION(Server,Reliable) void ServerCallSquad(int32 PinnedLandmark);
    uint8 DriveFlags=0, TriggerButtons=0, PadThrottle=0, PadBrake=0;
    int8 PadSteer=0;
    double LastInput=0;
    bool TriggerSpent=false;
    int32 Watched=INDEX_NONE, Waypoint=INDEX_NONE;
    bool Chart=false, Wide=false;
    bool JoinOpen() const {return JoinPanel.IsValid();}
    void Host();
    void AskAddress();
    void CloseAddress();
    void Join(const FString& Address);
    void Leave();
    UFUNCTION(Server,Unreliable) void ServerDrive(uint8 Flags,int8 Steering,uint8 Throttle,uint8 Brake);
    UFUNCTION(Server,Reliable) void ServerTriggers(uint8 Buttons);
    UFUNCTION(Server,Reliable) void ServerSlot(uint8 Action);
private:
    bool HandleControllerKey(const FInputKeyParams& Params);
    TMap<FKey,FKey> HeldPadKeys;
    int32 LastSentLivery=INDEX_NONE;
    bool RecordedGuestFinish=false;
    bool SawSurgeWarning=false, SawActiveSurge=false;
    float SendAt=0;
    uint8 LastSent=0, LastButtons=0;
    TSharedPtr<class SWidget> JoinPanel;
    TSharedPtr<class SVerticalBox> LanRows;
    FCircuitLan Lan;
    int32 DrawnRevision=INDEX_NONE;
    void UpdateLan();
    void JoinListing(const FCircuitLobbyListing& Listing);
    void GuestTick(float Dt, ACircuitOnlineState& Match);
    void TestGuest(ACircuitOnlineState& Match,float Dt,uint8& Flags,uint8& Buttons);
    int32 TestCameraStep=0, CameraChanges=0;
    double TestResultsSince=0;
    int32 TestTicks=0, PeakHumans=0;
    float TestDistance=0;
    bool SawGuestBoost=false;
    int32 LeastGuestBoost=100;
    FVector TestStart=FVector::ZeroVector;
    bool TestSquadPressed=false, TestSquadReleased=false, SawSquadOrder=false;
    bool TestWrote=false, CapturedGuest=false;
    bool HeardLocalEngine=false, HeardLocalTires=false;
    void SaveGuestPixels(int32 Width,int32 Height,const TArray<FColor>& Pixels);
};

