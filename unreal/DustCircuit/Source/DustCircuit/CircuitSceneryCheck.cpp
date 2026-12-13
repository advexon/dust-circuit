#include "CircuitRoyale.h"
#include "CircuitField.h"
#include "CircuitPlanting.h"
#include "Camera/CameraActor.h"
#include "ChaosVehicleMovementComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonSerializer.h"
#include "WheeledVehiclePawn.h"

// A test-only run with the real grid, car and cooked terrain. Find a straight,
// level run-up to a planted instance, then let Chaos resolve the impact.
void ACircuitRoyale::TickSceneryCheck(float Dt)
{
    Clock+=Dt;
    auto& R=Rigs[0];
    auto* Car=R.Car.Get();
    if(CrashTrial<0)
    {
        TrialCamera=GetWorld()->SpawnActor<ACameraActor>();
        GetWorld()->GetFirstPlayerController()->SetViewTarget(TrialCamera.Get());
        CrashTrial=0;
    }
    if(CrashTrial>=2)
    {
        if(!PendingCaptures.IsEmpty()) return;
        const FString Dir=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Playtests"),RunName);
        IFileManager::Get().MakeDirectory(*Dir,true);
        auto Report=MakeShared<FJsonObject>();
        Report->SetArrayField(TEXT("impacts"),TrialResults);
        FString Json;
        auto Writer=TJsonWriterFactory<>::Create(&Json);
        FJsonSerializer::Serialize(Report,Writer);
        FFileHelper::SaveStringToFile(Json,*FPaths::Combine(Dir,TEXT("scenery.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
        FPlatformMisc::RequestExit(false);
        return;
    }
    const bool Tree=CrashTrial==0;
    const TCHAR* Label=Tree?TEXT("tree"):TEXT("rock");
    if(TrialAge==0)
    {
        TArray<AActor*> Groups;
        UGameplayStatics::GetAllActorsWithTag(this,Tree?TEXT("CircuitTree"):TEXT("CircuitRock"),Groups);
        FCollisionQueryParams Probe(SCENE_QUERY_STAT(SceneryRun),true,Car);
        for(const auto& Surface:Field->Surfaces) if(Surface) Probe.AddIgnoredActor(Surface->GetOwner());
        const FCollisionObjectQueryParams Objects(ECC_WorldStatic);
        TrialWall.Reset();
        FVector Start;
        for(auto* Group:Groups)
        {
            if(!Group->IsA<ACircuitPlanting>() || Group->ActorHasTag(TEXT("Scree"))) continue;
            auto* Plants=Group->FindComponentByClass<UInstancedStaticMeshComponent>();
            if(!Plants || !Plants->GetStaticMesh()) continue;
            const auto Box=Plants->GetStaticMesh()->GetBoundingBox();
            for(int Index=0;Index<Plants->GetInstanceCount() && !TrialWall.IsValid();++Index)
            {
                FTransform Pose;
                if(!Plants->GetInstanceTransform(Index,Pose,true)) continue;
                if(!Tree && Pose.GetScale3D().Z*Box.GetSize().Z<255.) continue;
                const FVector Focus=Pose.TransformPosition(Tree?FVector(0,0,85):Box.GetCenter());
                for(int Bearing=0;Bearing<8;++Bearing)
                {
                    const FVector Axis=FRotator(0,Bearing*45,0).Vector();
                    FHitResult Face;
                    if(!GetWorld()->LineTraceSingleByObjectType(Face,Focus-Axis*2200,Focus+Axis*90,Objects,Probe) ||
                       Face.GetActor()!=Group || Face.Item!=Index || FVector::DotProduct(Face.Normal,Axis)>-.85) continue;
                    FVector Floor,Near;
                    if(!BareRoad(FVector2D(Face.ImpactPoint-Axis*805),Floor) ||
                       !BareRoad(FVector2D(Face.ImpactPoint-Axis*365),Near) ||
                       FMath::Abs(Floor.Z-Near.Z)>28. || FMath::Abs(Face.ImpactPoint.Z-Floor.Z-95.)>50.) continue;
                    const FVector Origin=Floor+FVector(0,0,95);
                    if(!GetWorld()->LineTraceSingleByObjectType(Face,Origin,Origin+Axis*1160,Objects,Probe) ||
                       Face.GetActor()!=Group || Face.Item!=Index || FVector::DotProduct(Face.Normal,Axis)>-.86 ||
                       Face.Distance<630 || Face.Distance>940) continue;
                    FHitResult Sweep;
                    if(!GetWorld()->SweepSingleByObjectType(Sweep,Origin,Origin+Axis*1050,FQuat::Identity,Objects,
                       FCollisionShape::MakeSphere(138),Probe) || Sweep.GetActor()!=Group || Sweep.Item!=Index || Sweep.Distance<450) continue;
                    Start=Floor+FVector(0,0,85);
                    SceneryFace=Face.ImpactPoint;
                    SceneryHeading=Axis;
                    TrialWall=Group;
                    break;
                }
            }
            if(TrialWall.IsValid()) break;
        }
        auto Row=MakeShared<FJsonObject>();
        Row->SetStringField(TEXT("type"),Label);
        Row->SetBoolField(TEXT("clearApproach"),TrialWall.IsValid());
        TrialResults.Add(MakeShared<FJsonValueObject>(Row));
        if(!TrialWall.IsValid()) { ++CrashTrial; return; }
        Row->SetStringField(TEXT("mesh"),TrialWall->FindComponentByClass<UStaticMeshComponent>()->GetStaticMesh()->GetName());
        Row->SetNumberField(TEXT("approachCm"),FVector::Dist2D(SceneryFace,Start));
        R.RecentContacts.Reset();
        R.TreeContacts=R.RockContacts=0;
        R.Hull=100;
        Car->SetActorLocationAndRotation(Start,SceneryHeading.Rotation(),false,nullptr,ETeleportType::TeleportPhysics);
        Car->GetMesh()->SetPhysicsLinearVelocity(FVector::ZeroVector);
        Car->GetMesh()->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
        Car->GetVehicleMovementComponent()->SetHandbrakeInput(false);
        const FVector Eye=SceneryFace-SceneryHeading*620+FVector::CrossProduct(FVector::UpVector,SceneryHeading)*455+FVector(0,0,205);
        TrialCamera->SetActorLocationAndRotation(Eye,(SceneryFace-SceneryHeading*155-Eye).Rotation());
        FirstContactAt=-1;
        TrialStartRecord=CrashRecords.Num();
        ClosestApproach=MAX_flt;
    }
    const float Before=TrialAge;
    TrialAge+=Dt;
    if(Before<.58f && TrialAge>=.58f) Car->GetMesh()->SetPhysicsLinearVelocity(SceneryHeading*1800.);
    R.ApproachVelocity=Car->GetVelocity();
    ClosestApproach=FMath::Min(ClosestApproach,float(FVector::DotProduct(SceneryFace-R.Position(),SceneryHeading)));
    if(FirstContactAt<0 && (Tree?R.TreeContacts:R.RockContacts)>0)
    {
        FirstContactAt=TrialAge;
        TestCapture(Label);
    }
    if(TrialAge<1.7f || !PendingCaptures.IsEmpty()) return;
    auto Row=TrialResults.Last()->AsObject();
    Row->SetNumberField(TEXT("contacts"),Tree?R.TreeContacts:R.RockContacts);
    Row->SetBoolField(TEXT("matchingCue"),R.DamageCue.Cause==(Tree?ECircuitDamageCause::Tree:ECircuitDamageCause::Rock));
    Row->SetNumberField(TEXT("closingKmh"),CrashRecords.Num()>TrialStartRecord?CrashRecords[TrialStartRecord].Speed*.036f:0.f);
    Row->SetNumberField(TEXT("minCentreToFaceCm"),ClosestApproach);
    Row->SetNumberField(TEXT("hullLoss"),100.f-R.Hull);
    ++CrashTrial;
    TrialAge=0;
}
