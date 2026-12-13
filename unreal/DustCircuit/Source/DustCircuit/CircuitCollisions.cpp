#include "CircuitRoyale.h"
#include "CircuitBodyDamage.h"
#include "CircuitField.h"
#include "CircuitPlanting.h"
#include "Components/PrimitiveComponent.h"
#include "WheeledVehiclePawn.h"

void ACircuitRoyale::ChassisHit(UPrimitiveComponent* Chassis,AActor* Other,UPrimitiveComponent* OtherPart,
    FVector Impulse,const FHitResult& Contact)
{
    if (Stage!=ECircuitStage::Racing || TeamsAlive<=1 || !Field || !Other || !OtherPart || !Contact.bBlockingHit) return;
    const int32 A=Rigs.IndexOfByPredicate([Chassis](const FCircuitRig& R){return R.Car.Get()==Chassis->GetOwner();});
    const int32 B=Rigs.IndexOfByPredicate([Other](const FCircuitRig& R){return R.Car.Get()==Other;});
    if (A==INDEX_NONE || A==B || !Rigs[A].Alive() || (B!=INDEX_NONE && !Rigs[B].Alive())) return;
    const bool Ram=B!=INDEX_NONE;
    if (!Ram && (OtherPart->IsSimulatingPhysics() || FMath::Abs(Contact.ImpactNormal.Z)>.65f)) return;
    auto& First=Rigs[A];
    const FVector P=Contact.ImpactPoint;
    FVector N=Contact.ImpactNormal.GetSafeNormal2D();
    const FVector TowardFirst=First.Position()-(Ram?Rigs[B].Position():P);
    if (FVector::DotProduct(N,TowardFirst)<0) N=-N;
    // Chaos has already resolved the contact when this delegate runs. Use the pre-step
    // velocities so matching speeds and sideways scrapes do not read as head-on crashes.
    const FVector Relative=First.ApproachVelocity-(Ram?Rigs[B].ApproachVelocity:FVector::ZeroVector);
    const float Closing=-FVector::DotProduct(Relative,N);
    const FCircuitRig::FContactKey Key(Other,Other->IsA<ACircuitPlanting>()?Contact.Item:INDEX_NONE);
    const auto* Last=First.RecentContacts.Find(Key);
    if (Last && Clock-*Last<.48f)
    {
        First.RecentContacts[Key]=Clock;
        if(Ram) Rigs[B].RecentContacts.FindOrAdd({First.Car.Get(),INDEX_NONE})=Clock;
        return;
    }
    if (Closing<80.f) return;
    First.RecentContacts.Add(Key,Clock);
    ECircuitDamageCause Cause=Ram?ECircuitDamageCause::Ram:ECircuitDamageCause::Wall;
    if(Ram) {Rigs[B].RecentContacts.Add({First.Car.Get(),INDEX_NONE},Clock); ++RamHits;}
    else {
        ++WallHits;
        if(Other->ActorHasTag(TEXT("CircuitTree"))) { ++First.TreeContacts; Cause=ECircuitDamageCause::Tree; }
        if(Other->ActorHasTag(TEXT("CircuitRock"))) { ++First.RockContacts; Cause=ECircuitDamageCause::Rock; }
    }
    const float Energy=FMath::Square(FMath::Clamp((Closing-385.f)/1540.f,0.f,1.28f));
    const float Severity=FMath::Clamp(Closing/2100.f,.055f,1.f);
    Field->CrashImpact(P,N,Severity,First.Car.Get(),Ram?Other:nullptr);
    const auto Loss=[&](int32 Id,FVector IntoContact)
    {
        const float Nose=FMath::Clamp(float(FVector::DotProduct(Rigs[Id].Car->GetActorForwardVector(),IntoContact)),0.f,1.f);
        return Energy*(Ram ? FMath::Lerp(35.f,20.f,Nose) : 42.f);
    };
    const bool Friendly=Ram && Allied(A,B);
    float DA=Friendly?0:Loss(A,-N), DB=Ram && !Friendly?Loss(B,N):0;
    // Resolve a simultaneous final ram by remaining hull. Exact ties use the match seed.
    if(Ram && AliveCount==2 && DA>=First.Hull && DB>=Rigs[B].Hull)
    {
        const float MarginA=First.Hull-DA, MarginB=Rigs[B].Hull-DB;
        const bool SaveA=MarginA==MarginB ? GetTypeHash(HashCombineFast(Seed,A))<GetTypeHash(HashCombineFast(Seed,B)) : MarginA>MarginB;
        if(SaveA) DA=FMath::Max(0.f,First.Hull-1.f); else DB=FMath::Max(0.f,Rigs[B].Hull-1.f);
    }
    auto Mark=[&](int32 Id,float Amount)
    {
        if (Amount>=.5f && Rigs[Id].BodyDamage.IsValid()) Rigs[Id].BodyDamage->Mark(P,Amount);
    };
    Mark(A,DA); if(Ram) Mark(B,DB);
    if(IsPlaytest() && CrashRecords.Num()<512)
        CrashRecords.Add({A,B,Closing,DA,DB,First.BodyDamage.IsValid() && First.BodyDamage->HasVisibleWear()});
    // Apply nonlethal damage before the knockout that could close the match.
    if(Ram && DB>0 && DB<Rigs[B].Hull) {Hurt(B,DB,A,ECircuitDamageCause::Ram,N); DB=0;}
    if(DA>0) Hurt(A,DA,B,Cause,-N);
    if(DB>0) Hurt(B,DB,A,ECircuitDamageCause::Ram,N);
}
