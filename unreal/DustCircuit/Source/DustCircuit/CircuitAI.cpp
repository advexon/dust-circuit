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
    auto Shelter=SupplySite!=INDEX_NONE?Destination:Venue>=6 ?
        FCircuitRoadPlanner::SafeRoadPoint(Venue,FVector2D(Pos),Zone.Forecast,Zone.NextRadius) : Zone.Forecast;
    // A point in the next circle can be in the middle of dense woods. On
    // snow, choose a ploughed approach that ends well inside the ring, but
    // abandon it if the final circle no longer contains a road.
    if(Venue==1 && Retreat && Beyond>0) {
        const auto OnRoad=FCircuitRoadPlanner::SafeRoadPoint(Venue,FVector2D(Pos),Zone.Forecast,Zone.NextRadius);
        if(FVector2D::Distance(OnRoad,Zone.Forecast)+900.<Zone.NextRadius)
            Shelter=OnRoad;
    }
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
    // On the relay the direct line to a distant objective often cuts through
    // several dense stands. Keep following the road through storm rotations
    // and long pursuits, leaving it to close on nearby targets and pickups.
    const bool RelayTransit=Venue==1 && FVector::DistSquared2D(Goal,Pos)>
        FMath::Square((Retreat || Enemy==INDEX_NONE) ? 7000. : 12500.);
    bool StayOnRoad=false;
    if(Venue>=4 && R.DistanceDriven<1550.f && Clock<3.f && FVector2D::DistSquared(FVector2D(Pos),R.StartExit)>22500.) {
        Desired=FVector(R.StartExit-FVector2D(Pos),0).GetSafeNormal2D();
        ++R.RoutedDecisions;
    } else if((Venue>=4 || FollowingOrder || RelayTransit) && R.RoutePlanner.DrivingAim(Venue,FVector2D(Pos),FVector2D(Goal),Speed,AimPoint)) {
        Desired=FVector(AimPoint-FVector2D(Pos),0).GetSafeNormal2D();
        StayOnRoad=RelayTransit && Clock>=R.EscapeUntil && FCircuitRoadPlanner::RoadCoverage(Venue,FVector2D(Pos))>.38f;
        ++R.RoutedDecisions;
    }
    if(Clock<R.EscapeUntil) Desired=R.EscapeDirection;
    else if(Desired.IsNearlyZero()) Desired=Fwd;
    // Probe the width of the buggy in the local road plane. A horizontal trace
    // sails over downhill rocks and disappears under an uphill treeline.
    const FVector Up=Car->GetActorUpVector();
    const auto Grade=[&](const FVector& Axis) -> float {
        if(Up.Z<.58 || Clock-R.LastContactTime>.25f) return 0.f;
        return FMath::Clamp(-FVector::DotProduct(Up,Axis)/Up.Z,-.85,.85);
    };
    const FVector RoadNormal=Up.Z>=.58 && Clock-R.LastContactTime<=.25f ? Up : FVector::UpVector;
    const FVector Origin=Pos+RoadNormal*109.;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(CircuitSteering),true,Car);
    if(Field) for(const auto& Surface:Field->Surfaces) if(Surface) Query.AddIgnoredActor(Surface->GetOwner());
    const FCollisionObjectQueryParams StaticObjects(ECC_WorldStatic);
    const auto ClearanceFrom=[&](FVector Start,FVector Axis,float Range,float Width) -> float {
        Axis.Z=Grade(Axis);
        FHitResult Hit;
        // A wide sphere also extends under the wheels. Keep this slab between
        // bumper and roof in the road plane, so low scree remains traversable.
        const auto Orientation=FRotationMatrix::MakeFromXZ(Axis,RoadNormal).ToQuat();
        const auto Probe=FCollisionShape::MakeBox(FVector(42.,Width,53.));
        if(!GetWorld()->SweepSingleByObjectType(Hit,Start,Start+Axis*Range,Orientation,StaticObjects,Probe,Query))
            return MAX_flt;
        if(Hit.bStartPenetrating && FVector::DotProduct(Axis,Hit.Normal)>=-.05) {
            // When the safety margin touches a trunk, let the driver move away
            // from it. Keep testing for the next obstacle on that same path.
            const float Offset=FMath::Min(120.f,Range*.5f);
            if(!GetWorld()->SweepSingleByObjectType(Hit,Start+Axis*Offset,Start+Axis*Range,Orientation,
                    StaticObjects,FCollisionShape::MakeBox(FVector(36.,95.,49.)),Query)) return MAX_flt;
            return Offset+Hit.Time*(Range-Offset);
        }
        return Hit.Time*Range;
    };
    const auto Clearance=[&](FVector Axis,float Range,float Width) {
        return ClearanceFrom(Origin,Axis,Range,Width);
    };
    const float Look=FMath::Clamp(800.f+Speed,850.f,3100.f);
    const float Deceleration=FMath::Max(430.f,880.f*R.ContactGrip+540.f*FMath::Min(0.f,Grade(Fwd)));
    const float ReactionDistance=Speed*(ThinkDelay+.2f);
    const float StopDistance=ReactionDistance+Speed*Speed/(2.f*Deceleration);
    const float BrakeLook=FMath::Clamp(340.f+StopDistance,Look,8500.f);
    const float Width=118.f+FMath::Min(24.f,Speed*.01f)+(Venue==1 ? 12.f : 0.f);
    const float ForwardSpace=Clearance(Fwd,BrakeLook,Width);
    // Momentum carries a sliding buggy sideways even when the nose is clear.
    float BrakeSpace=ForwardSpace;
    if(Speed>700.f && FMath::Abs(FVector::DotProduct(Right,R.ApproachVelocity))>.16f*Speed) {
        BrakeSpace=FMath::Min(BrakeSpace,Clearance(R.ApproachVelocity.GetSafeNormal2D(),BrakeLook,Width));
    }
    const float AimYaw=FMath::Atan2(FVector::DotProduct(Right,Desired),FVector::DotProduct(Fwd,Desired));
    const bool HoldingSide=Clock<R.DetourUntil;
    float BestRoute=-1.e8f,BestYaw=0.f,BestSpace=0.f;
    float LeftSpace=0.f,RightSpace=0.f;
    for(float Angle : {0.f,24.f,-24.f,52.f,-52.f,82.f,-82.f})
    {
        const FVector Axis=Fwd.RotateAngleAxis(Angle,FVector::UpVector);
        // Sweep a chord of the turn instead of assuming instant steering lock.
        const FVector Path=(Axis+Fwd*FMath::Min(.55f,.0002f*Speed)).GetSafeNormal2D();
        const float Space=Angle==0.f ? ForwardSpace : Clearance(Path,Look,Width);
        const float Clear=FMath::Min(1.f,Space/Look);
        if(Angle==52.f) RightSpace=Clear;
        if(Angle==-52.f) LeftSpace=Clear;
        float Score=1.8f*FVector::DotProduct(Axis,Desired)+2.8f*Clear-.18f*FMath::Abs(Angle)/82;
        if(StayOnRoad) {
            const FVector2D Ahead(Pos+Path*FMath::Min(2200.f,Look));
            Score+=.78f*FCircuitRoadPlanner::RoadCoverage(Venue,Ahead);
        }
        if(Clear<.48f) Score-=2.4f;
        if(ForwardSpace<Look && Angle*(HoldingSide ? R.DetourSide : R.PreferSide)>0.f)
            Score+=HoldingSide ? .35f : .12f;
        for(int32 J=0;J<Rigs.Num();++J)
        {
            if(J==Id || !Rigs[J].Alive()) continue;
            FVector D=Rigs[J].Position()-Pos;
            float Along=FVector::DotProduct(D,Axis);
            if(Along>0 && Along<850 && FMath::Abs(D.Z)<350. && (D-Axis*Along).SizeSquared2D()<FMath::Square(240.f))
                Score-=Allied(Id,J) ? 2.4f : 1.35f;
        }
        if(Score>BestRoute) { BestRoute=Score; BestYaw=FMath::DegreesToRadians(Angle); BestSpace=Space; }
    }
    if(BestYaw==0.f && FMath::Abs(AimYaw)<.32f) {
        // Smooth small corrections on open roads only. Never feed a rejected
        // large goal angle back into the wheel when straight was the safe gap.
        if(FMath::Abs(AimYaw)<.04f || Clearance(Desired,Look,Width)>=Look) BestYaw=AimYaw;
    }
    if(ForwardSpace<Look && BestSpace>ForwardSpace+80.f && FMath::Abs(BestYaw)>.3f && Clock>=R.ReversingUntil) {
        R.DetourSide=FMath::Sign(BestYaw);
        R.DetourUntil=Clock+.65f;
        ++R.ObstacleDetours;
    }
    const float Steer=FMath::Clamp(BestYaw*1.06f,-1.f,1.f);
    const auto RoomBehind=[&](FVector Back) {
        float Room=MAX_flt;
        for(int32 J=0;J<Rigs.Num();++J) {
            if(J==Id || !Rigs[J].Alive()) continue;
            const FVector Delta=Rigs[J].Position()-Pos;
            const float Along=FVector::DotProduct(Delta,Back);
            if(Along>0.f && FMath::Abs(Delta.Z)<320. && (Delta-Back*Along).SizeSquared2D()<FMath::Square(305.))
                Room=FMath::Min(Room,FMath::Max(0.f,Along-225.f));
        }
        return Room;
    };
    // A side probe can see past a trunk pressed against the bumper even
    // though the front axle cannot turn until the buggy has backed away.
    const bool Pinned=ForwardSpace<185.f && FMath::Abs(ForwardSpeed)<160.f && Clock>R.EscapeUntil+.75f &&
        (BestSpace<430.f || FMath::Abs(ForwardSpeed)<65.f);
    if(Clock>=R.CheckAt || Pinned)
    {
        const bool Tipped=Car->GetActorUpVector().Z<.35f;
        const bool Stalled=FMath::Abs(ForwardSpeed)<250.f && FVector::DistSquared2D(Pos,R.LastCheck)<FMath::Square(240.f);
        bool Wedged=false;
        if(R.CheckAt>0 && (Stalled || Pinned) && !Tipped)
        {
            // Turning the rear wheels' path to the left swings the nose right.
            // Choose both halves of the maneuver before backing out of a pocket.
            const bool Retry=R.RecoveryAttempts>0 && Clock-R.EscapeUntil<4.f;
            const float Preferred=Retry ? -R.PreferSide : R.PreferSide;
            float BestEscape=-MAX_flt,Room=0.f;
            for(float Side : {-1.f,1.f}){
                const FVector Back=(-Fwd-Right*(.55f*Side)).GetSafeNormal();
                const float RoomCm=FMath::Min3(860.f,Clearance(Back,860.f,110.f),RoomBehind(Back));
                // Check the exit from the predicted end of reverse. From a
                // pinned position both forward probes can see the same tree.
                const float Space=RoomCm/860.f;
                const float Run=FMath::Clamp(RoomCm-200.f,0.f,Retry ? 625.f : 480.f);
                const FVector Exit=Fwd.RotateAngleAxis(Side*(Retry ? 98.f : 66.f),FVector::UpVector);
                const FVector Start=Origin+(Back+FVector(0,0,Grade(Back)))*Run;
                const float ExitSpace=FMath::Min(1.f,ClearanceFrom(Start,Exit,1250.f,117.f)/1250.f);
                const float Score=Space+1.6f*ExitSpace+.35f*FVector::DotProduct(Exit,Desired)
                    +(Side==Preferred ? (Retry?.35f:.1f) : 0.f)-(Space<.26f ? 1.4f : 0.f);
                if(Score<=BestEscape) continue;
                BestEscape=Score;
                Room=Space;
                R.RecoverySteer=-Side;
                R.EscapeDirection=Exit;
            }
            if(Retry) Car->GetMesh()->WakeAllRigidBodies();
            ++R.RecoveryAttempts;
            // A grounded car can be balanced on its belly with all four
            // wheels spinning. Reversing again won't restore tyre contact.
            Wedged=Id!=0 && Retry && Stalled && R.RecoveryAttempts%3==0 &&
                FVector::DistSquared2D(Pos,R.LastCheck)<FMath::Square(125.);
            R.DetourUntil=0.f;
            R.PreferSide=-R.RecoverySteer;
            R.ReversingUntil=Clock+(Room<.25f ? 0.f : FMath::Lerp(.45f,Retry ? 1.9f : 1.4f,Room));
            R.EscapeUntil=R.ReversingUntil+1.65f;
        }
        R.LastCheck=Pos;
        R.CheckAt=FMath::Max(Clock+2.1f,R.EscapeUntil+.25f);
        // For repeated stalls, lift the chassis on the spot and point down
        // the open exit. If blocked, try a short step back or sideways. No
        // forward shortcuts, crossing solids, or resetting into another car.
        if((Tipped || Wedged) && Car->GetVelocity().SizeSquared()<FMath::Square(220.))
        {
            const FVector ExitAxis=Wedged ? R.EscapeDirection : Desired;
            const FRotator Facing(0,ExitAxis.Rotation().Yaw,0);
            const FVector Across=Wedged ? Right : FVector(-Desired.Y,Desired.X,0);
            const FVector Along=Wedged ? Fwd : Desired;
            for(const FVector& Offset : {FVector::ZeroVector,-Along*320.,Across*270.,-Across*270.,
                    Wedged ? -Along*450. : Along*320.})
            {
                FVector Surface;
                if(!BareRoad(FVector2D(Pos+Offset),Surface) || FMath::Abs(Surface.Z-Pos.Z)>450.) continue;
                const FVector Reset=Surface+FVector(0,0,120);
                if(GetWorld()->OverlapAnyTestByObjectType(Reset,Facing.Quaternion(),StaticObjects,
                        FCollisionShape::MakeBox(FVector(215,120,115)),Query)) continue;
                if(Wedged) {
                    if(!Offset.IsNearlyZero() && GetWorld()->SweepTestByObjectType(Origin,Reset,FQuat::Identity,
                            StaticObjects,FCollisionShape::MakeSphere(64.f),Query)) continue;
                    if(GetWorld()->SweepTestByObjectType(Reset,Reset+ExitAxis*420.,Facing.Quaternion(),StaticObjects,
                            FCollisionShape::MakeBox(FVector(130,108,60)),Query)) continue;
                }
                if(Rigs.ContainsByPredicate([&](const FCircuitRig& Other) {
                    return &Other!=&R && Other.Alive() && FVector::DistSquared2D(Reset,Other.Position())<FMath::Square(465.);
                })) continue;
                Car->GetMesh()->SetPhysicsLinearVelocity(FVector::ZeroVector);
                Car->GetMesh()->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
                Car->SetActorLocationAndRotation(Reset,Facing,false,nullptr,ETeleportType::TeleportPhysics);
                Car->GetMesh()->WakeAllRigidBodies();
                R.ReversingUntil=R.DetourUntil=0.f;
                R.EscapeUntil=Wedged ? Clock+1.5f : 0.f;
                R.CheckAt=Clock+2.5f;
                R.LastCheck=R.LastPosition=Reset;
                break;
            }
        }
    }
    if(R.ReversingUntil>Clock && ForwardSpeed<-80.f) {
        const FVector Rear=(-Fwd+Right*(.35f*R.RecoverySteer)).GetSafeNormal();
        const float RearStop=190.f-ForwardSpeed*(ThinkDelay+.12f)+FMath::Square(ForwardSpeed)/(2.f*Deceleration);
        if(RoomBehind(Rear)<RearStop || (Clearance(Rear,RearStop,110.f)<RearStop && Clearance(-Fwd,RearStop,98.f)<RearStop))
            R.ReversingUntil=Clock;
    }
    const bool Reverse=R.ReversingUntil>Clock;
    const bool Transit=FVector::DistSquared2D(Goal,Pos)>FMath::Square(9500.f);
    const float Cruise=Transit?(Mountain()?3550.f:2850.f):(Retreat?2100.f:1400.f*(Enemy!=INDEX_NONE ? Pace.PursuitSpeedScale : 1.f));
    const float CornerSpeed=FMath::Min(1200.f*FMath::Sqrt(R.ContactGrip),Cruise-450.f);
    float Limit=FMath::Lerp(Cruise,CornerSpeed,FMath::Abs(Steer));
    // Leave room to turn on snow before both shoulders close. Ease off
    // gradually as the gap narrows instead of repeatedly stabbing the brake.
    if(Venue==1) {
        const float Gap=FMath::Max(LeftSpace,RightSpace);
        const float SafeLane=FMath::Lerp(980.f,2100.f,FMath::Clamp((Gap-.30f)/.70f,0.f,1.f));
        if(Gap<1.f || HoldingSide) Limit=FMath::Min(Limit,SafeLane);
    }
    // Leave crawl speed for tight turns. In reverse the brake pedal doubles
    // as the throttle, so release it as soon as the rear path closes.
    // Once clear of a near miss, follow the open exit instead of crawling
    // indefinitely because the previous direction is still obstructed.
    const bool Exiting=Speed<590.f && BestSpace>710.f && FMath::Abs(Steer)>.35f;
    const float ObstacleSpace=Exiting ? BestSpace : FMath::Min(BrakeSpace,BestSpace);
    if(!Reverse && ObstacleSpace<MAX_flt) {
        const float Available=FMath::Max(0.f,ObstacleSpace-200.f-ReactionDistance);
        const float SafeSpeed=FMath::Max(280.f,FMath::Sqrt(2.f*Deceleration*Available));
        if(SafeSpeed<Limit && Speed>SafeSpeed+(Id==0?260.f:160.f)) ++R.ObstacleBrakes;
        Limit=FMath::Min(Limit,SafeSpeed);
    }
    if(!Reverse && TrafficLimit<Limit) { Limit=TrafficLimit; ++R.TrafficYields; }
    // Spend boost on long straight runs, keeping some charge for escaping
    // the storm. Check both stopping room *after* acceleration and crossing
    // traffic, not just the clear space in front of the current bumper.
    const float Reserve=R.BoostActive ? (Retreat ? 0.f : 18.f) : (Retreat ? 24.f : 52.f);
    bool WantBoost=(Transit || Retreat) && !Reverse && Clock>=R.EscapeUntil && !HoldingSide &&
        !R.BoostLocked && R.BoostCharge>Reserve && Speed>475.f && Speed<Limit-185.f && Speed<3000.f &&
        Clock-R.LastContactTime<.16f && Up.Z>.95 && R.ContactGrip>.74f &&
        FMath::Abs(AimYaw)<.16f && FMath::Abs(Steer)<.18f &&
        FMath::Abs(FVector::DotProduct(Right,R.ApproachVelocity))<.09f*Speed;
    if(WantBoost) {
        const float Projected=FMath::Min(3200.f,Speed+720.f);
        const float Runway=FMath::Max(3300.f,Projected*(ThinkDelay+.38f)+FMath::Square(Projected)/(2.f*Deceleration));
        WantBoost=FVector::DistSquared2D(Pos,Goal)>FMath::Square(Runway+850.f) &&
            (Venue!=1 || FCircuitRoadPlanner::RoadCoverage(Venue,FVector2D(Pos+Fwd*Runway))>.5f) &&
            Clearance(Fwd,Runway,185.f)>=Runway;
        for(int32 J=0;WantBoost && J<Rigs.Num();++J) {
            if(J==Id || !Rigs[J].Alive()) continue;
            const FVector Delta=Rigs[J].Position()-Pos;
            const float Ahead=FVector::DotProduct(Delta,Fwd);
            if(Ahead<=0.f || Ahead>Runway || FMath::Abs(Delta.Z)>600.) continue;
            const FVector Relative=Fwd*Projected-Rigs[J].ApproachVelocity;
            const double T=FMath::Clamp((Relative.X*Delta.X+Relative.Y*Delta.Y)/FMath::Max(1.,Relative.SizeSquared2D()),0.,1.75);
            if(FMath::Abs(FVector::DotProduct(Delta,Right))<445. ||
               (Delta-Relative*T).SizeSquared2D()<FMath::Square(525.)) WantBoost=false;
        }
    }
    const int32 Aim=AimTarget(Id,Id==0 ? 20.f : Pace.AimCone,Pace.TriggerRange);
    if(Id && R.Occupied()==R.SlotCount && R.Slots[0].Gear==ECacheGear::Repair && R.Slots[1].Gear==ECacheGear::Repair && R.Slots[2].Gear==ECacheGear::Repair && R.Hull>62) {
        R.Selected=2;DiscardItem(Id);
    }
    const int Slot=TacticalSlot(Id,Aim);
    if(Id==0)
    {
        SetTestKey(EKeys::W,!Reverse && Speed<Limit);
        SetTestKey(EKeys::LeftShift,WantBoost);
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
    R.BoostRequest=WantBoost;
    Move->SetHandbrakeInput(false);
    Move->SetSteeringInput(Reverse ? R.RecoverySteer : Steer);
    Move->SetThrottleInput(Reverse?0.f:FMath::Clamp((Limit-Speed)/360.f,.0f,.85f));
    Move->SetBrakeInput(Reverse?1.f:FMath::Clamp((Speed-Limit-160)/700.f,0.f,ObstacleSpace<StopDistance?.9f:.55f));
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
