#include "CircuitRoyale.h"
#include "CircuitBodyDamage.h"
#include "CircuitField.h"
#include "CircuitPlanting.h"
#include "CircuitTimber.h"
#include "Camera/CameraActor.h"
#include "ChaosVehicleMovementComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/HUD.h"
#include "HAL/FileManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonSerializer.h"
#include "WheeledVehiclePawn.h"

// A test-only run with the real grid, car and cooked terrain. Find a straight,
// level run-up to a planted instance, then let Chaos resolve the impact.
void ACircuitRoyale::TickSceneryCheck(float Dt)
{
    struct FSceneryTrial { const TCHAR* Label; float Speed; bool Tree, Small, Break; };
    static constexpr FSceneryTrial Cases[]={
        {TEXT("tree"),2000,true,false,false}, {TEXT("rock"),1800,false,false,false},
        {TEXT("sapling"),950,true,true,false}, {TEXT("break"),2250,true,true,true}
    };
    Clock+=Dt;
    auto& R=Rigs[0];
    auto* Car=R.Car.Get();
    if(CrashTrial<0)
    {
        TrialCamera=GetWorld()->SpawnActor<ACameraActor>();
        GetWorld()->GetFirstPlayerController()->SetViewTarget(TrialCamera.Get());
        CrashTrial=0;
    }
    if(CrashTrial>=UE_ARRAY_COUNT(Cases))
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
    const auto& Trial=Cases[CrashTrial];
    const bool Tree=Trial.Tree;
    const TCHAR* Label=Trial.Label;
    if(TrialAge==0)
    {
        TArray<AActor*> Groups;
        UGameplayStatics::GetAllActorsWithTag(this,Tree?TEXT("CircuitTree"):TEXT("CircuitRock"),Groups);
        FCollisionQueryParams Probe(SCENE_QUERY_STAT(SceneryRun),true,Car);
        for(const auto& Surface:Field->Surfaces) if(Surface) Probe.AddIgnoredActor(Surface->GetOwner());
        const FCollisionObjectQueryParams Objects(ECC_WorldStatic);
        TrialWall.Reset();
        FVector Start;
        int32 Instance=INDEX_NONE;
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
                if(Tree && ACircuitTimber::IsSmall(Plants,Index)!=Trial.Small) continue;
                if(!Tree && Pose.GetScale3D().Z*Box.GetSize().Z<255.) continue;
                // Aim near bumper height even on instances much smaller than the source mesh.
                const FVector Focus=Tree?Pose.GetLocation()+FVector(0,0,109):Pose.TransformPosition(Box.GetCenter());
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
                    if(Trial.Small)
                    {
                        // The exit also needs to be open. Ignore only the intended trunk,
                        // not its entire planting group, when checking for other blockers.
                        TArray<FHitResult> Exit;
                        GetWorld()->SweepMultiByObjectType(Exit,Origin,Face.ImpactPoint+Axis*1060,
                            FQuat::Identity,Objects,FCollisionShape::MakeSphere(150),Probe);
                        if(Exit.ContainsByPredicate([Group,Index](const FHitResult& Hit){
                            return Hit.GetActor()!=Group || Hit.Item!=Index;
                        })) continue;
                    }
                    Start=Floor+FVector(0,0,85);
                    SceneryFace=Face.ImpactPoint;
                    SceneryHeading=Axis;
                    TrialWall=Group;
                    Instance=Index;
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
        Row->SetStringField(TEXT("group"),TrialWall->GetName());
        Row->SetNumberField(TEXT("instance"),Instance);
        Row->SetNumberField(TEXT("approachCm"),FVector::Dist2D(SceneryFace,Start));
        R.RecentContacts.Reset();
        R.TreeContacts=R.RockContacts=R.TreeBreaks=0;
        R.DamageCue=FCircuitDamageCue{};
        if(R.BodyDamage.IsValid()) R.BodyDamage->SetHull(100,100-R.Hull);
        R.Hull=100;
        Field->RenderedLeaves=Field->RenderedWood=Field->RenderedStones=Field->RenderedImpactClouds=0;
        Car->SetActorLocationAndRotation(Start,SceneryHeading.Rotation(),false,nullptr,ETeleportType::TeleportPhysics);
        Car->GetMesh()->SetPhysicsLinearVelocity(FVector::ZeroVector);
        Car->GetMesh()->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
        Car->GetVehicleMovementComponent()->SetHandbrakeInput(false);
        const FVector Side=FVector::CrossProduct(FVector::UpVector,SceneryHeading);
        const FVector Eye=SceneryFace+(Trial.Break?-SceneryHeading*305+Side*825+FVector(0,0,195):
            -SceneryHeading*620+Side*455+FVector(0,0,205));
        const FVector Aim=SceneryFace+(Trial.Break?SceneryHeading*220+FVector(0,0,89):-SceneryHeading*155);
        TrialCamera->SetActorLocationAndRotation(Eye,(Aim-Eye).Rotation());
        if(auto* HUD=GetWorld()->GetFirstPlayerController()->GetHUD()) HUD->bShowHUD=!Trial.Break;
        FirstContactAt=-1;
        TrialStartRecord=CrashRecords.Num();
        ClosestApproach=MAX_flt;
    }
    const float Before=TrialAge;
    TrialAge+=Dt;
    if(Before<.58f && TrialAge>=.58f) Car->GetMesh()->SetPhysicsLinearVelocity(SceneryHeading*Trial.Speed);
    R.ApproachVelocity=Car->GetVelocity();
    ClosestApproach=FMath::Min(ClosestApproach,float(FVector::DotProduct(SceneryFace-R.Position(),SceneryHeading)));
    if(FirstContactAt<0 && (Tree?R.TreeContacts:R.RockContacts)>0)
    {
        FirstContactAt=TrialAge;
        // A broken trunk allows further travel. Sample the intended hit now,
        // before a later bump can replace its HUD cue or add to the loss.
        const auto Hit=TrialResults.Last()->AsObject();
        Hit->SetNumberField(TEXT("hullLoss"),100.f-R.Hull);
        Hit->SetBoolField(TEXT("matchingCue"),R.DamageCue.Cause==(Tree?ECircuitDamageCause::Tree:ECircuitDamageCause::Rock));
    }
    if(FirstContactAt>=0)
    {
        const float Snapshot=FirstContactAt+(Trial.Break?.25f:.11f);
        if(Before<Snapshot && TrialAge>=Snapshot) TestCapture(Label);
        if(Trial.Break)
        {
            if(Before<FirstContactAt+1.05f && TrialAge>=FirstContactAt+1.05f) TestCapture(TEXT("fallen"));
            if(TrialAge<FirstContactAt+1.13f) return;
        }
        else if(TrialAge<FirstContactAt+.53f) return;
    }
    else if(TrialAge<2.4f) return;
    if(!PendingCaptures.IsEmpty()) return;
    auto Row=TrialResults.Last()->AsObject();
    FCollisionQueryParams Check(SCENE_QUERY_STAT(SceneryRecheck),true,Car);
    for(const auto& Surface:Field->Surfaces) if(Surface) Check.AddIgnoredActor(Surface->GetOwner());
    FHitResult Recheck;
    const bool Blocked=GetWorld()->LineTraceSingleByObjectType(Recheck,SceneryFace-SceneryHeading*90,
        SceneryFace+SceneryHeading*90,FCollisionObjectQueryParams(ECC_WorldStatic),Check);
    Row->SetBoolField(TEXT("stillSolid"),Blocked);
    if(Trial.Break)
    {
        const auto* Timber=Cast<ACircuitTimber>(UGameplayStatics::GetActorOfClass(this,ACircuitTimber::StaticClass()));
        Row->SetBoolField(TEXT("crownDrawn"),Timber && Timber->CrownDrawn());
    }
    Row->SetNumberField(TEXT("breaks"),R.TreeBreaks);
    Row->SetNumberField(TEXT("leaves"),Field->RenderedLeaves);
    Row->SetNumberField(TEXT("wood"),Field->RenderedWood);
    Row->SetNumberField(TEXT("stone"),Field->RenderedStones);
    Row->SetNumberField(TEXT("dust"),Field->RenderedImpactClouds);
    Row->SetNumberField(TEXT("contacts"),Tree?R.TreeContacts:R.RockContacts);
    if(FirstContactAt<0)
    {
        Row->SetBoolField(TEXT("matchingCue"),false);
        Row->SetNumberField(TEXT("hullLoss"),0);
    }
    Row->SetNumberField(TEXT("closingKmh"),CrashRecords.Num()>TrialStartRecord?CrashRecords[TrialStartRecord].Speed*.036f:0.f);
    Row->SetNumberField(TEXT("minCentreToFaceCm"),ClosestApproach);
    Row->SetNumberField(TEXT("totalHullLoss"),100.f-R.Hull);
    Row->SetBoolField(TEXT("visibleWear"),R.BodyDamage.IsValid() && R.BodyDamage->HasVisibleWear());
    ++CrashTrial;
    TrialAge=0;
}
