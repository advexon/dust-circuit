#pragma once
#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "CircuitRoadRoute.h"
#include "CircuitGridReadiness.h"
#include "CircuitReplay.h"
#include "CircuitHUD.generated.h"
class UInputMappingContext;

UCLASS()
class DUSTCIRCUIT_API ACircuitDriver : public APlayerController
{
    GENERATED_BODY()
public:
    ACircuitDriver();
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void SetupInputComponent() override;
    void TogglePauseMenu();
    void PauseDistricts();
    void ExitToDesktop();
    void CycleQuality();
    bool HandleOptionClick(FName Action);
    bool HandleSettingsNavigation(FKey Key);
    FName FocusedOption() const;
    FString OptionValue(FName Name) const;
    bool HighContrast() const { return Contrast; }
    float ImpactScale() const { return ShakeLevel*.5f; }
    bool UsingGamepad() const { return LastDeviceWasPad; }
    bool BoostHeld() const;
    void MarkInputDevice(const FInputKeyParams& Params);
    void RunMenuCheck();
    FString QualityLabel() const;
    bool DisplayChanged() const;
    bool DisplayAvailable() const;
    bool WindowSizeEditable() const;
    bool DisplayPreviewing() const { return DisplayDeadline>0; }
    int32 DisplaySecondsLeft() const;
    enum ETrigger : uint8 { Primary=1, Loot=2, Keyboard=4 };
    uint8 WeaponButtons() const;
private:
    void LoadPreferences();
    void AdjustOption(FName Name,int32 Direction);
    void RunPreferencesCheck();
    void RunControllerDriveCheck();
    void RunLookCheck();
    void RunLiveryCheck();
    void SetMasterVolume();
    void ReadDisplay();
    void AdjustDisplay(FName Name,int32 Direction);
    void PreviewDisplay();
    void FinishDisplay(bool Keep);
    void RecoverDisplay();
    void RunDisplayCheck();
    FIntPoint DisplaySize=FIntPoint::ZeroValue, MonitorSize=FIntPoint::ZeroValue;
    FIntPoint OriginalSize=FIntPoint::ZeroValue;
    EWindowMode::Type DisplayMode=EWindowMode::Windowed, OriginalMode=EWindowMode::Windowed;
    TArray<FIntPoint> WindowSizes;
    double DisplayDeadline=0;
    int32 VolumeLevel=10, MusicLevel=7, ShakeLevel=2, OptionCursor=0;
    bool Contrast=false, LastDeviceWasPad=false;
    UPROPERTY() TObjectPtr<UInputMappingContext> DrivingKeys;
};

UCLASS()
class DUSTCIRCUIT_API ACircuitHUD : public AHUD
{
    GENERATED_BODY()
public:
    ACircuitHUD();
    virtual void DrawHUD() override;
    FCircuitGridReadiness GuestGridReadiness;
    int32 SpottedSamples=0, CoveredSamples=0, OutsideViewSamples=0;
    int32 DamageHudEvents=0;
    uint8 DamageHudKinds=0;
    bool HandleReplayKey(FKey Key);
    int32 ReplayFrameCount() const { return Replay.Frames.Num(); }
    int32 FinalReplayMask() const { return Replay.Complete && !Replay.Frames.IsEmpty() ? int32(Replay.Frames.Last().Alive) : INDEX_NONE; }
    void CheckReplay(class ACircuitRoyale& Match);
    bool ReplayControlsVerified() const { return Replay.CheckedControls; }
    bool HasSpottedEnemy() const {return !EnemyContacts.IsEmpty();}
    virtual void NotifyHitBoxClick(FName Name) override;
private:
    friend class ACircuitPracticeHUD;
    void PanelButton(FName Id,const FString& Caption,const FString& Key,FVector2D P,FVector2D Size,float Scale,
                     bool Primary=false,bool Interactive=true);
    void DrawScrim(FVector2D P,FVector2D Size,float Scale,FLinearColor Start,FLinearColor End,bool Horizontal=false);
    float LastHudDamageAt=-10.f;
    void DrawDamageCue(const struct FCircuitRaceView& Race,float Scale);
    TWeakObjectPtr<AActor> ReticleDriver;
    int32 ReticleShots=0;
    double ShotPulseAt=-10.;
    void DrawWeaponSight(const struct FCircuitRaceView& Race,float Scale);
    void DrawRaceStatus(const struct FCircuitRaceView& Race,float Scale);
    void DrawStartLights(const struct FCircuitRaceView& Race,float Scale);
    FCircuitReplay Replay;
    bool HandleReplayClick(FName Name);
    void DrawReplay(const struct FCircuitRaceView& Race,FVector2D TopLeft,float Scale);
    void DrawInstruments(const struct FCircuitRaceView& Race,float Scale);
    void DrawResults(const struct FCircuitRaceView& Race,float Scale,bool Host);
    void DrawPausePanel(class ACircuitDriver& Driver,bool InMenu,float Scale);
    void DrawBriefing(const class ACircuitRoyale& Game, float Scale);
    float DrawLabel(const FString& Text, FVector2D Position, float Height, float Scale, FLinearColor Color,
                    FName Face=TEXT("Regular"), float Anchor=0, bool Shadow=false);
    void DrawLandmark(FVector2D Point, const FString& Name, int32 Index, bool Pinned, float Scale);
    void DrawFlag(FVector2D Point, float Scale, FLinearColor Color);
    UPROPERTY(Transient) TObjectPtr<class ACircuitShowroom> Showroom;
    int32 PreviousBriefingChoice=INDEX_NONE;
    double GridArtStarted=-1.;
    uint8 GridArtShot=0;
    UPROPERTY() TObjectPtr<class UFont> ChartFont;
    UPROPERTY() TArray<TObjectPtr<class UTexture2D>> GaragePlates;
    UPROPERTY() TObjectPtr<class UTexture2D> LoadoutAtlas;
    UPROPERTY() TArray<TObjectPtr<class UTexture2D>> VenueArt;
    FCircuitRoadPlanner RoadPlanner;
    TSet<int32> EnemyContacts;
    TWeakObjectPtr<AActor> ContactViewer;
    double NextSightCheck=0;
    void RefreshEnemyContacts(const struct FCircuitRaceView& Game);
    double DialYaw=0;
    int32 DialWatched=INDEX_NONE;
    void DrawDrivingDial(const struct FCircuitRaceView& Game, float Scale);
    void DrawDistrictChart(const struct FCircuitRaceView& Game, float HudScale);
    UPROPERTY() TArray<TObjectPtr<class UTexture2D>> Atlases;
};
