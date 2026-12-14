#include "CircuitRoyale.h"
#include "CircuitField.h"
#include "ChaosWheeledVehicleMovementComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonSerializer.h"
#include "WheeledVehiclePawn.h"

namespace
{
struct FLootTrial { const TCHAR* Label; int32 Filled, Victim; };
constexpr FLootTrial LootTrials[]={
    {TEXT("empty"),0,INDEX_NONE},
    {TEXT("full"),3,INDEX_NONE},
    {TEXT("last-slot"),2,INDEX_NONE},
    {TEXT("wreck-full"),3,2},
    {TEXT("wreck-open"),2,3}
};

FString LootSignature(const FCircuitRig& Rig)
{
    FString Result;
    for(const auto& Item:Rig.Slots)
        Result+=FString::Printf(TEXT("%d/%d "),int32(Item.Gear),Item.Charges);
    return Result.TrimEnd();
}
}

// An actual rolling chassis passes the boxes and the former position of an
// eliminated rival. Never reset its speed after launch to mask a blocking hit.
void ACircuitRoyale::TickLootCheck(float Dt)
{
    if(HandlingCase>=UE_ARRAY_COUNT(LootTrials))
    {
        if(!PendingCaptures.IsEmpty()) return;
        const auto Output=MakeShared<FJsonObject>();
        Output->SetArrayField(TEXT("trials"),HandlingTrials);
        Output->SetNumberField(TEXT("wreckDrops"),WreckDrops);
        const FString Dir=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Playtests"),RunName);
        IFileManager::Get().MakeDirectory(*Dir,true);
        FString Json;
        FJsonSerializer::Serialize(Output,TJsonWriterFactory<>::Create(&Json));
        FFileHelper::SaveStringToFile(Json,*FPaths::Combine(Dir,TEXT("loot.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
        FPlatformMisc::RequestExit(false);
        return;
    }

    const auto& Trial=LootTrials[HandlingCase];
    const bool Wreck=Trial.Victim!=INDEX_NONE;
    auto& R=Rigs[0];
    auto* Car=R.Car.Get();
    auto* Move=CastChecked<UChaosWheeledVehicleMovementComponent>(Car->GetVehicleMovementComponent());
    const FVector2D Axis=FVector2D(-65100,-41000).GetSafeNormal();
    const FVector2D Right(-Axis.Y,Axis.X);
    const FVector2D OriginXY=FVector2D(4500,-3500)+Axis*12500.;
    const FVector Heading(Axis,0.);
    if(HandlingAge==0.f)
    {
        // Remove random map pickups so an unrelated cache cannot satisfy a trial.
        for(auto& C:Caches) if(C.Model.IsValid()) C.Model->DestroyComponent();
        Caches.Reset();
        const auto Park=[&](AWheeledVehiclePawn* Pawn,const FVector2D& XY)
        {
            FVector Ground;
            if(!BareRoad(XY,Ground)) return false;
            Pawn->SetActorLocationAndRotation(Ground+FVector(0,0,80),Heading.Rotation(),false,nullptr,ETeleportType::TeleportPhysics);
            Pawn->GetMesh()->SetPhysicsLinearVelocity(FVector::ZeroVector);
            Pawn->GetMesh()->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
            Pawn->GetVehicleMovementComponent()->SetHandbrakeInput(true);
            return true;
        };
        if(Venue!=2 || !Park(Car,OriginXY)) {FPlatformMisc::RequestExitWithStatus(false,2);return;}
        Move->SetUseAutomaticGears(true);
        Move->SetTargetGear(1,true);
        R.LastPosition=R.Position();
        R.RecentContacts.Reset();
        R.BoxesBroken=R.FullRackBreaks=R.SalvageBreaks=R.Salvaged=0;
        R.BoostFromLoot=0;
        R.BoostCharge=50;
        R.LootFlashUntil=0;
        for(auto& Slot:R.Slots) Slot={};
        for(auto& Grant:R.Granted) Grant=0;
        if(Trial.Filled>=2) {
            R.Slots[0]={ECacheGear::Scatter,3};
            R.Slots[1]={ECacheGear::Repair,1};
        }
        if(Trial.Filled==3) R.Slots[2]={ECacheGear::MissilePod,2};
        R.Selected=Trial.Filled?1:0;
        SyncLootMounts(R);
        if(Wreck)
        {
            // The first drop starts 330 cm east. Both the wreck and its
            // naturally placed drop intersect this straight-line pass.
            auto& Other=Rigs[Trial.Victim];
            if(!Park(Other.Car.Get(),OriginXY+Axis*1540.-Right*88.))
                {FPlatformMisc::RequestExitWithStatus(false,3);return;}
            Other.Slots[0]={ECacheGear::Repeater,7};
            SyncLootMounts(Other);
        }
        else
        {
            const auto Box=[&](double Along,double Side)
            {
                FVector Ground;
                if(BareRoad(OriginXY+Axis*Along+Right*Side,Ground))
                    PlaceCache(Ground,ECacheGear::Repeater,0,false);
            };
            if(Trial.Filled==2) { Box(1320,-76); Box(1320,76); }
            else { Box(1050,0); if(Trial.Filled==3) Box(1730,0); }
        }
        auto Record=MakeShared<FJsonObject>();
        Record->SetStringField(TEXT("case"),Trial.Label);
        Record->SetStringField(TEXT("before"),LootSignature(R));
        Record->SetNumberField(TEXT("effectsAtStart"),Field->RenderedCrates);
        Record->SetNumberField(TEXT("minSpeedKmh"),1000.);
        HandlingTrials.Add(MakeShared<FJsonValueObject>(Record));
    }

    auto Row=HandlingTrials.Last()->AsObject();
    const float Prev=HandlingAge;
    HandlingAge+=Dt;
    Clock+=Dt;
    const auto Crossed=[&](float T){return Prev<T && HandlingAge>=T;};
    if(Wreck && Crossed(.50f))
    {
        Hurt(Trial.Victim,100.f,INDEX_NONE,ECircuitDamageCause::Wall);
        const auto& Other=Rigs[Trial.Victim];
        Row->SetBoolField(TEXT("wreckCleared"),!Other.Alive() && (!Other.Car.IsValid() ||
            (Other.Car->IsHidden() && !Other.Car->GetActorEnableCollision() &&
             Other.Car->GetMesh()->GetCollisionEnabled()==ECollisionEnabled::NoCollision &&
             !Other.Car->GetVehicleMovementComponent()->IsActive())));
    }
    if(Crossed(.75f))
    {
        int32 Visible=0;
        for(const auto& C:Caches)
            if(C.Available && C.Model.IsValid() && C.Model->IsVisible() &&
               C.Model->GetCollisionEnabled()==ECollisionEnabled::NoCollision) ++Visible;
        Row->SetNumberField(TEXT("visibleBefore"),Visible);
        Car->GetMesh()->SetPhysicsLinearVelocity(Heading*1100.);
    }
    SetTestKey(EKeys::W,HandlingAge>=.75f);
    Move->SetHandbrakeInput(HandlingAge<.75f);
    Move->SetSteeringInput(0.f);
    R.ApproachVelocity=Car->GetVelocity();
    TickArmory(Dt);
    CheckPickups(0);
    R.LastPosition=R.Position();
    const double Along=FVector2D::DotProduct(FVector2D(R.LastPosition)-OriginXY,Axis);
    if(Along>550 && Along<2200)
        Row->SetNumberField(TEXT("minSpeedKmh"),FMath::Min(Row->GetNumberField(TEXT("minSpeedKmh")),FVector::DotProduct(Car->GetVelocity(),Heading)*.036));
    if(R.BoxesBroken>0 && FirstContactAt<0.f) FirstContactAt=HandlingAge;
    if(FirstContactAt>=0.f && Crossed(FirstContactAt+.16f)) TestCapture(Trial.Label);
    if(HandlingAge<3.25f || !PendingCaptures.IsEmpty()) return;

    SetTestKey(EKeys::W,false);
    int32 Hidden=0,GrantedTotal=0;
    for(const auto& C:Caches)
        if(!C.Available && (!C.Model.IsValid() || !C.Model->IsVisible())) ++Hidden;
    for(int32 Grant:R.Granted) GrantedTotal+=Grant;
    Row->SetNumberField(TEXT("hiddenAfter"),Hidden);
    Row->SetNumberField(TEXT("boxes"),R.BoxesBroken);
    Row->SetNumberField(TEXT("effects"),Field->RenderedCrates-Row->GetNumberField(TEXT("effectsAtStart")));
    Row->SetNumberField(TEXT("fullBreaks"),R.FullRackBreaks);
    Row->SetNumberField(TEXT("salvageBreaks"),R.SalvageBreaks);
    Row->SetNumberField(TEXT("salvaged"),R.Salvaged);
    Row->SetNumberField(TEXT("granted"),GrantedTotal);
    Row->SetNumberField(TEXT("slots"),R.Occupied());
    Row->SetStringField(TEXT("after"),LootSignature(R));
    Row->SetNumberField(TEXT("selected"),R.Selected);
    Row->SetNumberField(TEXT("lootBoost"),R.BoostFromLoot);
    Row->SetNumberField(TEXT("forwardMetres"),Along*.01);
    Row->SetNumberField(TEXT("hull"),R.Hull);
    // After recording the pass, park over a broken crate as it comes due.
    // The restock must wait until the driver has cleared the site.
    if(!Trial.Filled && Caches.Num()==1)
    {
        const FVector EndPoint=R.Position();
        auto& C=Caches[0];
        Car->SetActorLocation(C.Position+FVector(0,0,80),false,nullptr,ETeleportType::TeleportPhysics);
        Clock+=31.f;
        TickArmory(0.f);
        Row->SetBoolField(TEXT("deferredUnderCar"),!C.Available && C.Model.IsValid() &&
            !C.Model->IsVisible() && C.ReadyAt>Clock);
        Car->SetActorLocation(EndPoint,false,nullptr,ETeleportType::TeleportPhysics);
        Clock+=.55f;
    }
    else Clock+=31.f;
    TickArmory(0.f);
    int32 Restored=0;
    for(const auto& C:Caches) if(C.Available && C.Model.IsValid() && C.Model->IsVisible()) ++Restored;
    Row->SetNumberField(TEXT("restocked"),Restored);
    FirstContactAt=-1.f;
    HandlingAge=0.f;
    ++HandlingCase;
}
