#include "CircuitOnline.h"
#include "Misc/ConfigCacheIni.h"

namespace
{
const TCHAR* RecordSection(int32 Format)
{
    static const TCHAR* Names[]={TEXT("DustCircuit.Driver.Solo"),TEXT("DustCircuit.Driver.Duos"),TEXT("DustCircuit.Driver.FiveVsFive")};
    return Names[FMath::Clamp(Format,0,2)];
}
}

void UCircuitSession::LoadDriverRecords()
{
    for(int32 I=0;I<3;++I) {
        auto& R=DriverRecords[I];
        GConfig->GetInt(RecordSection(I),TEXT("Finishes"),R.Finishes,GGameUserSettingsIni);
        GConfig->GetInt(RecordSection(I),TEXT("Wins"),R.Wins,GGameUserSettingsIni);
        GConfig->GetInt(RecordSection(I),TEXT("BestEliminations"),R.BestEliminations,GGameUserSettingsIni);
    }
    int32 Finishes=0,Wins=0;
    for(const auto& R:DriverRecords) {Finishes+=R.Finishes;Wins+=R.Wins;}
    Career.Load(Finishes,Wins);
}

void UCircuitSession::RecordFinish(const FCircuitMatchResult& Match)
{
    if(!Match.Valid()) return;
    auto& R=DriverRecords[Match.Format];
    ++R.Finishes;
    if(Match.Place==1) ++R.Wins;
    R.BestEliminations=FMath::Max(R.BestEliminations,Match.Kills);
    const auto* Section=RecordSection(Match.Format);
    GConfig->SetInt(Section,TEXT("Finishes"),R.Finishes,GGameUserSettingsIni);
    GConfig->SetInt(Section,TEXT("Wins"),R.Wins,GGameUserSettingsIni);
    GConfig->SetInt(Section,TEXT("BestEliminations"),R.BestEliminations,GGameUserSettingsIni);
    LastAward=Career.Settle(Match);
    Career.Save();
    GConfig->Flush(false,GGameUserSettingsIni);
}

