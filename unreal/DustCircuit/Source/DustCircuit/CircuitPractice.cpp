#include "CircuitPractice.h"
#include "CircuitField.h"
#include "CircuitDriveAudio.h"
#include "CircuitBodyDamage.h"
#include "CircuitLivery.h"
#include "CircuitOnline.h"
#include "WheeledVehiclePawn.h"
#include "ChaosVehicleMovementComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"

namespace
{
const FName SchoolMap(TEXT("/Game/DustCircuit/Districts/Royale/CinderBasin"));

bool CheckingCourse()
{
    return FParse::Param(FCommandLine::Get(),TEXT("CircuitPracticeCheck"));
}

FString CheckDirectory()
{
    const FString Directory=FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Playtests/Practice")));
    IFileManager::Get().MakeDirectory(*Directory,true);
    return Directory;
}

void EnterSchool(UWorld* World)
{
    FCircuitDeployment::Begin(FCircuitDeployment::EKind::School,0);
    UGameplayStatics::OpenLevel(World,SchoolMap,true,TEXT("game=/Script/DustCircuit.CircuitPractice"));
}
}

ACircuitPractice::ACircuitPractice()
{
    HUDClass=ACircuitPracticeHUD::StaticClass();
}

void ACircuitPractice::Open(ACircuitRoyale& Menu)
{
    if(Menu.GetNetMode()!=NM_Standalone || Menu.Stage!=ECircuitStage::Selection) return;
    auto* Session=Menu.GetGameInstance()->GetSubsystem<UCircuitPracticeSession>();
    Menu.FinishRoll();
    Session->District=Menu.SelectedVenue;
    Session->Mode=Menu.Format;
    Session->Pin=Menu.Waypoint;
    EnterSchool(Menu.GetWorld());
}

