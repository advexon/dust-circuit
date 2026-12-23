#pragma once
#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "CircuitRoadRoute.h"
#include "CircuitGridReadiness.h"
#include "CircuitReplay.h"
#include "CircuitDeployment.h"
#include "CircuitHUD.generated.h"
class UInputMappingContext;

enum class ECircuitPrompt : uint8 { None, Leave, Quit };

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
    // Leaving an unfinished race and closing the game always ask first. The
    // prompt pauses a private match; an online grid keeps racing behind it.
    void AskLeave();
    // True while walking away would forfeit this race's result.
    bool LeavingForfeits() const;
    void ResolvePrompt(bool Accept);
    ECircuitPrompt PendingPrompt() const { return Prompt; }
    bool MenuOpen() const { return IsPaused() || LiveMenu || Prompt!=ECircuitPrompt::None; }
    bool LiveMenuOpen() const { return LiveMenu; }
    int32 OptionPage() const { return Page; }
    void ShowOptionPage(int32 Index);
    // Filled part of a numeric setting, or a negative number for a named choice.
    float OptionFraction(FName Name) const;
    float LookGain() const { return LookLevel*.1f; }
    bool InvertLook() const { return LookInverted; }
    float FieldOfViewOffset() const { return FovLevel*5.f; }
    bool UseMiles() const { return Miles; }
    bool ShowDamageNumbers() const { return DamageNumbers; }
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
    void RunLeaveCheck();
    void RunLiveMenuCheck();
    void OpenPrompt(ECircuitPrompt Kind);
    void ClosePrompt();
    void LeaveNow();
    void RefreshPointer();
    void SetBrightness();
    TArray<FName> FocusOrder() const;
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
    int32 VolumeLevel=10, MusicLevel=7, ShakeLevel=2, Page=0;
    int32 LookLevel=10, FovLevel=0, BrightnessLevel=5;
    bool LookInverted=false, Miles=false, DamageNumbers=true;
    FName Focus=TEXT("Resume");
    ECircuitPrompt Prompt=ECircuitPrompt::None;
    bool PromptPaused=false, LiveMenu=false;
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
    int32 BannersShown=0, StrikesShown=0;
    bool MinimapZoomSettled() const { return DialZoom<=0. || DialZoom>=1.; }
private:
    friend class ACircuitPracticeHUD;
    friend class FCircuitCanvasPainter;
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
    void DrawCinematic(const struct FCircuitRaceView& Race,const class ACircuitMountainCamera& Camera,float Scale);
    void DrawStartLights(const struct FCircuitRaceView& Race,float Scale);
    // Driven by changes in the race view so guests see exactly what the host sees.
    struct FBanner { FString Title, Detail; FLinearColor Tint; double Shown=-1.; };
    struct FCombatFeedback
    {
        TWeakObjectPtr<AActor> Driver;
        float StrikeAt=-10.f, KillAt=-10.f;
        double StrikeSeen=-10., KillSeen=-10.;
        int32 Kills=0, Remaining=0;
        bool HullLow=false, CapturedBanner=false, CapturedHull=false;
        TArray<double> Chain;
        TArray<FBanner> Banners;
    } Combat;
    void DrawCombatFeedback(const struct FCircuitRaceView& Race,float Scale);
    void DrawPrompt(class ACircuitDriver& Driver,float Scale);
    void DrawRace();
    void DrawCareerBadge(FVector2D P,float Width,float Scale);
    void DrawContracts(FVector2D P,float Width,float Scale);
    double ReportSeen=-1.;
    bool PlayedLevelUp=false;
    TWeakObjectPtr<AActor> GearCar;
    int32 ForwardGear=1;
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
    FCircuitDeployment::FView CoverView;
    double CoverSince=-1., CoverLeft=-1.;
    bool CoverShown=false, CoverDrawnNow=false;
    void DrawCover(float Scale);
    void DrawCoverExit(float Scale);
    // Eases every moving part of the garage menu towards the current choice.
    struct FMenuMotion
    {
        double Opened=-1., Last=0., VenueAt=-10.;
        int32 Venue=INDEX_NONE, Previous=INDEX_NONE;
        float Format=0.f, Bots=0.f, Deploy=0.f;
        float Cards[8]={};
    } MenuMotion;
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
    double DialYaw=0, DialZoom=0;
    int32 DialWatched=INDEX_NONE;
    void DrawDrivingDial(const struct FCircuitRaceView& Game, float Scale);
    void DrawDistrictChart(const struct FCircuitRaceView& Game, float HudScale);
    // Detailed charts for the minimap, and simplified ones for whole-district views.
    UPROPERTY() TArray<TObjectPtr<class UTexture2D>> Atlases;
    UPROPERTY() TArray<TObjectPtr<class UTexture2D>> Overviews;
};
