#include "CircuitRoyale.h"
#include "CircuitField.h"
#include "CircuitEquipmentMesh.h"
#include "WheeledVehiclePawn.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

namespace
{
constexpr int32 Charges[]={16,2,5,1};

// Match chassis physics, including simple trunk and boulder hulls. A road
// can slope through the probe volume and is not an obstacle.
FCollisionQueryParams CacheObstacles(const ACircuitField& Field)
{
    FCollisionQueryParams Query(SCENE_QUERY_STAT(CacheClearance),false);
    for(const auto& Surface:Field.Surfaces) if(Surface) Query.AddIgnoredActor(Surface->GetOwner());
    return Query;
}

UStaticMeshComponent* FitMesh(AActor* Owner,UStaticMesh* Mesh,const FVector& Offset)
{
    auto* C=NewObject<UCircuitEquipmentMesh>(Owner);
    C->SetEquipment(Mesh);
    C->SetupAttachment(Owner->GetRootComponent());
    C->SetRelativeLocation(Offset);
    if(Owner->GetNetMode()==NM_ListenServer) C->SetIsReplicated(true);
    Owner->AddInstanceComponent(C);
    C->RegisterComponent();
    return C;
}
}

void ACircuitRoyale::MountStandardGun(FCircuitRig& Rig,int32 GridSeat)
{
    if(GridPlates.IsValidIndex(GridSeat) && GridPlates[GridSeat]){
        auto* Identity=FitMesh(Rig.Car.Get(),GridPlates[GridSeat],FVector::ZeroVector);
        Identity->SetCastShadow(false);
        Identity->SetCullDistance(14500.f);
    }
    // A compact centre gun leaves the two side positions for looted equipment.
    auto* Mount=FitMesh(Rig.Car.Get(),StandardModel,FVector(50,0,151));
    Rig.PrimaryMount=Mount;
    // Reserve a network identity for each hardpoint before the first pickup or shot.
    Rig.GunMount=FitMesh(Rig.Car.Get(),nullptr,FVector(0,-43,160));
    Rig.ScatterMount=FitMesh(Rig.Car.Get(),nullptr,FVector(-55,0,151));
    Rig.PodMount=FitMesh(Rig.Car.Get(),nullptr,FVector(-8,43,160));
}

void ACircuitRoyale::SyncLootMounts(FCircuitRig& R)
{
    // A single mount represents all copies of the same pack. Empty mounts
    // replicate a null mesh and can be reused on the next pickup.
    auto Sync=[&](TWeakObjectPtr<UStaticMeshComponent>& Slot,UStaticMesh* Model,FVector Offset) {
        if(auto* Existing=Cast<UCircuitEquipmentMesh>(Slot.Get())) {
            if(Existing->GetEquipment()!=Model) Existing->SetEquipment(Model);
        } else if(Model) Slot=FitMesh(R.Car.Get(),Model,Offset);
    };
    const bool Gun=R.Ammo(ECacheGear::Repeater)>0;
    const bool Scatter=R.Ammo(ECacheGear::Scatter)>0;
    const bool Pod=R.Ammo(ECacheGear::MissilePod)>0;
    Sync(R.RackMount,Gun || Scatter || Pod ? RackModel.Get() : nullptr,FVector(-4,0,151));
    Sync(R.GunMount,Gun?GunModel.Get():nullptr,FVector(0,-43,160));
    Sync(R.ScatterMount,Scatter?ScatterModel.Get():nullptr,FVector(-55,0,151));
    Sync(R.PodMount,Pod?PodModel.Get():nullptr,FVector(-8,43,160));
}

void ACircuitRoyale::PlaceCache(FVector Spot,ECacheGear Gear,int32 Rounds,bool IsSalvage)
{
    FCircuitCache Cache;
    Cache.Gear=Gear; Cache.Position=Spot; Cache.Rounds=Rounds; Cache.IsSalvage=IsSalvage;
    Cache.Model=FitMesh(Field,CrateModel.Get(),Spot);
    // The mesh pivot is the centre of its bottom plank. Match the local
    // grade without consuming another random number or moving the pickup.
    const FRotator Yaw(0,Rand.FRandRange(-70,70),0);
    FQuat Pose=Yaw.Quaternion();
    FVector GroundX0,GroundX1,GroundY0,GroundY1;
    const FVector2D P(Spot), X(55.,0.), Y(0.,55.);
    if(BareRoad(P-X,GroundX0) && BareRoad(P+X,GroundX1) &&
       BareRoad(P-Y,GroundY0) && BareRoad(P+Y,GroundY1)) {
        const FVector Normal=FVector::CrossProduct(GroundX1-GroundX0,GroundY1-GroundY0).GetSafeNormal();
        const double MeanZ=(GroundX0.Z+GroundX1.Z+GroundY0.Z+GroundY1.Z)*.25;
        // Leave bridge seams, abrupt ledges and airborne wreck drops alone.
        if(Normal.Z>.70 && FMath::Abs(MeanZ-Spot.Z)<12.)
            Pose=FRotationMatrix::MakeFromZX(Normal,Yaw.Vector()).ToQuat();
    }
    Cache.Model->SetWorldRotation(Pose);
    Caches.Add(Cache);
}