void ACircuitPractice::ObserveBriefing(ACircuitHUD& HUD,const ACircuitRoyale& Menu)
{
    auto* Session=HUD.GetGameInstance()->GetSubsystem<UCircuitPracticeSession>();
    if(Session->Restore) {
        auto* Race=HUD.GetWorld()->GetAuthGameMode<ACircuitRoyale>();
        Race->SelectVenue(Session->District);
        Race->Format=Session->Mode;
        Race->Waypoint=Session->Pin;
        Session->Restore=false;
        if(Session->Check.IsValid()) {
            auto& Data=Session->Check;
            const bool Restored=Race->Stage==ECircuitStage::Selection && Race->SelectedVenue==Session->District && Race->Format==Session->Mode && Race->Waypoint==Session->Pin;
            if(!Session->TestingEarlyExit) {
                Data->SetBoolField(TEXT("menuClick"),Session->ClickWorked);
                Data->SetBoolField(TEXT("returnedToBriefing"),Restored);
                Session->TestingEarlyExit=true;
                Session->TestDispatched=false;
                return;
            }
            Data->SetBoolField(TEXT("earlyExitReturned"),Restored);
            FString Json;
            FJsonSerializer::Serialize(Data.ToSharedRef(),TJsonWriterFactory<>::Create(&Json));
            FFileHelper::SaveStringToFile(Json,*FPaths::Combine(CheckDirectory(),TEXT("check.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
            FPlatformMisc::RequestExit(false);
        }
        return;
    }
    if(!CheckingCourse() || Session->TestDispatched || Menu.GetNetMode()!=NM_Standalone) return;
    // Dispatch against the actual previous frame's click geometry, outside DrawHUD.
    Session->TestDispatched=true;
    TWeakObjectPtr<ACircuitRoyale> Weak=HUD.GetWorld()->GetAuthGameMode<ACircuitRoyale>();
    HUD.GetWorldTimerManager().SetTimerForNextTick([Weak]{
        if(auto* Race=Weak.Get()) {
            auto* State=Race->GetGameInstance()->GetSubsystem<UCircuitPracticeSession>();
            State->ClickWorked=Race->TestClick(TEXT("Practice"));
            if(!State->ClickWorked) State->TestDispatched=false;
        }
    });
}

void ACircuitPractice::BeginPlay()
{
    // This session owns its grid. The battle royale parent would issue menu travel
    // and start the ten-driver assembly.
    AGameModeBase::BeginPlay();
    GetGameInstance()->GetSubsystem<UCircuitPracticeSession>()->Restore=true;
    Rand.Initialize(147);
    Format=ECircuitFormat::Solo;
    Stage=ECircuitStage::Assembly;
}

bool ACircuitPractice::FindLane(const AWheeledVehiclePawn& Player,TArray<FVector>& Samples,FRotator& Heading) const
{
    // Check the full lane, including its shoulders, against this level's real ground.
    // Prefer the authored start's facing. Nearby candidates handle scenery changes.
    const FVector2D Origin(Player.GetActorLocation());
    for(double Offset:{0.,1800.,-1800.,3600.,-3600.}) {
        for(int I=0;I<24;++I) {
            const double Yaw=Player.GetActorRotation().Yaw+15.*I;
            const FVector2D Axis=FVector2D(1,0).GetRotated(Yaw),Side(-Axis.Y,Axis.X);
            const FVector2D Start=Origin+Side*Offset;
            Samples.Reset();
            for(int Step=0;Step<=12;++Step) {
                const FVector2D XY=Start+Axis*(Step*400.);
                FVector Center,Left,Right;
                if(!BareRoad(XY,Center) || !BareRoad(XY-Side*250.,Left) || !BareRoad(XY+Side*250.,Right)) break;
                if(FMath::Abs(Left.Z-Right.Z)>75. || (Step && FMath::Abs(Center.Z-Samples.Last().Z)>65.)) break;
                Samples.Add(Center);
            }
            if(Samples.Num()==13){ Heading=FRotator(0,Yaw,0);return true; }
        }
    }
    return false;
}

bool ACircuitPractice::SetUpCourse(ACircuitDriver& PC)
{
    auto* Player=Cast<AWheeledVehiclePawn>(PC.GetPawn());
    if(!Player) return false;
    TArray<FVector> Lane;
    FRotator Heading;
    if(!FindLane(*Player,Lane,Heading)) { CourseUnavailable=true;return false; }
    const FVector StartingPoint=Lane[0]+FVector(0,0,120);
    Player->SetActorLocationAndRotation(StartingPoint,Heading,false,nullptr,ETeleportType::TeleportPhysics);
    FActorSpawnParameters Spawn;
    Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Target=GetWorld()->SpawnActor<AWheeledVehiclePawn>(DefaultPawnClass,Lane.Last()+FVector(0,0,120),Heading+FRotator(0,180,0),Spawn);
    if(!Target) {CourseUnavailable=true;return false;}
    Field=GetWorld()->SpawnActor<ACircuitField>();
    if(!Field) {CourseUnavailable=true;return false;}
    // Both actors use the normal armory and hit detection. The unarmed target
    // stays parked and recovers its hull between shots.
    Rigs.SetNum(2);
    Rigs[0].BodyDamage=UCircuitBodyDamage::Install(Player,GetSelectedLivery());
    CircuitLivery::Apply(UCircuitBodyDamage::FindChassis(Target),GridLivery(1));
    Rigs[0].DriveAudio=UCircuitDriveAudio::Install(Player);
    Rigs[0].Car=Player; Rigs[0].Name=TEXT("Rig 07"); Rigs[0].LastPosition=StartingPoint;
    Rigs[1].Car=Target; Rigs[1].Name=TEXT("Practice target"); Rigs[1].Team=1;
    Rigs[1].LastPosition=Target->GetActorLocation();
    Target->GetVehicleMovementComponent()->SetHandbrakeInput(true);
    Target->GetVehicleMovementComponent()->SetBrakeInput(1);
    MountStandardGun(Rigs[0]);
    TeamsAlive=AliveCount=2;
    MembersAlive={1,1};TeamPlace={0,0};
    // Pre-stocked boxes use the regular swept chassis pickup and equipment paths.
    PlaceCache(Lane[3],ECacheGear::Repeater,16,true);
    PlaceCache(Lane[6],ECacheGear::MissilePod,2,true);
    Stage=ECircuitStage::Racing;
    PC.SetInputMode(FInputModeGameOnly());
    PC.bShowMouseCursor=false;
    return true;
}

void ACircuitPractice::UpdateLesson()
{
    const auto& Rig=Rigs[0];
    if((Rig.Selected!=PreviousSelected || Rig.BoxesBroken==1) && Rig.Slots[Rig.Selected].Charges && Rig.Slots[Rig.Selected].Gear==ECacheGear::MissilePod)
        SwitchedToMissiles=true;
    PreviousSelected=Rig.Selected;
    if(Rig.DistanceDriven<800.f) Lesson=EDrivingLesson::Drive;
    else if(Rig.BoxesBroken<2) Lesson=EDrivingLesson::Crates;
    else if(Rig.StandardShots==0) Lesson=EDrivingLesson::Primary;
    // The player may cycle away from the pack or collect it before the other box.
    else if(Rig.MissilesLaunched==0 && (!Rig.Slots[Rig.Selected].Charges ||
            Rig.Slots[Rig.Selected].Gear!=ECacheGear::MissilePod)) Lesson=EDrivingLesson::Select;
    else if(Rig.MissilesLaunched==0) Lesson=EDrivingLesson::Launch;
    else if(Lesson!=EDrivingLesson::Finished) {
        Lesson=EDrivingLesson::Finished;
        auto* PC=GetWorld()->GetFirstPlayerController();
        FInputModeGameAndUI Mode;
        Mode.SetHideCursorDuringCapture(false);
        PC->SetInputMode(Mode);PC->bShowMouseCursor=true;PC->bEnableClickEvents=true;
        if(CheckingCourse()) TestCapture(TEXT("complete"),TEXT("Practice"));
    }
}

bool ACircuitPractice::MarkLocation(FVector& Location,FString& Caption) const
{
    if(Rigs.Num()!=2 || Lesson==EDrivingLesson::Finished) return false;
    if(Lesson==EDrivingLesson::Drive || Lesson==EDrivingLesson::Crates) {
        for(const auto& Box:Caches) if(Box.Available) {
            Location=Box.Position+FVector(0,0,135);
            Caption=TEXT("SUPPLY CRATE");
            return true;
        }
    }
    Location=Rigs[1].Position()+FVector(0,0,200);
    Caption=TEXT("PRACTICE TARGET");return true;
}

void ACircuitPractice::Tick(float Dt)
{
    AGameModeBase::Tick(Dt);
    auto* PC=Cast<ACircuitDriver>(GetWorld()->GetFirstPlayerController());
    if(!PC || TravelPending) return;
    if(!Rigs.IsEmpty() && (!Rigs[0].Car.IsValid() || !Rigs[1].Car.IsValid())) {
        RestartCourse();return;
    }
    if(CheckingCourse() && !Rigs.IsEmpty()) TestControls();
    if(PC->WasInputKeyJustPressed(EKeys::M) || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Right) ||
       (Lesson==EDrivingLesson::Finished && (PC->WasInputKeyJustPressed(EKeys::Enter) || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom)))) {
        ReturnToBriefing();return;
    }
    if(PC->WasInputKeyJustPressed(EKeys::K)) {RestartCourse();return;}
    if(CourseUnavailable) return;
    if(Rigs.IsEmpty()){
        if(SetUpCourse(*PC) && CheckingCourse()) TestCapture(TEXT("01-drive"),TEXT("Practice"));
        return;
    }
    Clock+=Dt;
    auto& Rig=Rigs[0];
    Rigs[1].Hull=100;
    SampleTires();
    TickArmory(Dt);
    CheckPickups(0);
    Rig.DistanceDriven+=FVector::Dist2D(Rig.Position(),Rig.LastPosition);Rig.LastPosition=Rig.Position();
    const FKey Slots[]={EKeys::One,EKeys::Two,EKeys::Three};
    for(int I=0;I<Rig.SlotCount;++I) if(PC->WasInputKeyJustPressed(Slots[I])) Rig.Selected=I;
    if(PC->WasInputKeyJustPressed(EKeys::R)) Rig.NextItem();
    Lock=AimTarget(0,20,6900);
    PullTriggers(0,Lock,PC->WeaponButtons(),TriggerNeedsRelease);
    const auto Previous=Lesson;
    UpdateLesson();
    if(CheckingCourse() && Lesson!=Previous && Lesson!=EDrivingLesson::Finished) {
        const TCHAR* Frames[]={TEXT("01-drive"),TEXT("02-crates"),TEXT("03-standard"),TEXT("04-select"),TEXT("05-launch")};
        TestCapture(Frames[int32(Lesson)],TEXT("Practice"));
    }
    if(Lesson==EDrivingLesson::Finished) FinishAge+=Dt;
}

void ACircuitPractice::RestartCourse()
{
    if(TravelPending) return;
    TravelPending=true;
    EnterSchool(GetWorld());
}

void ACircuitPractice::ReturnToBriefing()
{
    if(TravelPending) return;
    TravelPending=true;
    auto* Session=GetGameInstance()->GetSubsystem<UCircuitPracticeSession>();
    if(CheckingCourse() && Session->TestingEarlyExit && Session->Check.IsValid()) {
        Session->Check->SetBoolField(TEXT("earlyExitDuringCourse"),Lesson!=EDrivingLesson::Finished);
    } else if(CheckingCourse() && Rigs.IsValidIndex(0)) {
        Session->Check=MakeShared<FJsonObject>();
        auto& J=Session->Check;const auto& R=Rigs[0];
        J->SetNumberField(TEXT("livery"),R.BodyDamage.IsValid() ? R.BodyDamage->GetLivery() : INDEX_NONE);
        J->SetBoolField(TEXT("liveryVisible"),R.BodyDamage.IsValid() && R.BodyDamage->HasExpectedLivery());
        J->SetNumberField(TEXT("metresDriven"),R.DistanceDriven/100.);
        J->SetNumberField(TEXT("cratesBroken"),R.BoxesBroken);
        J->SetNumberField(TEXT("standardShots"),R.StandardShots);
        J->SetNumberField(TEXT("missilesLaunched"),R.MissilesLaunched);
        J->SetNumberField(TEXT("inputTransitions"),TestInputEdges);
        J->SetBoolField(TEXT("selectedMissiles"),SwitchedToMissiles);
        J->SetBoolField(TEXT("recoveredPackSelection"),TestSelectReturned);
        J->SetBoolField(TEXT("courseCompleted"),Lesson==EDrivingLesson::Finished);
        J->SetBoolField(TEXT("returnInput"),TestPressedReturn);
        J->SetBoolField(TEXT("clickedReturn"),TestPressedReturn && FParse::Param(FCommandLine::Get(),TEXT("CircuitPracticeClickReturn")));
    }
    Format=Session->Mode;
    OpenDistrict(Session->District,false);
}

void ACircuitPractice::TestControls()
{
    if(GetGameInstance()->GetSubsystem<UCircuitPracticeSession>()->TestingEarlyExit) {
        SetTestKey(EKeys::M,Clock>.5f);
        return;
    }
    const auto& R=Rigs[0];
    const bool Driving=R.BoxesBroken<2 && Clock>.8f;
    float Turn=0;
    if(Driving) for(const auto& Box:Caches) if(Box.Available) {
        Turn=FMath::FindDeltaAngleDegrees(R.Car->GetActorRotation().Yaw,(Box.Position-R.Position()).Rotation().Yaw);
        break;
    }
    SetTestKey(EKeys::W,Driving && R.Car->GetVelocity().Size2D()<1200);
    SetTestKey(EKeys::A,Driving && Turn< -3.5f);
    SetTestKey(EKeys::D,Driving && Turn>3.5f);
    SetTestKey(EKeys::SpaceBar,!Driving);
    SetTestKey(EKeys::LeftMouseButton,Lesson==EDrivingLesson::Primary);
    // Select a different pack once and require the lesson to teach selection again.
    if(Lesson==EDrivingLesson::Launch && !TestSelectReturned) TestChangedPack=true;
    if(TestChangedPack && Lesson==EDrivingLesson::Select) TestSelectReturned=true;
    SetTestKey(EKeys::One,TestChangedPack && !TestSelectReturned);
    SetTestKey(EKeys::MouseScrollDown,Lesson==EDrivingLesson::Select);
    SetTestKey(EKeys::RightMouseButton,Lesson==EDrivingLesson::Launch && TestSelectReturned);
    if(Lesson==EDrivingLesson::Finished && FinishAge>.8f && !TestPressedReturn) {
        TestPressedReturn=true;
        if(FParse::Param(FCommandLine::Get(),TEXT("CircuitPracticeClickReturn"))) {
            if(!TestClick(TEXT("PracticeReturn"))) TestPressedReturn=false;
        } else SetTestKey(EKeys::Enter,true);
    }
}

