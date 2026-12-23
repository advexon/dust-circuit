#include "CircuitOnline.h"
#include "CircuitField.h"
#include "WheeledVehiclePawn.h"
#include "Net/UnrealNetwork.h"
#include "EngineUtils.h"
#include "Components/StaticMeshComponent.h"
#include "Kismet/GameplayStatics.h"

const ACircuitField* ACircuitOnlineState::GetField() const { return Field.Get(); }

ACircuitOnlineState::ACircuitOnlineState()
{
    PrimaryActorTick.bCanEverTick=true;
    SetNetUpdateFrequency(12);
}
void ACircuitOnlineState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
#define STATE(FieldName) DOREPLIFETIME(ACircuitOnlineState,FieldName)
    STATE(Drivers);STATE(Boxes);STATE(Places);STATE(Events);STATE(Stage);STATE(Format);STATE(BotDifficulty);STATE(Venue);STATE(SupplySite);
    STATE(Remaining);STATE(Teams);STATE(Winner);STATE(Humans);STATE(Lobby);STATE(Clock);STATE(Countdown);
    STATE(Center);STATE(Forecast);STATE(Radius);STATE(NextRadius);STATE(Seconds);STATE(DuelIn);STATE(StormDamage);STATE(Phase);STATE(Closing);
#undef STATE
}
void ACircuitOnlineState::Tick(float Dt)
{
    Super::Tick(Dt);
    if(GetNetMode()==NM_Client && Field.IsValid() && Stage==uint8(ECircuitStage::Racing))
        for(const auto& D:Drivers)
            if((D.Boost&FOnlineRig::Active) && D.Hull>0 && IsValid(D.Car.Get()))
                Field->BoostWake(D.Car.Get(),1.f);
    if(GetNetMode()==NM_Standalone || GetWorld()->GetTimeSeconds()<PublishAt) return;
    PublishAt=GetWorld()->GetTimeSeconds()+.1f;
    if(auto* G=GetWorld()->GetAuthGameMode<ACircuitRoyale>()){
        Stage=uint8(G->Stage);Format=uint8(G->Format);Venue=G->Venue;SupplySite=G->SupplySite;Remaining=G->AliveCount;
        BotDifficulty=uint8(G->GetActiveBotDifficulty());
        Teams=G->TeamsAlive;Winner=G->Winner;Humans=GetWorld()->GetNumPlayerControllers();Lobby=G->WaitingForGrid;
        Clock=G->Clock;Countdown=G->Countdown;Places=G->TeamPlace;
        const auto& Z=G->Zone;Center=Z.Center;Forecast=Z.Forecast;Radius=Z.Radius;NextRadius=Z.NextRadius;
        Seconds=Z.Seconds;DuelIn=Z.DuelIn;StormDamage=Z.Damage;Phase=Z.Phase;Closing=Z.Closing;
        Events.Reset();for(const auto& E:G->Feed)Events.Add(E.Text);
        Drivers.SetNum(G->Rigs.Num());
        for(int I=0;I<Drivers.Num();++I){
            auto& D=Drivers[I];const auto& R=G->Rigs[I];
            D.Car=R.Car.Get();D.Name=R.Name;D.Team=R.Team;D.Hull=R.Hull;D.Kills=R.Kills;D.Place=R.Place;
            D.Boost=FMath::RoundToInt(R.BoostCharge) |
                (R.BoostActive && R.Alive() && G->Stage==ECircuitStage::Racing?FOnlineRig::Active:0) |
                (R.BoostLocked?FOnlineRig::LockedOut:0);
            D.EliminatedAt=R.EliminatedAt;
            D.EliminatedBy=R.EliminatedBy;
            if(G->Stage==ECircuitStage::Results || !R.Alive()) D.FinalMetres=FMath::RoundToInt(R.DistanceDriven*.01f);
            D.Shots=R.Shots;D.Hits=R.Hits;D.Selected=R.Selected;D.Locked=R.Target;D.Boxes=R.BoxesBroken;
            auto Pack=[](const FCircuitItem& S){return uint16((int(S.Gear)<<8)|FMath::Clamp(S.Charges,0,255));};
            D.Slot0=Pack(R.Slots[0]);D.Slot1=Pack(R.Slots[1]);D.Slot2=Pack(R.Slots[2]);
            D.Damage=FMath::RoundToInt(R.DamageDealt);D.Strike=R.Strike;
            D.DamageCue=R.DamageCue;D.LastConfirm=R.LastConfirm;D.LootUntil=R.LootFlashUntil;D.LootMessage=R.LootMessage;
        }
        Boxes.SetNum(G->Caches.Num());
        for(int I=0;I<Boxes.Num();++I){const auto& C=G->Caches[I];Boxes[I].Position=C.Position;Boxes[I].Salvage=C.IsSalvage;Boxes[I].Available=C.Available;}
        return;
    }
    // Refresh unresolved actor references periodically, even when the clock is stopped.
    RefreshDisplay();
    RefreshField();
}
void ACircuitOnlineState::RefreshDisplay()
{
    DisplayClock=Clock;
    DisplayStage=Stage;
    DisplayRigs.SetNum(Drivers.Num());
    for(int I=0;I<Drivers.Num();++I){
        const auto& D=Drivers[I];auto& R=DisplayRigs[I];
        // Actor visibility replicates separately from the chassis collision
        // settings. Also retire pawns that resolve after their knockout.
        const bool Retire=D.Hull<=0 && IsValid(D.Car.Get()) &&
            (R.Hull>0 || R.Car.Get()!=D.Car.Get() || D.Car->GetActorEnableCollision());
        R.Car=D.Car;R.Name=D.Name;R.Team=D.Team;
        if(Retire && GetNetMode()==NM_Client) R.RetireChassis();
        R.EliminatedAt=D.EliminatedAt;
        R.EliminatedBy=D.EliminatedBy;
        R.BoostCharge=D.Boost&255;
        R.BoostActive=(D.Boost&FOnlineRig::Active)!=0;
        R.BoostLocked=(D.Boost&FOnlineRig::LockedOut)!=0;
        R.DistanceDriven=D.FinalMetres*100.f;
        R.Hull=D.Hull;R.Kills=D.Kills;R.Place=D.Place;R.Shots=D.Shots;R.Hits=D.Hits;R.BoxesBroken=D.Boxes;R.Selected=D.Selected;
        const uint16 Slots[]={D.Slot0,D.Slot1,D.Slot2};
        for(int K=0;K<3;++K) R.Slots[K]={ECacheGear(Slots[K]>>8),Slots[K]&255};
        R.DamageDealt=D.Damage;R.Strike=D.Strike;
        R.DamageCue=D.DamageCue;R.LastConfirm=D.LastConfirm;R.LootFlashUntil=D.LootUntil;R.LootMessage=D.LootMessage;
    }
    DisplayBoxes.SetNum(Boxes.Num());
    for(int I=0;I<Boxes.Num();++I){DisplayBoxes[I].Position=Boxes[I].Position;DisplayBoxes[I].Available=Boxes[I].Available;DisplayBoxes[I].IsSalvage=Boxes[I].Salvage;}
    DisplayFeed.Reset();for(const auto& Event:Events)DisplayFeed.Add({Event,Clock+1});
}
void ACircuitOnlineState::RefreshField()
{
    if(!Field.IsValid())for(TActorIterator<ACircuitField> It(GetWorld());It;++It){
        Field=*It;TArray<AActor*> Ground;UGameplayStatics::GetAllActorsWithTag(this,TEXT("DistrictGround"),Ground);
        for(auto* A:Ground) if(auto* C=A->FindComponentByClass<UStaticMeshComponent>()) {
            Field->Surfaces.Add(C);
            if(!Field->Ground || A->ActorHasTag(TEXT("PrimaryRoad"))) Field->Ground=C;
        }
        break;
    }
    auto* P=Cast<ACircuitOnlineDriver>(GetWorld()->GetFirstPlayerController());
    if(Field.IsValid() && P && DisplayRigs.IsValidIndex(P->Watched)){
        const auto V=View(P->Seat,P->Watched,P->Waypoint,P->Chart,P->Wide);
        Field->SetClimate(Venue);
        Field->SetBoundary(V.Zone,V.Outside(P->Watched));
    }
}
FCircuitRaceView ACircuitOnlineState::View(int32 Seat,int32 Watched,int32 Waypoint,bool Chart,bool Wide,int32 SquadSite)
{
    // Replication may advance between the 10 Hz field tick and DrawHUD. Never
    // pair a final clock and placement with the previous frame's surviving cars.
    if(DisplayStage!=Stage || DisplayClock!=Clock || DisplayRigs.Num()!=Drivers.Num()) RefreshDisplay();
    FCircuitZone Z;Z.Center=Center;Z.Forecast=Forecast;Z.Radius=Radius;Z.NextRadius=NextRadius;
    Z.Seconds=Seconds;Z.DuelIn=DuelIn;Z.Damage=StormDamage;Z.Phase=Phase;Z.Closing=Closing;
    return {DisplayRigs,DisplayBoxes,ACircuitRoyale::PreviewSites(Venue),DisplayFeed,Places,Z,ECircuitStage(Stage),
        ECircuitFormat(Format),Venue,Seat,Watched,Waypoint,Remaining,Teams,Winner,Drivers.IsValidIndex(Seat)?Drivers[Seat].Locked:-1,
        Clock,Countdown,Chart,Wide,SupplySite,SquadSite,ECircuitBotDifficulty(BotDifficulty)};
}

