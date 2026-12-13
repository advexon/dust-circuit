#include "CircuitRoyale.h"
#include "CircuitBodyDamage.h"
#include "CircuitField.h"
#include "CircuitPlanting.h"
#include "CircuitTimber.h"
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
    const bool Tree=!Ram && Other->ActorHasTag(TEXT("CircuitTree"));
    const bool Rock=!Ram && Other->ActorHasTag(TEXT("CircuitRock"));
    const int32 TreeIndex=Tree ? ACircuitTimber::ResolveTree(OtherPart,Contact.Item,P) : INDEX_NONE;
    const FCircuitRig::FContactKey Key(Other,Tree ? TreeIndex : Other->IsA<ACircuitPlanting>()?Contact.Item:INDEX_NONE);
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
    bool Broke=false;
    if(Ram) {Rigs[B].RecentContacts.Add({First.Car.Get(),INDEX_NONE},Clock); ++RamHits;}
    else {
        ++WallHits;
        if(Tree) {
            ++First.TreeContacts;
            Cause=ECircuitDamageCause::Tree;
            Broke=ACircuitTimber::TryBreak(OtherPart,TreeIndex,P,First.ApproachVelocity,Closing,First.Car.Get(),Field);
            if(Broke) ++First.TreeBreaks;
        }
        else if(Rock) { ++First.RockContacts; Cause=ECircuitDamageCause::Rock; }
    }
    const float Energy=FMath::Square(FMath::Clamp((Closing-385.f)/1540.f,0.f,1.28f));
    // A fast brush can score paint without crushing a bumper. Relative motion
    // along the surface only contributes a small, pressure-limited abrasion.
    const float Slide=(Relative+N*Closing).Size2D();
    const float Scrape=1.8f*FMath::Clamp((Slide-700.f)/1200.f,0.f,1.f)
        *FMath::Clamp((Closing-240.f)/400.f,0.f,1.f);
    const float Severity=FMath::Clamp(Closing/2100.f+.05f*Scrape,.055f,1.f)*(Broke?.52f:1.f);
    Field->CrashImpact(P,N,Severity,First.Car.Get(),Ram?Other:nullptr,Tree,Rock);
    const auto Loss=[&](int32 Id,FVector IntoContact)
    {
        // The tubular nose guard absorbs the most load. Side rails expose the
        // cabin and the rear exposes the engine. A snapped trunk yields early.
        const float Facing=FVector::DotProduct(Rigs[Id].Car->GetActorForwardVector(),IntoContact);
        const float Front=FMath::Max(0.f,Facing), Rear=FMath::Max(0.f,-Facing);
        const float Panel=Ram ? 38.f-18.f*Front-3.f*Rear : 51.f-10.f*Front-4.f*Rear;
        const float Resistance=Rock ? 1.08f : Tree ? .88f : 1.f;
        const float Load=Panel*Energy*Resistance+Scrape;
        const float Damage=Broke ? FMath::Min(10.f,Load*.24f) : Load;
        // Below the visible scuff threshold, do not keep shaving the hull or
        // replace the driver's impact cue with a secondary contact.
        return Damage<.5f ? 0.f : Damage;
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
        if (Amount>=.5f && Rigs[Id].BodyDamage.IsValid()) Rigs[Id].BodyDamage->Mark(P,Amount,Scrape*(Broke?.24f:1.f));
    };
    Mark(A,DA); if(Ram) Mark(B,DB);
    if(IsPlaytest() && CrashRecords.Num()<512)
        CrashRecords.Add({A,B,Closing,DA,DB,First.BodyDamage.IsValid() && First.BodyDamage->HasVisibleWear()});
    // Apply nonlethal damage before the knockout that could close the match.
    if(Ram && DB>0 && DB<Rigs[B].Hull) {Hurt(B,DB,A,ECircuitDamageCause::Ram,N); DB=0;}
    if(DA>0) Hurt(A,DA,B,Cause,-N);
    if(DB>0) Hurt(B,DB,A,ECircuitDamageCause::Ram,N);
}
