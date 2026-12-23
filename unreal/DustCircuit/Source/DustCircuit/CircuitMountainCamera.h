#pragma once
#include "Camera/PlayerCameraManager.h"
#include "CircuitMountainCamera.generated.h"

class UCameraComponent;
class UStaticMeshComponent;

UCLASS()
class ACircuitMountainCamera : public APlayerCameraManager
{
    GENERATED_BODY()
public:
    void Report(class FJsonObject& Output) const;
    double VerticalLook() const { return AppliedPitch; }
    // Short authored shots over the finished view. See CircuitCinematics.cpp.
    enum class EShot : uint8 { None, Intro, Wreck, Finale };
    static constexpr float IntroSeconds=5.4f, VistaShare=.52f;
    EShot CurrentShot() const { return Shot; }
    bool ShotPlaying() const { return Shot!=EShot::None; }
    float ShotTime() const { return ShotAge; }
    float ShotLeft() const { return FMath::Max(0.f,ShotLength(Shot)*(Still && Shot!=EShot::Intro?.6f:1.f)-ShotAge); }
    float CutShade() const;
    // Reduced motion keeps the titles and leaves the camera alone.
    bool Holding() const { return Still; }
    bool FinaleFinished() const { return FinaleShown; }
    void SkipShot() { EndShot(); }
    int32 ShotCount(EShot Kind) const { return ShotsPlayed[int32(Kind)]; }
protected:
    virtual void DoUpdateCamera(float DeltaTime) override;
    virtual void UpdateViewTargetInternal(FTViewTarget& Target,float DeltaTime) override;
private:
    static float ShotLength(EShot Kind);
    void BeginShot(EShot Kind,AActor* Subject);
    void EndShot();
    void SetPace(float Rate);
    void DirectShots(float Dt);
    void FrameShot(FMinimalViewInfo& View);
    // Turns the whole move until trees, walls and crates leave the subject in view.
    void ClearSightline(double Range,double Lift,TConstArrayView<double> Turns);
    // Every crate is spent once a match is won, so none may stand between the lens and the winner.
    void ClearCrates();
    TArray<TWeakObjectPtr<class UStaticMeshComponent>> ClearedCrates;
    float NextClear=0.f;
    double ShotTurn=0.;
    float NextSmoke=0.f;
    bool RevealedWreck=false;
    FTransform WreckPose;
    TWeakObjectPtr<class ACircuitField> Flames;
    EShot Shot=EShot::None;
    float ShotAge=0.f;
    double ShotYaw=0.;
    FVector ShotSpot=FVector::ZeroVector, ShotSite=FVector::ZeroVector;
    int32 ShotVenue=INDEX_NONE, ShotsPlayed[4]{};
    float ShotSeconds[4]{};
    TWeakObjectPtr<AActor> ShotSubject;
    bool Still=false, ShotCut=false, IntroShown=false, FinaleShown=false, WasAlive=false, OwnsPace=false;
    bool SurveyHeight(const FVector& Point,double& Height) const;
    void PlaceMountainCamera(FTViewTarget& Target,AActor* Car,float Dt);
    void ApplyMouseLook(FMinimalViewInfo& View,AActor* Car,bool Chase);
    double LookPitch=0., AppliedPitch=0.;
    uint64 LastInputFrame=MAX_uint64;
    bool WasChase=false, LookEnabled=false;
    bool MountainLevel=false, CheckedLevel=false, MeasureCamera=false;
    TWeakObjectPtr<UStaticMeshComponent> Terrain;
    TWeakObjectPtr<AActor> Followed;
    float BoostLens=0.f, SpeedLens=0.f;
    TWeakObjectPtr<UCameraComponent> Rear;
    TWeakObjectPtr<UCameraComponent> BonnetLens;
    double LastRise=0, MinClearance=DBL_MAX, MinBodyRange=DBL_MAX;
    int32 ChaseSamples=0, SpectatorSamples=0, HoodSamples=0, OccludedSamples=0, LowSamples=0;
};
