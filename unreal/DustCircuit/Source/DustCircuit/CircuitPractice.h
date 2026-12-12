#pragma once

#include "CoreMinimal.h"
#include "CircuitRoyale.h"
#include "CircuitHUD.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "CircuitPractice.generated.h"

// Keep the player's briefing choices across the two ordinary level travels.
UCLASS()
class UCircuitPracticeSession : public UGameInstanceSubsystem
{
    GENERATED_BODY()
public:
    int32 District=0, Pin=INDEX_NONE;
    ECircuitFormat Mode=ECircuitFormat::Solo;
    bool Restore=false, TestDispatched=false, ClickWorked=false, TestingEarlyExit=false;
    TSharedPtr<class FJsonObject> Check;
};

enum class EDrivingLesson : uint8 { Drive, Crates, Primary, Select, Launch, Finished };

UCLASS()
class ACircuitPractice : public ACircuitRoyale
{
    GENERATED_BODY()
public:
    ACircuitPractice();
    virtual void BeginPlay() override;
    virtual void Tick(float Dt) override;
    static void Open(ACircuitRoyale& Menu);
    static void ObserveBriefing(ACircuitHUD& HUD,const ACircuitRoyale& Menu);
    void ReturnToBriefing();
    void RestartCourse();
    EDrivingLesson Lesson=EDrivingLesson::Drive;
    bool CourseUnavailable=false;
    bool MarkLocation(FVector& Location,FString& Caption) const;
private:
    bool SetUpCourse(ACircuitDriver& PC);
    bool FindLane(const AWheeledVehiclePawn& Player,TArray<FVector>& Samples,FRotator& Heading) const;
    void UpdateLesson();
    void TestControls();
    bool TravelPending=false, SwitchedToMissiles=false, TestPressedReturn=false;
    bool TestChangedPack=false, TestSelectReturned=false;
    float FinishAge=0;
    int32 PreviousSelected=0;
};

UCLASS()
class ACircuitPracticeHUD : public ACircuitHUD
{
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
    virtual void NotifyHitBoxClick(FName Name) override;
};
