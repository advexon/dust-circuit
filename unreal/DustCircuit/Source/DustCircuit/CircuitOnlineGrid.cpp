#include "CircuitOnline.h"
#include "CircuitBodyDamage.h"
#include "WheeledVehiclePawn.h"
#include "ChaosVehicleMovementComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/GameSession.h"
#include "Engine/World.h"

int32 ACircuitRoyale::FreeSeat() const
{
    for(int I=1;I<Entrants;++I){
        // Duos pair friends together. In 5v5 the first guest captains the opposing squad.
        const int Slot=Format==ECircuitFormat::FiveVsFive? (I%2)*5+I/2:I;
        if(!RemoteSeats.FindRef(Slot).IsValid() &&
           (Rigs.IsEmpty() || (Rigs.IsValidIndex(Slot) && Rigs[Slot].Alive()))) return Slot;
    }
    return INDEX_NONE;
}
void ACircuitRoyale::PreLogin(const FString& Opt,const FString& Address,const FUniqueNetIdRepl& Id,FString& Error)
{
    Super::PreLogin(Opt,Address,Id,Error);
    if(Error.IsEmpty() && (Stage==ECircuitStage::Results || FreeSeat()==INDEX_NONE || GetWorld()->GetNumPlayerControllers()>=Entrants))
        Error=TEXT("This grid has no available driving seats.");
}
void ACircuitRoyale::HandleStartingNewPlayer_Implementation(APlayerController* P)
{
    if(GetNetMode()==NM_ListenServer && !P->IsLocalController()){
        // Keep Chaos authority on the host. Guests submit controls for one existing rig.
        if(auto* Guest=Cast<ACircuitOnlineDriver>(P)){
            const int I=FreeSeat();
            if(I!=INDEX_NONE){Guest->Seat=I;RemoteSeats.Add(I,Guest);Guest->ForceNetUpdate();return;}
        }
        if(GameSession)GameSession->KickPlayer(P,FText::FromString(TEXT("The grid is full.")));
        return;
    }
    Super::HandleStartingNewPlayer_Implementation(P);
}
void ACircuitRoyale::AssignRemoteSeats()
{
    for(const auto& Pair:RemoteSeats){
        auto* Guest=Pair.Value.Get();
        if(!Guest || !Rigs.IsValidIndex(Pair.Key))continue;
        Guest->SquadSite=SquadOrderFor(Pair.Key);
        auto& Rig=Rigs[Pair.Key];
        if(Rig.Alive() && Guest->GetViewTarget()!=Rig.Car.Get()){
            Guest->SetViewTarget(Rig.Car.Get());
            // Preserve the call sign and attribution when a human takes over this buggy.
        }
    }
}
void ACircuitRoyale::Logout(AController* Leaving)
{
    // Logout can run after the controller was marked for destruction. A weak
    // pointer's normal Get() can already be null in that case.
    if(auto* Guest=Cast<ACircuitOnlineDriver>(Leaving);Guest && RemoteSeats.FindRef(Guest->Seat).Get(true)==Guest){
        RemoteSeats.Remove(Guest->Seat);
        if(Rigs.IsValidIndex(Guest->Seat)){
            auto& R=Rigs[Guest->Seat];
            if(Stage!=ECircuitStage::Results && R.Alive() && R.BodyDamage.IsValid())
                R.BodyDamage->SetLivery(GridLivery(Guest->Seat));
            R.ThinkAt=Clock;R.CheckAt=Clock+2;R.LastCheck=R.Position();
            R.ReversingUntil=R.EscapeUntil=0;
            if(Stage==ECircuitStage::Racing && R.Alive()) {
                if(auto* Movement=R.Car->GetVehicleMovementComponent()) {
                    Movement->SetHandbrakeInput(false);
                    Movement->SetThrottleInput(0.f);
                    Movement->SetBrakeInput(0.f);
                    Movement->SetSteeringInput(0.f);
                }
            }
        }
    }
    Super::Logout(Leaving);
}
void ACircuitRoyale::RemoteSlot(ACircuitOnlineDriver& Guest,uint8 Action)
{
    if(Stage!=ECircuitStage::Racing || !Rigs.IsValidIndex(Guest.Seat) || RemoteSeats.FindRef(Guest.Seat).Get()!=&Guest)return;
    auto& Rig=Rigs[Guest.Seat]; if(!Rig.Alive())return;
    if(Action<3)Rig.Selected=Action;
    else if(Action==3)Rig.NextItem();
    else if(Action==4)DiscardItem(Guest.Seat);
    else if(Action==5)Rig.NextItem(-1);
    else if(Action==6){
        // Guest cars are possessed by the host's AI controller. The local
        // vehicle Blueprint never sees Backspace, so validate recovery here.
        auto* Car=Rig.Car.Get();
        if(Car->GetActorUpVector().Z>=.35 || Car->GetVelocity().SizeSquared()>FMath::Square(220.)) return;
        const FVector Here=Rig.Position();
        FVector Road;
        if(!BareRoad(FVector2D(Here),Road) || FMath::Abs(Here.Z-Road.Z)>260.) return;
        for(const auto& Other:Rigs) {
            if(&Other!=&Rig && Other.Alive() && FVector::DistSquared(Here,Other.Position())<FMath::Square(450.)) return;
        }
        const FVector Target=Road+FVector(0,0,120);
        const FRotator Upright(0,Car->GetActorRotation().Yaw,0);
        if(GetWorld()->OverlapAnyTestByObjectType(Target,Upright.Quaternion(),FCollisionObjectQueryParams(ECC_WorldStatic),
            FCollisionShape::MakeBox(FVector(205,110,72)),FCollisionQueryParams(SCENE_QUERY_STAT(GuestUpright),false,Car)))return;
        if(auto* Mesh=Car->GetMesh()){
            Mesh->SetPhysicsLinearVelocity(FVector::ZeroVector);
            Mesh->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
            Car->SetActorLocationAndRotation(Target,Upright,false,nullptr,ETeleportType::TeleportPhysics);
            Rig.LastPosition=Target;
            Mesh->WakeAllRigidBodies();
            Car->ForceNetUpdate();
        }
    }
}
void ACircuitRoyale::RemoteTriggers(ACircuitOnlineDriver& Guest)
{
    if(Stage!=ECircuitStage::Racing || !Rigs.IsValidIndex(Guest.Seat)
        || RemoteSeats.FindRef(Guest.Seat).Get()!=&Guest || !Rigs[Guest.Seat].Alive()) return;
    auto& Rig=Rigs[Guest.Seat];
    Rig.Target=AimTarget(Guest.Seat,20,6900);
    PullTriggers(Guest.Seat,Rig.Target,Guest.TriggerButtons,Guest.TriggerSpent);
}
void ACircuitRoyale::ApplyRemoteInput(int32 Id,ACircuitOnlineDriver& Guest)
{
    auto& R=Rigs[Id];auto* Move=R.Car->GetVehicleMovementComponent();
    if(!Move) return;
    const bool Fresh=FPlatformTime::Seconds()-Guest.LastInput<.45;
    const uint8 Flags=Fresh?Guest.DriveFlags:0;
    R.BoostRequest=(Flags&32)!=0;
    Move->SetThrottleInput((Flags&1)?1.f:(Fresh?Guest.PadThrottle/255.f:0.f));
    Move->SetBrakeInput((Flags&2)?1.f:(Fresh?Guest.PadBrake/255.f:0.f));
    const float KeyboardSteer=((Flags&8)?1.f:0.f)-((Flags&4)?1.f:0.f);
    Move->SetSteeringInput(Flags&12 ? KeyboardSteer : (Fresh?FMath::Clamp(Guest.PadSteer/127.f,-1.f,1.f):0.f));
    Move->SetHandbrakeInput((Flags&16)!=0);
    // Release motion while disconnected. Reliable trigger edges are sent only
    // on changes, so deleting the last edge here would break held input on resume.
    if(Fresh) RemoteTriggers(Guest);
}

