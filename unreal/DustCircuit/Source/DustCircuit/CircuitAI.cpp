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

// Squad telemetry is shared. Estimate the closest pass over the next second
// and leave a braking gap to a slower wingmate or one crossing the lane.
float SquadSpeedLimit(const FVector& Delta,const FVector& Forward,const FVector& Velocity,
                      const FVector& WingmateVelocity)
{
    const float Ahead=FVector::DotProduct(Delta,Forward);
    if(Ahead<=0.f || Ahead>3600.f || FMath::Abs(Delta.Z)>350.) return MAX_flt;
    const FVector Relative=Velocity-WingmateVelocity;
    const double Closing=FVector::DotProduct(Relative,Forward);
    if(Closing<80.) return MAX_flt;
    const double Time=FMath::Clamp((Relative.X*Delta.X+Relative.Y*Delta.Y)/Relative.SizeSquared2D(),0.,1.2);
    if((Delta-Relative*Time).SizeSquared2D()>FMath::Square(405.)) return MAX_flt;
    const float LeadSpeed=FMath::Max(0.,FVector::DotProduct(WingmateVelocity,Forward));
    return FMath::Max(350.f,LeadSpeed+FMath::Max(0.f,Ahead-620.f)*.52f);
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
    const float ForwardSpeed=Move->GetForwardSpeed();
    const float Speed=FMath::Max(ForwardSpeed,0.f);
    int Ally=INDEX_NONE;
    double AllyRange=DBL_MAX;
    float TrafficLimit=MAX_flt;
    for(int J=0;J<Rigs.Num();++J) {
        if(J==Id || !Allied(Id,J) || !Rigs[J].Alive()) continue;
        const FVector Delta=Rigs[J].Position()-Pos;
        const double Gap=Delta.Size2D();
        if(Gap<AllyRange){Ally=J;AllyRange=Gap;}
        if(Gap<3800.) TrafficLimit=FMath::Min(TrafficLimit,SquadSpeedLimit(Delta,Fwd,R.ApproachVelocity,Rigs[J].ApproachVelocity));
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
    if(!Retreat && !HoldAttack && (R.RecoveryAttempts==0 || Clock>R.EscapeUntil+2.f))
    {
        const int32 Loot=DesiredCache(Id);
        if(Loot!=INDEX_NONE) {
            const auto& Crate=Caches[Loot].Position;
            const float Distance=FVector::Dist2D(Crate,Pos);
            // Crates behind walls can remain the nearest pickup indefinitely.
            // Require a real approach, then let this driver pursue another goal.
            if(R.PursuedCache!=Loot || Distance<R.CacheDistance-175.f) {
                R.PursuedCache=Loot;
                R.CacheProgressAt=Clock;
                R.CacheDistance=Distance;
            }
            if(Clock-R.CacheProgressAt>5.f) {
                R.AvoidedCache=Loot;
                R.AvoidCacheUntil=Clock+14.f;
                R.PursuedCache=INDEX_NONE;
                ++R.CacheDetours;
            } else Goal=Crate;
        } else R.PursuedCache=INDEX_NONE;
    }
    else if(Retreat || HoldAttack) R.PursuedCache=INDEX_NONE;
    bool FollowingOrder=false;
    const int32 RallySite=SquadOrderFor(Id);
    if(!Retreat && Enemy==INDEX_NONE && Sites.IsValidIndex(RallySite) && SquadOrders.FindChecked(R.Team).Caller!=Id) {
        const auto& Rally=Sites[RallySite].Position;
        if(FVector2D::Distance(FVector2D(Rally),Zone.Center)<Zone.Radius &&
           FVector::DistSquared2D(Pos,Rally)>FMath::Square(4500.)) {
            Goal=Rally;
            R.PursuedCache=INDEX_NONE;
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
    if(Clock<R.EscapeUntil) Desired=R.EscapeDirection;
    else if(Desired.IsNearlyZero()) Desired=Fwd;
    const float Look=FMath::Clamp(680+Speed*.95f,780.f,2600.f);
    const float Deceleration=920.f*R.ContactGrip;
    const float ReactionDistance=Speed*(ThinkDelay+.15f);
    // Keep the steering fan local, but allow enough distance to stop on loose
    // shoulders at cruise speed. Units are centimetres and seconds.
    const float BrakeLook=FMath::Clamp(300.f+ReactionDistance+Speed*Speed/(2.f*Deceleration),Look,6800.f);
    // Only forward speed contributes to braking distance. In reverse the brake pedal
    // commands more reverse torque, so release it immediately after the escape window.
    // Rank short, drivable headings on a fan. Traces use the same canyon collision as the tires.
    const FVector Origin=Pos+FVector(0,0,98);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(CircuitSteering),true,Car);
    // The roadway itself is drivable. A horizontal chassis probe otherwise mistakes uphill
    // road surfaces for walls. Prop, vehicle and perimeter avoidance still apply.
    if(Field) for(const auto& Surface:Field->Surfaces) if(Surface) Query.AddIgnoredActor(Surface->GetOwner());
    float BestRoute=-1.e8f,ForwardSpace=MAX_flt;
    float LeftSpace=0.f,RightSpace=0.f;
    FVector Direction=Fwd;
    for(float Angle : {0.f,24.f,-24.f,52.f,-52.f,82.f,-82.f})
    {
        const FVector Axis=Fwd.RotateAngleAxis(Angle,FVector::UpVector);
        FHitResult H;
        const float Range=Angle==0.f ? BrakeLook : Look;
        const bool Blocked=GetWorld()->SweepSingleByObjectType(H,Origin,Origin+Axis*Range,FQuat::Identity,
            FCollisionObjectQueryParams(ECC_WorldStatic),FCollisionShape::MakeSphere(112),Query);
        const float Clear=Blocked ? FMath::Min(1.f,H.Distance/Look) : 1.f;
        if(Angle==0.f && Blocked) ForwardSpace=H.Distance;
        if(Angle==52.f) RightSpace=Clear;
        if(Angle==-52.f) LeftSpace=Clear;
        float Score=1.8f*FVector::DotProduct(Axis,Desired)+2.8f*Clear-.18f*FMath::Abs(Angle)/82;
        if(Clear<.48f) Score-=2.4f;
        if(ForwardSpace<Look && Angle*R.PreferSide>0.f) Score+=.12f;
        for(int32 J=0;J<Rigs.Num();++J)
        {
            if(J==Id || !Rigs[J].Alive()) continue;
            FVector D=Rigs[J].Position()-Pos;
            float Along=FVector::DotProduct(D,Axis);
            if(Along>0 && Along<850 && FMath::Abs(D.Z)<350. && (D-Axis*Along).SizeSquared2D()<FMath::Square(240.f))
                Score-=Allied(Id,J) ? 2.4f : 1.35f;
        }
        if(Score>BestRoute){BestRoute=Score; Direction=Axis;}
    }
    const float AimYaw=FMath::Atan2(FVector::DotProduct(Right,Desired),FVector::DotProduct(Fwd,Desired));
    float Steer=FMath::Clamp((Direction.Equals(Fwd,.02f)?AimYaw:FMath::Atan2(FVector::DotProduct(Right,Direction),FVector::DotProduct(Fwd,Direction)))*1.06f,-1.f,1.f);
    if(Clock>=R.CheckAt)
    {
        const bool Tipped=Car->GetActorUpVector().Z<.35f;
        const bool Stalled=FMath::Abs(ForwardSpeed)<250.f && FVector::DistSquared2D(Pos,R.LastCheck)<FMath::Square(240.f);
        if(R.CheckAt>0 && Stalled && !Tipped)
        {
            // Turning the rear wheels' path to the left swings the nose right.
            // Choose both halves of the maneuver before backing out of a pocket.
            const bool Retry=R.RecoveryAttempts>0 && Clock-R.EscapeUntil<4.f;
            const float Preferred=Retry ? -R.PreferSide : R.PreferSide;
            float BestEscape=-1.f,Room=0.f;
            for(float Side : {-1.f,1.f}){
                const FVector Back=(-Fwd-Right*(.55f*Side)).GetSafeNormal();
                FHitResult Rear;
                const bool Hit=GetWorld()->SweepSingleByObjectType(Rear,Origin,Origin+Back*860,FQuat::Identity,
                    FCollisionObjectQueryParams(ECC_WorldStatic),FCollisionShape::MakeSphere(102),Query);
                const float Space=Hit?Rear.Time:1.f;
                const float ExitSpace=Side>0.f ? RightSpace : LeftSpace;
                const float Score=Space+ExitSpace+(Side==Preferred ? (Retry?.85f:.1f) : 0.f);
                if(Score<=BestEscape) continue;
                BestEscape=Score;
                Room=Space;
                R.RecoverySteer=-Side;
                R.EscapeDirection=Fwd.RotateAngleAxis(Side*(Retry ? 98.f : 66.f),FVector::UpVector);
            }
            if(Retry) Car->GetMesh()->WakeAllRigidBodies();
            ++R.RecoveryAttempts;
            R.PreferSide=-R.RecoverySteer;
            R.ReversingUntil=Clock+FMath::Lerp(.45f,Retry ? 1.9f : 1.4f,Room);
            R.EscapeUntil=R.ReversingUntil+1.65f;
        }
        R.LastCheck=Pos;
        R.CheckAt=FMath::Max(Clock+2.1f,R.EscapeUntil+.25f);
        // Uprighting uses the same on-track recovery available to a human driver.
        if(Tipped && FMath::Abs(ForwardSpeed)<220)
        {
            FVector Surface;
            if(BareRoad(FVector2D(Pos),Surface))
            {
                Car->GetMesh()->SetPhysicsLinearVelocity(FVector::ZeroVector);
                Car->GetMesh()->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
                Car->SetActorLocationAndRotation(Surface+FVector(0,0,120),FRotator(0,Desired.Rotation().Yaw,0),false,nullptr,ETeleportType::TeleportPhysics);
                R.ReversingUntil=R.EscapeUntil=0.f;
            }
        }
    }
    const bool Reverse=R.ReversingUntil>Clock;
    const bool Transit=FVector::DistSquared2D(Goal,Pos)>FMath::Square(9500.f);
    const float Cruise=Transit?(Mountain()?3550.f:2850.f):(Retreat?2100.f:1400.f*(Enemy!=INDEX_NONE ? Pace.PursuitSpeedScale : 1.f));
    const float CornerSpeed=FMath::Min(1200.f*FMath::Sqrt(R.ContactGrip),Cruise-450.f);
    float Limit=FMath::Lerp(Cruise,CornerSpeed,FMath::Abs(Steer));
    if(ForwardSpace<MAX_flt) {
        const float Available=FMath::Max(70.f,ForwardSpace-215.f-ReactionDistance);
        Limit=FMath::Min(Limit,FMath::Sqrt(2.f*Deceleration*Available));
    }
    if(!Reverse && TrafficLimit<Limit) { Limit=TrafficLimit; ++R.TrafficYields; }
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
