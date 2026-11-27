#include "CircuitOnline.h"
#include "Engine/World.h"

int32 ACircuitRoyale::SquadOrderFor(int32 Driver) const
{
    if(TeamSize()==1 || !Rigs.IsValidIndex(Driver)) return INDEX_NONE;
    const auto* Order=SquadOrders.Find(Rigs[Driver].Team);
    return Order && Clock<Order->Expires ? Order->Site : INDEX_NONE;
}

void ACircuitRoyale::CallSquadRally(int32 Driver,int32 PinnedLandmark)
{
    if((Stage!=ECircuitStage::Racing && Stage!=ECircuitStage::Countdown) ||
       TeamSize()==1 || !Rigs.IsValidIndex(Driver) || !Rigs[Driver].Alive() ||
       (PinnedLandmark!=INDEX_NONE && !Sites.IsValidIndex(PinnedLandmark))) return;
    const auto& Rig=Rigs[Driver];
    const int32 Current=SquadOrderFor(Driver);
    auto& Order=SquadOrders.FindOrAdd(Rig.Team);
    if(Clock-Order.Changed<.4f) return;
    if(Current!=INDEX_NONE && (PinnedLandmark==INDEX_NONE || PinnedLandmark==Current)) {
        Order.Site=INDEX_NONE; Order.Changed=Clock;
        ++SquadOrderCancels;
        return;
    }
    int32 Site=PinnedLandmark==INDEX_NONE?SupplySite:PinnedLandmark;
    if(!Sites.IsValidIndex(Site)) {
        double Best=DBL_MAX;
        for(int32 I=0;I<Sites.Num();++I) {
            const double Distance=FVector::DistSquared2D(Sites[I].Position,Rig.Position());
            if(Distance<Best) {Best=Distance; Site=I;}
        }
    }
    if(!Sites.IsValidIndex(Site)) return;
    Order.Site=Site; Order.Caller=Driver; Order.Changed=Clock; Order.Expires=Clock+60.f;
    ++SquadOrderCalls;
}

void ACircuitRoyale::RemoteSquad(ACircuitOnlineDriver& Guest,int32 Site)
{
    if(RemoteSeats.FindRef(Guest.Seat).Get()==&Guest) CallSquadRally(Guest.Seat,Site);
}

void ACircuitOnlineDriver::ServerCallSquad_Implementation(int32 PinnedLandmark)
{
    if(auto* Game=GetWorld()->GetAuthGameMode<ACircuitRoyale>()) Game->RemoteSquad(*this,PinnedLandmark);
}