bool ACircuitRoyale::CacheClear(const FVector& Ground) const
{
    // A box may fit beside a rock even when the buggy cannot collect it.
    return !GetWorld()->OverlapAnyTestByObjectType(Ground+FVector(0,0,110),FQuat::Identity,
        FCollisionObjectQueryParams(ECC_WorldStatic),FCollisionShape::MakeBox(FVector(155,155,110)),CacheObstacles(*Field));
}

void ACircuitRoyale::PopulateCaches()
{
    const auto Obstacles=CacheObstacles(*Field);
    for(int32 I=0;I<Rigs.Num();++I)
    {
        const auto& R=Rigs[I];
        const FVector2D Center(R.Position()), Forward(R.Car->GetActorForwardVector().GetSafeNormal2D());
        for(int32 Lane=0;Lane<2;++Lane)
        {
            for(int32 Attempt=0;Attempt<20;++Attempt)
            {
                const float Angle=Attempt==0 ? 0.f : (Attempt%2 ? 1.f:-1.f)*((Attempt+1)/2)*8.f;
                const float Dist=Lane?1550.f:720.f;
                FVector2D XY=Center+Forward.GetRotated(Angle+(Lane?(I%2?15.f:-15.f):0.f))*Dist;
                FVector Ground;
                if(!BareRoad(XY,Ground)) continue;
                if(Caches.ContainsByPredicate([&](const FCircuitCache& C){return FVector::DistSquared2D(C.Position,Ground)<FMath::Square(410.f);})) continue;
                // A clear endpoint alone can leave the opening pickup behind a trunk.
                if(GetWorld()->SweepTestByObjectType(R.Position(),Ground+FVector(0,0,115),FQuat::Identity,
                    FCollisionObjectQueryParams(ECC_WorldStatic),FCollisionShape::MakeSphere(145.f),Obstacles)) continue;
                PlaceCache(Ground,ECacheGear::Repeater,0,false);
                break;
            }
        }
    }
    TArray<AActor*> Stops;
    UGameplayStatics::GetAllActorsWithTag(this,TEXT("DistrictDepot"),Stops);
    // Move about a third of the roadside stock every match. The total stays the
    // same, so a memorised loot route is never complete and never worthless.
    TArray<FCircuitRoadSpot> Roads;
    if(!AuthoredStart()) FCircuitRoadPlanner::SampleRoads(Venue,1100.,Roads);
    for(AActor* Stop:Stops){
        if(!Roads.IsEmpty() && Rand.FRand()<.34f) {
            bool Moved=false;
            for(int32 Try=0;Try<14 && !Moved;++Try) {
                const auto& Road=Roads[Rand.RandRange(0,Roads.Num()-1)];
                const FVector2D XY=Road.At+FVector2D(-Road.Along.Y,Road.Along.X)*Rand.FRandRange(-1.f,1.f)*(Venue<4?900.f:Venue==6?330.f:280.f);
                FVector Ground;
                if(XY.Size()>OpeningRadius()*.93 || !BareRoad(XY,Ground) || !CacheClear(Ground)) continue;
                if(Caches.ContainsByPredicate([&](const FCircuitCache& C){return FVector::DistSquared2D(C.Position,Ground)<FMath::Square(3200.f);})) continue;
                // Skip banks beside mountain roads that a buggy cannot climb squarely.
                FVector Edge;
                bool Level=true;
                for(int32 Side=0;Side<4 && Level;++Side)
                    Level=BareRoad(XY+FVector2D(150,0).GetRotated(Side*90.),Edge) && FMath::Abs(Edge.Z-Ground.Z)<75.;
                if(!Level) continue;
                PlaceCache(Ground,ECacheGear::Repeater,0,false);
                Caches.Last().AtDepot=true;
                ++DepotCount;++MovedDepots;
                Moved=true;
            }
            if(Moved) continue;
        }
        const FVector Anchor=Stop->GetActorLocation();
        // Keep surveyed stops exactly where authored unless blocked. Search
        // two nearby rings without advancing the seeded loot sequence.
        for(int Attempt=0;Attempt<=16;++Attempt) {
            FVector Ground=Anchor;
            if(Attempt || !Stop->ActorHasTag(TEXT("SurveyedDepot"))) {
                const int Ring=(Attempt+7)/8;
                const FVector2D Offset=FVector2D(350.*Ring,0.).GetRotated(45.*Attempt);
                if(!BareRoad(FVector2D(Anchor)+Offset,Ground)) continue;
            }
            if(!CacheClear(Ground)) continue;
            PlaceCache(Ground,ECacheGear::Repeater,0,false);
            Caches.Last().AtDepot=true;
            ++DepotCount;
            break;
        }
    }
}

