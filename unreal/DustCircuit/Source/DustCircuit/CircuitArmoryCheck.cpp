#include "CircuitRoyale.h"
#include "CircuitField.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonSerializer.h"
#include "WheeledVehiclePawn.h"

void ACircuitRoyale::TickArmoryCheck(float Dt)
{
    // Isolate hardware presentation using the same salvage pickup, item
    // selection, trigger, discard and depletion paths as a real match.
    Clock+=Dt;
    TickArmory(Dt);
    if(Clock<NextArmoryStep || !PendingCaptures.IsEmpty()) return;
    NextArmoryStep=Clock+.95f;
    auto& R=Rigs[0];
    auto* Car=R.Car.Get();
    auto* PC=GetWorld()->GetFirstPlayerController();
    auto Fitted=[](const TWeakObjectPtr<UStaticMeshComponent>& Part,UStaticMesh* Expected) {
        return Part.IsValid() && Part->GetStaticMesh()==Expected && (!Expected || Part->DoesSocketExist(TEXT("Muzzle")));
    };
    switch(ArmoryStep++) {
    case 0:
        for(auto& Box:Caches)Box.Available=false;
        Car->GetMesh()->SetPhysicsLinearVelocity(Car->GetActorForwardVector()*400.);
        NextArmoryStep=Clock+.025f;
        break;
    case 1: {
        for(auto Gear:{ECacheGear::Repeater,ECacheGear::Scatter,ECacheGear::MissilePod}) {
            PlaceCache(R.Position()-FVector(0,0,65),Gear,2,true);
        }
        R.LastPosition=R.Position();
        CheckPickups(0);
        Car->GetMesh()->SetPhysicsLinearVelocity(FVector::ZeroVector);
        ArmoryPicked=R.BoxesBroken==3 && Fitted(R.PrimaryMount,StandardModel)
            && Fitted(R.GunMount,GunModel) && Fitted(R.ScatterMount,ScatterModel) && Fitted(R.PodMount,PodModel)
            && R.PodMount->DoesSocketExist(TEXT("MuzzleB"));
        TestCapture(TEXT("equipped-chase"));
        break;
    }
    case 2: {
        const FVector Center=Car->GetActorTransform().TransformPosition(FVector(0,0,176));
        const FVector Eye=Center+Car->GetActorRotation().RotateVector(FVector(240,325,156));
        auto* Cam=GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(),Eye,(Center-Eye).Rotation());
        Cam->GetCameraComponent()->SetFieldOfView(39);
        PC->SetViewTarget(Cam);
        break;
    }
    case 3: TestCapture(TEXT("roof-hardware")); break;
    case 4: Fire(0,INDEX_NONE,ECacheGear::Repeater,false); TestCapture(TEXT("primary-flash")); break;
    case 5: UseItem(0,INDEX_NONE); break;
    case 6:
        R.NextItem();
        ArmorySelected=R.Slots[R.Selected].Gear==ECacheGear::Scatter;
        UseItem(0,INDEX_NONE);
        DiscardItem(0);
        ArmoryFinalStroke=R.Ammo(ECacheGear::Scatter)==0 && Fitted(R.ScatterMount,ScatterModel);
        TestCapture(TEXT("scatter-flash"));
        break;
    case 7:
        ArmorySelected &= R.Slots[R.Selected].Gear==ECacheGear::MissilePod && Fitted(R.ScatterMount,nullptr);
        UseItem(0,INDEX_NONE);
        TestCapture(TEXT("missile-launch"));
        break;
    case 8: break; // Allow the pod to cycle for its second launch tube.
    case 9:
        UseItem(0,INDEX_NONE);
        ArmorySelected &= R.Slots[R.Selected].Gear==ECacheGear::Repeater;
        ArmoryFinalStroke &= R.Ammo(ECacheGear::MissilePod)==0 && Fitted(R.PodMount,PodModel);
        UseItem(0,INDEX_NONE);
        ArmoryFinalStroke &= !R.Occupied() && Fitted(R.GunMount,GunModel);
        break;
    case 10:
        ArmoryEmptied=!R.Occupied() && Fitted(R.GunMount,nullptr) && Fitted(R.ScatterMount,nullptr) && Fitted(R.PodMount,nullptr)
            && R.RackMount.IsValid() && R.RackMount->GetStaticMesh()==nullptr && Fitted(R.PrimaryMount,StandardModel);
        PC->SetViewTarget(Car);
        TestCapture(TEXT("empty-rack"));
        break;
    case 11:{
        // Exercise the same presentation event with remote removal delivered
        // first, after the previous stroke has fully expired.
        const auto Restored=Field->RestoredWeaponKicks;
        Field->Discharge(R.Car->GetActorLocation(),R.Car->GetActorForwardVector(),ECircuitDischarge::Repeater,
            {},Venue,R.GunMount.Get(),GunModel);
        ArmoryRecovered=Field->RestoredWeaponKicks==Restored+1 && Fitted(R.GunMount,GunModel);
        break;
    }
    default:{
        ArmoryRecovered &= Fitted(R.GunMount,nullptr) && !R.Occupied();
        auto J=MakeShared<FJsonObject>();
        J->SetBoolField(TEXT("lastShotAndDiscardRecoil"),ArmoryFinalStroke);
        J->SetBoolField(TEXT("lateShotRestoredAndCleared"),ArmoryRecovered);
        J->SetNumberField(TEXT("restoredWeaponKicks"),Field->RestoredWeaponKicks);
        J->SetNumberField(TEXT("unresolvedWeaponKicks"),Field->UnresolvedWeaponKicks);
        J->SetBoolField(TEXT("pickedAndFitted"),ArmoryPicked);
        J->SetBoolField(TEXT("selectionAndDiscard"),ArmorySelected);
        J->SetBoolField(TEXT("depletedRackCleared"),ArmoryEmptied);
        J->SetNumberField(TEXT("visibleWeaponKicks"),Field->VisibleWeaponKicks);
        J->SetNumberField(TEXT("visibleWeaponKinds"),Field->VisibleWeaponKinds);
        J->SetNumberField(TEXT("shots"),R.Shots);
        FString Data;
        auto Writer=TJsonWriterFactory<>::Create(&Data);
        FJsonSerializer::Serialize(J,Writer);
        FFileHelper::SaveStringToFile(Data,*FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Playtests"),RunName,TEXT("armory.json")));
        FPlatformMisc::RequestExit(false);
        break;
    }}
}
