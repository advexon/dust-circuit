#include "CircuitOnline.h"
#include "CircuitBodyDamage.h"
#include "CircuitLivery.h"
#include "Engine/World.h"
#include "Misc/ConfigCacheIni.h"

namespace
{
    constexpr const TCHAR* PlayerSection=TEXT("DustCircuit.Player");
    constexpr const TCHAR* PaintKey=TEXT("BuggyLivery");
}

void UCircuitSession::LoadLivery()
{
    int32 Saved=0;
    GConfig->GetInt(PlayerSection,PaintKey,Saved,GGameUserSettingsIni);
    SelectedLivery=CircuitLivery::Clamp(Saved);
}

void UCircuitSession::SetLivery(int32 Index)
{
    if(Index!=CircuitLivery::Clamp(Index) || Index==SelectedLivery) return;
    SelectedLivery=Index;
    GConfig->SetInt(PlayerSection,PaintKey,Index,GGameUserSettingsIni);
    GConfig->Flush(false,GGameUserSettingsIni);
}

int32 ACircuitRoyale::GetSelectedLivery() const
{
    const auto* Session=GetGameInstance<UCircuitSession>();
    return Session ? Session->GetLivery() : 0;
}

void ACircuitRoyale::SetSelectedLivery(int32 Index)
{
    if(auto* Session=GetGameInstance<UCircuitSession>()) Session->SetLivery(Index);
}

int32 ACircuitRoyale::GridLivery(int32 Seat) const
{
    if(const auto* Guest=RemoteSeats.FindRef(Seat).Get(); Guest && Guest->RequestedLivery!=INDEX_NONE)
        return Guest->RequestedLivery;
    return (GetSelectedLivery()+Seat)%CircuitLivery::Count;
}

void ACircuitOnlineDriver::ServerChooseLivery_Implementation(uint8 Index)
{
    if(auto* Race=GetWorld()->GetAuthGameMode<ACircuitRoyale>()) Race->RemoteLivery(*this,Index);
}

void ACircuitRoyale::RemoteLivery(ACircuitOnlineDriver& Guest,uint8 Index)
{
    if(Index>=CircuitLivery::Count || RemoteSeats.FindRef(Guest.Seat).Get()!=&Guest) return;
    Guest.RequestedLivery=Index;
    if(Rigs.IsValidIndex(Guest.Seat) && Rigs[Guest.Seat].BodyDamage.IsValid())
        Rigs[Guest.Seat].BodyDamage->SetLivery(Index);
}