int32 ACircuitRoyale::DesiredCache(int32 Id) const
{
    const auto& R=Rigs[Id];
    const int Count=R.Occupied();
    if(Count==R.SlotCount) return INDEX_NONE;
    const bool Fighting=Rigs.IsValidIndex(R.Target) && FVector::DistSquared2D(R.Position(),Rigs[R.Target].Position())<FMath::Square(4300.);
    double Limit=Count==0?11500.:Fighting?1500.:5700.;
    if(SupplySite!=INDEX_NONE && Count>0 && FVector2D::Distance(FVector2D(R.Position()),Destination)>10000)
        Limit=FMath::Min(Limit,1900.);
    int Best=INDEX_NONE;
    for(int I=0;I<Caches.Num();++I) {
        const auto& C=Caches[I];
        if(!C.Available || (I==R.AvoidedCache && Clock<R.AvoidCacheUntil) ||
           FVector2D::DistSquared(FVector2D(C.Position),Zone.Center)>FMath::Square(FMath::Max(0.f,Zone.Radius-180.f))) continue;
        const auto Delta=C.Position-R.Position();
        const double Cost=Delta.Size2D()+(1.-FVector::DotProduct(R.Car->GetActorForwardVector().GetSafeNormal2D(),Delta.GetSafeNormal2D()))*425.;
        if(Cost<Limit){Best=I;Limit=Cost;}
    }
    return Best;
}

void ACircuitRoyale::CheckPickups(int32 Id)
{
    auto& R=Rigs[Id];
    if(!R.Alive()) return;
    const FVector Velocity=R.Car->GetVelocity();
    const FVector Here=R.Position();
    // Accept a crawl and the final swept step of a car brought to a stop
    // this frame. Standing still over a respawn is not another impact.
    if(Velocity.SizeSquared2D()<FMath::Square(5.) && FVector::DistSquared2D(Here,R.LastPosition)<1.) return;
    const auto Rotation=FRotator(0,R.Car->GetActorRotation().Yaw,0);
    const FBox Hull(FVector(-237,-148,-100),FVector(237,148,150));
    bool Collected=false;
    for(auto& C:Caches) {
        if(!C.Available) continue;
        const FVector Mid=C.Position+FVector(0,0,65);
        const auto From=Rotation.UnrotateVector(R.LastPosition-Mid), To=Rotation.UnrotateVector(Here-Mid);
        if(!Hull.IsInsideOrOn(To) && !FMath::LineBoxIntersection(Hull,From,To,To-From)) continue;

        // Claim before checking the rack. Multiple drivers can cross a
        // supply in a single frame and one sweep can cross several boxes.
        C.Available=false;
        if(C.IsSalvage) ++R.SalvageBreaks;
        else C.ReadyAt=Clock+30.f;
        if(auto* Box=C.Model.Get()) {
            Box->SetVisibility(false);
            if(C.IsSalvage) Box->DestroyComponent();
        }
        Field->CrateImpact(C.Position,Velocity);
        if(C.AtDepot) ++R.DepotBoxes;
        if(C.AtRally) ++R.RallyBoxesBroken;
        ++R.BoxesBroken;
        const float Refill=C.IsSalvage ? 0.f : R.AddBoost(15.f);
        R.BoostFromLoot+=Refill;
        const int Slot=R.FirstEmpty();
        if(Slot==INDEX_NONE) {
            ++R.FullRackBreaks;
            // Do not replace the pickup notice when the first box in
            // this same pass supplied the last free slot.
            if(!Collected) {
                R.LootFlashUntil=Clock+1.45f;
                const int Points=FMath::RoundToInt(Refill);
                R.LootMessage=Points>0 ? FString::Printf(TEXT("Rack full   +%d boost"),Points) : FString(TEXT("Crate broken   Rack full"));
            }
            continue;
        }
        Collected=true;
        const int Roll=C.IsSalvage ? 0 : Rand.RandRange(0,99);
        const auto Kind=C.IsSalvage ? C.Gear : Roll<39 ? ECacheGear::Repeater : Roll<65 ? ECacheGear::MissilePod : Roll<86 ? ECacheGear::Scatter : ECacheGear::Repair;
        const int Amount=C.IsSalvage ? C.Rounds : Charges[int(Kind)];
        if(!R.Occupied() || !R.Slots[R.Selected].Charges) R.Selected=Slot;
        R.Slots[Slot]={Kind,Amount};
        R.PeakSlots=FMath::Max(R.PeakSlots,R.Occupied());R.Granted[int(Kind)]+=Amount;
        if(Kind==ECacheGear::Repeater){++R.GunPickups;R.GunReceived+=Amount;}
        if(Kind==ECacheGear::MissilePod){++R.PodPickups;R.MissilesReceived+=Amount;}
        if(Kind!=ECacheGear::Repair) SyncLootMounts(R);
        if(C.IsSalvage) ++R.Salvaged;
        R.LootFlashUntil=Clock+2.f;
        R.LootMessage=FString::Printf(TEXT("Slot %d    %s   ×%d"),Slot+1,ItemName(Kind),Amount);
        PlayRackCue(Id);
        if(!Id && IsPlaytest() && !TookLoadoutShot && R.Occupied()>=2){TestCapture(TEXT("loadout"));TookLoadoutShot=true;}
    }
}

