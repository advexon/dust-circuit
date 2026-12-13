#include "CircuitRoyale.h"
#include "CircuitBodyDamage.h"
#include "CircuitField.h"
#include "Camera/CameraActor.h"
#include "ChaosVehicleMovementComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonSerializer.h"
#include "WheeledVehiclePawn.h"

namespace
{
struct FTrial {const TCHAR* Name; float Forward,Side,TargetSpeed; int Target; bool Fragile;};
const FTrial Trials[]={
    {TEXT("wall_nudge"),250,0,0,-1,false}, {TEXT("wall_square"),1800,0,0,-1,false},
    {TEXT("wall_glance"),480,1735,0,-1,false}, {TEXT("ram_nudge"),250,0,0,2,false},
    {TEXT("ram_square"),1800,0,0,2,false}, {TEXT("ram_convoy"),1800,0,1550,2,false},
    {TEXT("teammate"),1800,0,0,1,false}, {TEXT("ram_wreck"),1800,0,0,2,true}
};
}

void ACircuitRoyale::TickCrashCheck(float Dt)
{
    Clock+=Dt;
    const FVector2D Pad(39764,53945);
    FVector Ground;
    if(!BareRoad(Pad,Ground)) Ground=FVector(Pad,-415);
    if(CrashTrial<0)
    {
        auto* Wall=GetWorld()->SpawnActor<AStaticMeshActor>();
        auto* Mesh=Wall->GetStaticMeshComponent();
        Mesh->SetMobility(EComponentMobility::Movable);
        Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")));
        Mesh->SetCollisionProfileName(TEXT("BlockAll"));
        Wall->SetActorLocation(Ground+FVector(0,0,175));
        Wall->SetActorScale3D(FVector(.8,25,3.5));
        TrialWall=Wall;
        auto* Camera=GetWorld()->SpawnActor<ACameraActor>();
        TrialCamera=Camera;
        GetWorld()->GetFirstPlayerController()->SetViewTarget(Camera);
        CrashTrial=0;
    }
    if(CrashTrial>=UE_ARRAY_COUNT(Trials))
    {
        auto& Driver=Rigs[0];
        if(TrialAge==0)
        {
            auto* Car=Driver.Car.Get();
            Car->GetMesh()->SetSimulatePhysics(false);
            Car->SetActorLocationAndRotation(Ground+FVector(0,0,5),FRotator::ZeroRotator,false,nullptr,ETeleportType::TeleportPhysics);
            const FVector Eye=Ground+FVector(490,-380,172);
            TrialCamera->SetActorLocationAndRotation(Eye,(Ground+FVector(65,0,72)-Eye).Rotation());
            Field->SetActorHiddenInGame(true);
        }
        const float Before=TrialAge;
        TrialAge+=Dt;
        if(Before<.24f && TrialAge>=.24f) TestCapture(TEXT("body-wear"));
        if(Before<.58f && TrialAge>=.58f)
        {
            Driver.Selected=0;Driver.Slots[0]={ECacheGear::Repair,1};UseItem(0,INDEX_NONE);
        }
        if(Before<.85f && TrialAge>=.85f) TestCapture(TEXT("body-repaired"));
        if(TrialAge<1.08f || !PendingCaptures.IsEmpty()) return;
        auto Report=MakeShared<FJsonObject>();
        Report->SetArrayField(TEXT("trials"),TrialResults);
        Report->SetNumberField(TEXT("wreckBlasts"),Field->SeenWrecks);
        Report->SetNumberField(TEXT("ramKills"),Rigs[0].Kills);
        const FString Dir=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Playtests"),RunName);
        IFileManager::Get().MakeDirectory(*Dir,true);
        FString Json;auto W=TJsonWriterFactory<>::Create(&Json);
        FJsonSerializer::Serialize(Report,W);
        FFileHelper::SaveStringToFile(Json,*FPaths::Combine(Dir,TEXT("collisions.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
        FPlatformMisc::RequestExit(false);
        return;
    }
    const auto& Trial=Trials[CrashTrial];
    if(TrialAge==0)
    {
        // Keep the fixture clear of the other grid members. Settle the two real Chaos bodies
        // before launching them so suspension drop and chassis contact are measured separately.
        for(int I=0;I<3;++I)
        {
            auto& R=Rigs[I]; auto* Car=R.Car.Get();
            R.BodyDamage->SetHull(100,100-R.Hull);
            R.Hull=(I==Trial.Target && Trial.Fragile)?8:100;
            R.BodyDamage->SetHull(R.Hull);
            R.RecentContacts.Reset();
            R.DamageCue=FCircuitDamageCue{};
            const FVector2D Offset=I==0?FVector2D(Trial.Target<0?-400:-590,Trial.Side?-470:0):
                I==Trial.Target?FVector2D(0,0):FVector2D(3500,1500*I);
            FVector Floor;
            if(!BareRoad(Pad+Offset,Floor)) Floor=Ground+FVector(Offset,0);
            Car->SetActorLocationAndRotation(Floor+FVector(0,0,85),FRotator::ZeroRotator,false,nullptr,ETeleportType::TeleportPhysics);
            Car->GetMesh()->SetPhysicsLinearVelocity(FVector::ZeroVector);
            Car->GetMesh()->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
            Car->GetVehicleMovementComponent()->SetHandbrakeInput(false);
        }
        TrialWall->SetActorEnableCollision(Trial.Target<0);
        TrialWall->SetActorHiddenInGame(Trial.Target>=0);
        const FVector Eye=Ground+FVector(Trial.Target<0?-375:80,-750,250);
        TrialCamera->SetActorLocationAndRotation(Eye,(Ground+FVector(-105,0,80)-Eye).Rotation());
        TrialStartRecord=CrashRecords.Num(); FirstContactAt=-1;
    }
    TrialAge+=Dt;
    if(CrashRecords.Num()>TrialStartRecord && FirstContactAt<0) FirstContactAt=TrialAge;
    if(TrialAge>.65f && FirstContactAt<0)
    {
        Rigs[0].Car->GetMesh()->SetPhysicsLinearVelocity(FVector(Trial.Forward,Trial.Side,0));
        if(Trial.Target>=0) Rigs[Trial.Target].Car->GetMesh()->SetPhysicsLinearVelocity(FVector(Trial.TargetSpeed,0,0));
    }
    for(auto& R:Rigs) if(R.Alive()) R.ApproachVelocity=R.Car->GetVelocity();
    if(FirstContactAt>=0 && TrialAge-FirstContactAt>=.13f && TrialAge-FirstContactAt-Dt<.13f)
    {
        if(CrashTrial==1 || CrashTrial==4 || Trial.Fragile) TestCapture(Trial.Name);
    }
    if(TrialAge<3.5f && (FirstContactAt<0 || TrialAge-FirstContactAt<.43f)) return;
    auto Row=MakeShared<FJsonObject>();
    Row->SetStringField(TEXT("case"),Trial.Name);
    Row->SetNumberField(TEXT("contacts"),CrashRecords.Num()-TrialStartRecord);
    Row->SetNumberField(TEXT("closingKmh"),CrashRecords.Num()>TrialStartRecord?CrashRecords[TrialStartRecord].Speed*.036f:0.f);
    Row->SetNumberField(TEXT("cueCause"),int32(Rigs[0].DamageCue.Cause));
    Row->SetNumberField(TEXT("cueBearing"),Rigs[0].DamageCue.WorldSector);
    Row->SetBoolField(TEXT("cueFired"),Rigs[0].DamageCue.At>=0);
    Row->SetNumberField(TEXT("driverLoss"),100-Rigs[0].Hull);
    Row->SetNumberField(TEXT("targetLoss"),Trial.Target>=0?(Trial.Fragile?8:100)-Rigs[Trial.Target].Hull:0);
    Row->SetBoolField(TEXT("wear"),Rigs[0].BodyDamage->HasVisibleWear());
    Row->SetNumberField(TEXT("frontCrush"),Rigs[0].BodyDamage->Wear.FrontCrush*.5f);
    Row->SetNumberField(TEXT("rearCrush"),Rigs[0].BodyDamage->Wear.RearCrush*.5f);
    if(Trial.Target>=0)
        Row->SetNumberField(TEXT("targetRearCrush"),Rigs[Trial.Target].BodyDamage->Wear.RearCrush*.5f);
    if(CrashTrial==1)
    {
        auto& R=Rigs[0]; R.Selected=0;R.Slots[0]={ECacheGear::Repair,1};UseItem(0,INDEX_NONE);
        Row->SetNumberField(TEXT("repairedHull"),R.Hull);
        Row->SetNumberField(TEXT("repairedWearRadius"),R.BodyDamage->Wear.FrontRadius);
        Row->SetNumberField(TEXT("repairedCrush"),R.BodyDamage->Wear.FrontCrush);
    }
    TrialResults.Add(MakeShared<FJsonValueObject>(Row));
    ++CrashTrial; TrialAge=0;
}
