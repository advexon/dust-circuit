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
}

void UCircuitSession::RecordFinish(int32 Format,int32 Place,int32 Kills)
{
    if(Format<0 || Format>=3 || Place<1 || Place>10 || Kills<0) return;
    auto& R=DriverRecords[Format];
    ++R.Finishes;
    if(Place==1) ++R.Wins;
    R.BestEliminations=FMath::Max(R.BestEliminations,Kills);
    const auto* Section=RecordSection(Format);
    GConfig->SetInt(Section,TEXT("Finishes"),R.Finishes,GGameUserSettingsIni);
    GConfig->SetInt(Section,TEXT("Wins"),R.Wins,GGameUserSettingsIni);
    GConfig->SetInt(Section,TEXT("BestEliminations"),R.BestEliminations,GGameUserSettingsIni);
    GConfig->Flush(false,GGameUserSettingsIni);
}