void ACircuitRoyale::DropLoadout(int32 Id)
{
    auto& R=Rigs[Id];
    R.GunLeftAtKO=R.Ammo(ECacheGear::Repeater);
    R.MissilesLeftAtKO=R.Ammo(ECacheGear::MissilePod);
    for(int I=0;I<R.SlotCount;++I) {
        auto& Slot=R.Slots[I];
        if(!Slot.Charges) continue;
        FVector Ground;bool Found=false;
        for(int Attempt=0;Attempt<16;++Attempt) {
            const double A=I*2*PI/3+Attempt*2.4;
            if(BareRoad(FVector2D(R.Position())+FVector2D(FMath::Cos(A),FMath::Sin(A))*(330+Attempt*45),Ground)
               && CacheClear(Ground)){Found=true;break;}
        }
        if(!Found) {
            double Nearest=DBL_MAX;
            for(const auto& Cache:Caches) {
                if(Cache.IsSalvage) continue;
                const double D=FVector::DistSquared2D(Cache.Position,R.Position());
                if(D<Nearest){Nearest=D; Ground=Cache.Position; Found=true;}
            }
        }
        if(Found){PlaceCache(Ground,Slot.Gear,Slot.Charges,true);++WreckDrops;}
        R.Dropped[int(Slot.Gear)]+=Slot.Charges;Slot.Charges=0;
    }
}

void ACircuitRoyale::LaunchMissile(int32 Id,int32 Aim)
{
    auto& R=Rigs[Id];
    if(!R.Alive() || !R.PodMount.IsValid() || R.Ammo(ECacheGear::MissilePod)==0 || R.MissileReady>Clock) return;
    FCircuitMissile M;
    M.Owner=Id; M.Target=Aim; M.Life=3.5f;
    M.Position=R.PodMount->GetSocketLocation(R.MissilesLaunched%2 ? TEXT("MuzzleB") : TEXT("Muzzle"));
    M.Direction=R.Car->GetActorForwardVector().GetSafeNormal();
    if(Rigs.IsValidIndex(Aim) && Rigs[Aim].Alive())
        M.Direction=(Rigs[Aim].Position()+FVector(0,0,75)-M.Position).GetSafeNormal();
    M.Model=FitMesh(Field,RocketModel,M.Position); M.Model->SetRelativeRotation(M.Direction.Rotation());
    Missiles.Add(M);
    ++R.MissilesLaunched; ++R.Shots;R.NoiseAt=Clock;R.NoisePoint=R.Position();
    R.MissileReady=Clock+1.65f;
    Field->Discharge(M.Position,M.Direction,ECircuitDischarge::Missile,{},Venue,R.PodMount.Get(),PodModel);
}

