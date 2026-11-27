#include "CircuitRoyale.h"
#include "CircuitField.h"
#include "Components/StaticMeshComponent.h"
#include "WheeledVehiclePawn.h"
#include "ChaosVehicleMovementComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerInput.h"

namespace
{
struct FCircuitBotPace
{
    float ThinkMin=.09f, ThinkMax=.15f;
    float AimSettle=.28f, AimCone=23.f, TriggerRange=6900.f;
    float MemoryScale=1.f, PursuitSpeedScale=1.f;
    float PursuitLeadSeconds=0.f, StormReserveSeconds=0.f;
    bool PrioritizeArmedPursuit=false;
};

const FCircuitBotPace& PaceFor(ECircuitBotDifficulty Difficulty)
{
    static constexpr FCircuitBotPace Easy {
        .ThinkMin=.18f, .ThinkMax=.25f, .AimSettle=.82f, .AimCone=16.f, .TriggerRange=4900.f,
        .MemoryScale=.6f, .PursuitSpeedScale=.9f
    };
    static constexpr FCircuitBotPace Medium {};
    static constexpr FCircuitBotPace Hard {
        .ThinkMin=.065f, .ThinkMax=.10f, .AimSettle=.14f,
        .MemoryScale=1.4f, .PursuitSpeedScale=1.08f, .PursuitLeadSeconds=.55f,
        .StormReserveSeconds=5.f, .PrioritizeArmedPursuit=true
    };
    switch(Difficulty) {
        case ECircuitBotDifficulty::Easy: return Easy;
        case ECircuitBotDifficulty::Hard: return Hard;
        default: return Medium;
    }
}
}

int32 ACircuitRoyale::PerceiveRival(int32 Id,FVector Pos,FVector Fwd)
{
    auto& Observer=Rigs[Id];
    int32 Visible=INDEX_NONE;double Best=DBL_MAX;
    for(int32 Other=0;Other<Rigs.Num();++Other) {
        const auto& Subject=Rigs[Other];
        if(Allied(Id,Other) || !Subject.Alive()) continue;
        // A sound is a single observation of the firing point. Moving behind a ridge
        // after firing must not drag another driver's search target along with you.
        if(Subject.NoiseAt>Observer.HeardAt && Clock-Subject.NoiseAt<1.0f &&
           FVector::DistSquared2D(Pos,Subject.NoisePoint)<FMath::Square(11000.)) {
            Observer.HeardAt=Subject.NoiseAt;
            Observer.SearchPoint=FVector(FMath::GridSnap(Subject.NoisePoint.X,900.),FMath::GridSnap(Subject.NoisePoint.Y,900.),Pos.Z);
        }
        const FVector Delta=Subject.Position()-Pos;
        const double Range=Delta.Size2D();
        if(Range>22000. || (Range>1800. && FVector::DotProduct(Fwd,Delta.GetSafeNormal2D())<.10)) continue;
        const double Score=Range*(Observer.Target==Other?.83:1.);
        if(Score>=Best) continue;
        if(!ClearShot(Id,Other)){++Observer.CoverRejections;continue;}
        Best=Score;Visible=Other;
    }
    if(Visible!=INDEX_NONE) {
        Observer.LastSeenPoint=Rigs[Visible].Position();Observer.LastSeenAt=Clock;
        if(Observer.Target!=Visible) ++Observer.SeenTargets;
    }
    return Visible;
}