void ACircuitRoyale::TickArmory(float Dt)
{
    for(auto& C:Caches)
    {
        if(C.Available || C.IsSalvage || Clock<C.ReadyAt || !C.Model.IsValid()) continue;
        // Don't materialize a new box inside an active car.
        if(Rigs.ContainsByPredicate([&](const FCircuitRig& Car) {
            return Car.Alive() && FVector::DistSquared(Car.Position(),C.Position)<FMath::Square(315.);
        })) {
            C.ReadyAt=Clock+.5f;
            continue;
        }
        C.Available=true;
        C.Model->SetVisibility(true);
        ++CachesReopened;
    }
    FCollisionQueryParams Cover(SCENE_QUERY_STAT(CircuitMissileCover),true);
    for(int32 I=Missiles.Num()-1;I>=0;--I)
    {
        auto& M=Missiles[I];
        const FVector Start=M.Position;
        if(Rigs.IsValidIndex(M.Target) && Rigs[M.Target].Alive())
        {
            const FVector Goal=Rigs[M.Target].Position()+FVector(0,0,75);
            const FVector Desired=(Goal-Start).GetSafeNormal();
            if(FVector::DotProduct(M.Direction,Desired)>.28 && !GetWorld()->LineTraceTestByObjectType(Start,Goal,FCollisionObjectQueryParams(ECC_WorldStatic),Cover))
                M.Direction=FMath::VInterpNormalRotationTo(M.Direction,Desired,Dt,65);
            else M.Target=INDEX_NONE;
        }
        FVector End=Start+M.Direction*(3600*FMath::Min(Dt,M.Life));
        FHitResult Wall;
        bool WorldHit=GetWorld()->SweepSingleByObjectType(Wall,Start,End,FQuat::Identity,FCollisionObjectQueryParams(ECC_WorldStatic),FCollisionShape::MakeSphere(10),Cover);
        if(WorldHit) End=Wall.Location;
        double Nearest=FVector::Distance(Start,End);
        int32 Direct=INDEX_NONE;
        for(int32 J=0;J<Rigs.Num();++J)
        {
            if(J==M.Owner || !Rigs[J].Alive()) continue;
            const FVector Offset=Rigs[J].Position()+FVector(0,0,75)-Start;
            double Along=FVector::DotProduct(Offset,M.Direction);
            double Side=(Offset-M.Direction*Along).SizeSquared();
            if(Side>12100 || Along+110<0) continue;
            const double Entry=FMath::Max(0.,Along-FMath::Sqrt(12100.-Side));
            if(Entry<=Nearest){Nearest=Entry; Direct=J;}
        }
        M.Position=Start+M.Direction*Nearest;
        M.Model->SetWorldLocationAndRotation(M.Position,M.Direction.Rotation());
        if(Clock>=M.TrailAt)
        {
            Field->RocketTrail(M.Position-M.Direction*155,M.Position-M.Direction*27);
            M.TrailAt=Clock+.09f;
        }
        M.Life-=Dt;
        if(!TookMissileShot && M.Owner==0 && IsPlaytest() && (M.Life<=3.38f || WorldHit || Direct!=INDEX_NONE))
        { TestCapture(TEXT("launch")); TookMissileShot=true; }
        if(WorldHit || Direct!=INDEX_NONE)
        {
            if(WorldHit && Direct==INDEX_NONE) ++MissileCoverImpacts;
            FVector Center=M.Position-M.Direction*12;
            if(WorldHit && Direct==INDEX_NONE) Center=Wall.ImpactPoint+Wall.ImpactNormal*14;
            Field->Burst(Center,false);
            bool Scored=false;
            for(int32 J=0;J<Rigs.Num() && TeamsAlive>1;++J)
            {
                if(Allied(M.Owner,J) || !Rigs[J].Alive()) continue;
                const FVector Body=Rigs[J].Position()+FVector(0,0,75);
                const float D=FVector::Distance(Body,Center);
                if(J!=Direct && (D>490 || GetWorld()->LineTraceTestByObjectType(Center,Body,FCollisionObjectQueryParams(ECC_WorldStatic),Cover))) continue;
                const FVector Incoming=J==Direct ? -M.Direction : Center-Body;
                Hurt(J,J==Direct?42.f:FMath::Lerp(32.f,6.f,FMath::Clamp(D/490,0.f,1.f)),M.Owner,ECircuitDamageCause::Missile,Incoming);
                Scored=true;
            }
            if(Scored){auto& Shooter=Rigs[M.Owner]; ++Shooter.MissileHits; ++Shooter.Hits; Shooter.LastConfirm=Clock;}
            M.Life=0;
        }
        if(M.Life<=0){M.Model->DestroyComponent(); Missiles.RemoveAtSwap(I);}
    }
}

void ACircuitRoyale::ClearMissiles()
{
    for(auto& M:Missiles) if(M.Model.IsValid()) M.Model->DestroyComponent();
    Missiles.Reset();
}