void ACircuitRoyale::Drive(int32 Id,float Dt)
{
    auto& R=Rigs[Id];
    if(R.ThinkAt>Clock) return;
    // The automated driver operates the human input path; opponent settings apply to bot seats.
    const auto& Pace=PaceFor(Id==0 ? ECircuitBotDifficulty::Medium : GetActiveBotDifficulty());
    const float ThinkDelay=Rand.FRandRange(Pace.ThinkMin,Pace.ThinkMax);
    R.ThinkAt=Clock+ThinkDelay;
    const bool MeasureBot=Id!=0 && IsPlaytest();
    if(MeasureBot) { ++R.BotDecisions; R.BotDecisionSeconds+=ThinkDelay; }
    auto* Car=R.Car.Get();
    auto* Move=Car->GetVehicleMovementComponent();
    FVector Pos=R.Position(), Fwd=Car->GetActorForwardVector().GetSafeNormal2D();
    const FVector Right(-Fwd.Y,Fwd.X,0);
    const float Speed=FMath::Abs(Move->GetForwardSpeed());
    int Ally=INDEX_NONE;
    double AllyRange=DBL_MAX;
    for(int J=0;J<Rigs.Num();++J) {
        if(J==Id || !Allied(Id,J) || !Rigs[J].Alive()) continue;
        const double Gap=FVector::Dist2D(Pos,Rigs[J].Position());
        if(Gap<AllyRange){Ally=J;AllyRange=Gap;}
    }
    const int32 Enemy=PerceiveRival(Id,Pos,Fwd);
    R.Target=Enemy;
    // On mountain roads the next circle can be a switchback away. Estimate escape
    // from the route length and leave room for braking and the last turn.
    const float Beyond=FVector2D::Distance(FVector2D(Pos),Zone.Forecast)-FMath::Max(0.f,Zone.NextRadius-850);
    float TravelTime=FMath::Max(0.f,Beyond)/1750.f+3.f;
    if(SupplySite!=INDEX_NONE && Beyond>0) {
        const double Direct=FVector2D::Distance(FVector2D(Pos),Destination);
        const double Road=R.RoutePlanner.Route(Venue,FVector2D(Pos),Destination).Metres*100.;
        const double Detour=FMath::Clamp(Road/FMath::Max(1.,Direct),1.,2.5);
        TravelTime=Beyond*Detour/1250.+8.;
    }
    const bool RotateToRally=Zone.DuelIn>=0.f && Enemy==INDEX_NONE &&
        FVector2D::DistSquared(FVector2D(Pos),Destination)>FMath::Square(8000.);
    const bool Retreat=RotateToRally || Outside(Id) || (Beyond>0 && (Zone.Seconds<TravelTime+Pace.StormReserveSeconds || (Zone.Closing && R.Hull<36)));
    const auto Shelter=SupplySite!=INDEX_NONE?Destination:Venue>=6 ?
        FCircuitRoadPlanner::SafeRoadPoint(Venue,FVector2D(Pos),Zone.Forecast,Zone.NextRadius) : Zone.Forecast;
    FVector Goal(Shelter,Pos.Z);
    if(!Retreat && Enemy==INDEX_NONE) {
        if(Clock-R.LastSeenAt<3.5f*Pace.MemoryScale && R.LastSeenAt>=R.HeardAt) {
            Goal=R.LastSeenPoint;++R.MemoryDecisions;
        } else if(Clock-R.HeardAt<2.5f*Pace.MemoryScale) {
            Goal=R.SearchPoint;++R.HeardDecisions;
        } else if(Ally!=INDEX_NONE && AllyRange<14000 && Clock-Rigs[Ally].LastSeenAt<2.f) {
            Goal=Rigs[Ally].LastSeenPoint;++R.MemoryDecisions;
        }
    }
    bool HoldAttack=false;
    if(!Retreat && Enemy!=INDEX_NONE)
    {
        FVector To=Rigs[Enemy].Position()-Pos;
        float D=To.Size2D();
        FVector Tangent=FVector(-To.Y,To.X,0).GetSafeNormal()*R.PreferSide;
        Goal=Rigs[Enemy].Position()+Tangent*FMath::Clamp(1800.f-D*.12f,450.f,1600.f);
        if(Pace.PursuitLeadSeconds>0.f) {
            const FVector Velocity=Rigs[Enemy].Car->GetVelocity();
            const float Lead=FMath::Min(Pace.PursuitLeadSeconds,D/7000.f);
            Goal+=FVector(Velocity.X,Velocity.Y,0).GetClampedToMaxSize(3600.f)*Lead;
        }
        if(Pace.PrioritizeArmedPursuit && D<4300.f) {
            HoldAttack=R.Ammo(ECacheGear::Repeater)+R.Ammo(ECacheGear::Scatter)+R.Ammo(ECacheGear::MissilePod)>0;
        }
    }
    if(!Retreat && Ally!=INDEX_NONE && AllyRange>4200 && (Enemy==INDEX_NONE || (AllyRange<15000 && R.Hull<40))) {
        const FVector Offset=Rigs[Ally].Car->GetActorRightVector()*(R.PreferSide*(650+Id*83));
        Goal=Rigs[Ally].Position()+Offset;
        // Two isolated wingmates need one leader to keep advancing toward the safe area.
        if(Enemy==INDEX_NONE && (Id<Ally || (Mountain() && AllyRange>17000))) Goal=FVector(Shelter,Pos.Z);
    }
    if(!Retreat && !HoldAttack)
    {
        const int32 Loot=DesiredCache(Id);
        if(Loot!=INDEX_NONE) Goal=Caches[Loot].Position;
    }
    bool FollowingOrder=false;
    const int32 RallySite=SquadOrderFor(Id);
    if(!Retreat && Enemy==INDEX_NONE && Sites.IsValidIndex(RallySite) && SquadOrders.FindChecked(R.Team).Caller!=Id) {
        const auto& Rally=Sites[RallySite].Position;
        if(FVector2D::Distance(FVector2D(Rally),Zone.Center)<Zone.Radius &&
           FVector::DistSquared2D(Pos,Rally)>FMath::Square(4500.)) {
            Goal=Rally;
            FollowingOrder=true;
            ++WingmanRouteDecisions;
        }
    }
    FVector2D AimPoint;
    FVector Desired=(Goal-Pos).GetSafeNormal2D();
    if(Venue>=4 && R.DistanceDriven<1550.f && Clock<3.f && FVector2D::DistSquared(FVector2D(Pos),R.StartExit)>22500.) {
        Desired=FVector(R.StartExit-FVector2D(Pos),0).GetSafeNormal2D();
        ++R.RoutedDecisions;
    } else if((Venue>=4 || FollowingOrder) && R.RoutePlanner.DrivingAim(Venue,FVector2D(Pos),FVector2D(Goal),Speed,AimPoint)) {
        Desired=FVector(AimPoint-FVector2D(Pos),0).GetSafeNormal2D();
        ++R.RoutedDecisions;
    }
    if(Desired.IsNearlyZero()) Desired=Fwd;
    const float Look=FMath::Clamp(680+Speed*.95f,780.f,2600.f);
    // Rank short, drivable headings on a fan. Traces use the same canyon collision as the tires.
    const FVector Origin=Pos+FVector(0,0,98);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(CircuitSteering),true,Car);
    // The roadway itself is drivable. A horizontal chassis probe otherwise mistakes uphill
    // road surfaces for walls. Prop, vehicle and perimeter avoidance still apply.
    if(Field) for(const auto& Surface:Field->Surfaces) Query.AddIgnoredActor(Surface->GetOwner());
    float BestRoute=-1.e8f,ForwardClear=1.f; FVector Direction=Fwd;
    for(float Angle : {0.f,24.f,-24.f,52.f,-52.f,82.f,-82.f})
    {
        const FVector Axis=Fwd.RotateAngleAxis(Angle,FVector::UpVector);
        FHitResult H;
        bool Blocked=GetWorld()->SweepSingleByObjectType(H,Origin,Origin+Axis*Look,FQuat::Identity,
            FCollisionObjectQueryParams(ECC_WorldStatic),FCollisionShape::MakeSphere(89),Query);
        float Clear=Blocked?H.Time:1;
        if(Angle==0.f) ForwardClear=Clear;
        float Score=1.8f*FVector::DotProduct(Axis,Desired)+2.8f*Clear-.18f*FMath::Abs(Angle)/82;
        if(Blocked && H.Time<.48f) Score-=2.4f;
        for(int32 J=0;J<Rigs.Num();++J)
        {
            if(J==Id || !Rigs[J].Alive()) continue;
            FVector D=Rigs[J].Position()-Pos;
            float Along=FVector::DotProduct(D,Axis);
            if(Along>0 && Along<850 && (D-Axis*Along).SizeSquared2D()<FMath::Square(240.f)) Score-=1.35f;
        }
        if(Score>BestRoute){BestRoute=Score; Direction=Axis;}
    }
    const float AimYaw=FMath::Atan2(FVector::DotProduct(Right,Desired),FVector::DotProduct(Fwd,Desired));
    float Steer=FMath::Clamp((Direction.Equals(Fwd,.02f)?AimYaw:FMath::Atan2(FVector::DotProduct(Right,Direction),FVector::DotProduct(Fwd,Direction)))*1.06f,-1.f,1.f);
    if(Clock>=R.CheckAt)
    {
        if(R.CheckAt>0 && FVector::DistSquared2D(Pos,R.LastCheck)<FMath::Square(115.f))
        {
            // Back toward the clearer rear quarter so a wall does not trap the rig in a repeat loop.
            float Room=-1;
            for(float Side : {-1.f,1.f}){
                const FVector Back=(-Fwd+Right*(.55f*Side)).GetSafeNormal();
                FHitResult Rear;
                const bool Hit=GetWorld()->SweepSingleByObjectType(Rear,Origin,Origin+Back*620,FQuat::Identity,
                    FCollisionObjectQueryParams(ECC_WorldStatic),FCollisionShape::MakeSphere(83),Query);
                const float Space=Hit?Rear.Time:1.f;
                if(Space>Room){ Room=Space; R.RecoverySteer=Side; }
            }
            R.ReversingUntil=Clock+FMath::Lerp(.45f,1.45f,Room);
            R.PreferSide=R.RecoverySteer;
        }
        R.LastCheck=Pos; R.CheckAt=Clock+2.5f;
        // Uprighting uses the same on-track recovery available to a human driver.
        if(Car->GetActorUpVector().Z<.35f && Speed<220)
        {
            FVector Surface;
            if(BareRoad(FVector2D(Pos),Surface))
            {
                Car->GetMesh()->SetPhysicsLinearVelocity(FVector::ZeroVector);
                Car->GetMesh()->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
                Car->SetActorLocationAndRotation(Surface+FVector(0,0,120),FRotator(0,Desired.Rotation().Yaw,0),false,nullptr,ETeleportType::TeleportPhysics);
            }
        }
    }
    const bool Reverse=R.ReversingUntil>Clock;
    const bool Transit=FVector::DistSquared2D(Goal,Pos)>FMath::Square(9500.f);
    const float Cruise=Transit?(Mountain()?3550.f:2850.f):(Retreat?2100.f:1400.f*(Enemy!=INDEX_NONE ? Pace.PursuitSpeedScale : 1.f));
    const float TurnLimit=Cruise-FMath::Abs(Steer)*(550.f/R.ContactGrip);
    const float BrakingLimit=FMath::Sqrt(2.f*1150.f*R.ContactGrip*FMath::Max(60.f,Look*ForwardClear-250.f));
    const float Limit=ForwardClear<1.f?FMath::Min(TurnLimit,BrakingLimit):TurnLimit;
    const int32 Aim=AimTarget(Id,Id==0 ? 20.f : Pace.AimCone,Pace.TriggerRange);
    if(Id && R.Occupied()==R.SlotCount && R.Slots[0].Gear==ECacheGear::Repair && R.Slots[1].Gear==ECacheGear::Repair && R.Slots[2].Gear==ECacheGear::Repair && R.Hull>62) {
        R.Selected=2;DiscardItem(Id);
    }
    const int Slot=TacticalSlot(Id,Aim);
    if(Id==0)
    {
        SetTestKey(EKeys::W,!Reverse && Speed<Limit);
        SetTestKey(EKeys::S,Reverse || Speed>Limit+260);
        float Wheel=Reverse ? R.RecoverySteer : Steer;
        SetTestKey(EKeys::A,Wheel<-.23f);
        SetTestKey(EKeys::D,Wheel>.23f);
        if(CheckMouse && TestMouseLoadout(R)) return;
        const FKey Slots[]={EKeys::One,EKeys::Two,EKeys::Three};
        for(int K=0;K<R.SlotCount;++K) SetTestKey(Slots[K],K==Slot && R.Selected!=Slot);
        const bool FireNow=Slot!=INDEX_NONE || (!R.Occupied() && (Aim!=INDEX_NONE || (Clock>.65f && Clock<1.3f)));
        const bool WantPack=Slot!=INDEX_NONE && R.Slots[Slot].Charges>0;
        SetTestKey(EKeys::LeftMouseButton,FireNow && !WantPack);
        SetTestKey(EKeys::RightMouseButton,WantPack && !TriggerNeedsRelease);
        return;
    }
    Move->SetHandbrakeInput(false);
    Move->SetSteeringInput(Reverse ? R.RecoverySteer : Steer);
    Move->SetThrottleInput(Reverse?0.f:FMath::Clamp((Limit-Speed)/360.f,.0f,.85f));
    Move->SetBrakeInput(Reverse?1.f:FMath::Clamp((Speed-Limit-160)/700.f,0.f,.55f));
    if(Aim!=R.Sighted){ R.Sighted=Aim; R.AimSince=Clock; R.MeasuredShotForLock=false; }
    const float LockedSeconds=Clock-R.AimSince;
    const int32 ShotsBefore=R.Shots;
    if(Slot!=INDEX_NONE) {
        R.Selected=Slot;
        const bool HasRepair=R.Slots[Slot].Charges>0 && R.Slots[Slot].Gear==ECacheGear::Repair;
        if(HasRepair || LockedSeconds>Pace.AimSettle) UseItem(Id,Aim);
    } else if(Aim!=INDEX_NONE && LockedSeconds>Pace.AimSettle) Fire(Id,Aim,ECacheGear::Repeater,false);
    if(MeasureBot && Aim!=INDEX_NONE && R.Shots>ShotsBefore && !R.MeasuredShotForLock) {
        ++R.BotFirstShots;
        R.BotFirstShotSeconds+=LockedSeconds;
        R.BotMinFirstShotSeconds=FMath::Min(R.BotMinFirstShotSeconds,LockedSeconds);
        R.MeasuredShotForLock=true;
    }
}

void ACircuitRoyale::SetTestKey(const FKey& Key,bool Down)
{
    if(TestKeys.Contains(Key)==Down) return;
    auto* PC=GetWorld()->GetFirstPlayerController();
    PC->InputKey(FInputKeyParams(Key,Down ? IE_Pressed : IE_Released,Down?1.:0.,false));
    if(Down) TestKeys.Add(Key); else TestKeys.Remove(Key);
    ++TestInputEdges;
}
