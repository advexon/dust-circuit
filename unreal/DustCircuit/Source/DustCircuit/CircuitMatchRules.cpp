#include "CircuitRoyale.h"
#include "CircuitBodyDamage.h"
#include "CircuitHUD.h"

const TCHAR* ACircuitRoyale::FormatName(ECircuitFormat Mode)
{
    switch(Mode) {
        case ECircuitFormat::Duos: return TEXT("Duos");
        case ECircuitFormat::FiveVsFive: return TEXT("5 vs 5");
        default: return TEXT("Solo");
    }
}
int32 ACircuitRoyale::TeamSize() const
{
    return Format==ECircuitFormat::Duos ? 2 : Format==ECircuitFormat::FiveVsFive ? 5 : 1;
}
FString ACircuitRoyale::TeamName(int32 Team)
{
    static const TCHAR* Names[]={TEXT("Amber"),TEXT("Cobalt"),TEXT("Jade"),TEXT("Violet"),TEXT("Crimson")};
    return Team>=0 && Team<UE_ARRAY_COUNT(Names) ? FString(Names[Team]) : FString::FromInt(Team+1);
}
bool ACircuitRoyale::Allied(int32 A,int32 B) const
{
    return Rigs.IsValidIndex(A) && Rigs.IsValidIndex(B) && Rigs[A].Team==Rigs[B].Team;
}
const TCHAR* ACircuitRoyale::ItemName(ECacheGear Kind)
{
    switch(Kind) {
        case ECacheGear::MissilePod: return TEXT("Missiles");
        case ECacheGear::Scatter: return TEXT("Scatter");
        case ECacheGear::Repair: return TEXT("Repair");
        default: return TEXT("Repeater");
    }
}
int32 FCircuitRig::FirstEmpty() const
{
    for(int I=0;I<SlotCount;++I) if(!Slots[I].Charges) return I;
    return INDEX_NONE;
}
int32 FCircuitRig::Occupied() const
{
    int Count=0;
    for(const auto& Slot:Slots) Count+=Slot.Charges>0;
    return Count;
}
int32 FCircuitRig::Ammo(ECacheGear Kind) const
{
    int Count=0;
    for(const auto& Slot:Slots) if(Slot.Gear==Kind) Count+=Slot.Charges;
    return Count;
}
void FCircuitRig::NextItem(int Direction)
{
    for(int Step=1;Step<=SlotCount;++Step) {
        const int I=(Selected+SlotCount+Direction*Step)%SlotCount;
        if(Slots[I].Charges>0) {Selected=I;return;}
    }
}
void ACircuitRoyale::DiscardItem(int32 Id)
{
    auto& R=Rigs[Id]; auto& Slot=R.Slots[R.Selected];
    if(!Slot.Charges) return;
    R.Discarded[int(Slot.Gear)]+=Slot.Charges;
    R.LootMessage=FString(TEXT("Discarded  "))+ItemName(Slot.Gear);
    R.LootFlashUntil=Clock+1.3f;
    Slot.Charges=0;R.NextItem();
    SyncLootMounts(R);
}
void ACircuitRoyale::PullTriggers(int32 Id,int32 Aim,uint8 Buttons,bool& Spent)
{
    if(Buttons & ACircuitDriver::Primary) Fire(Id,Aim,ECacheGear::Repeater,false);
    if(!(Buttons & (ACircuitDriver::Loot|ACircuitDriver::Keyboard))) {Spent=false;return;}
    if(Spent) return;
    auto& Pack=Rigs[Id].Slots[Rigs[Id].Selected];
    const int Before=Pack.Charges;
    if(Before || (Buttons & ACircuitDriver::Keyboard)) UseItem(Id,Aim);
    // Require a fresh press before using the next pack after depletion.
    Spent=Before>0 && Pack.Charges==0;
}

void ACircuitRoyale::UseItem(int32 Id,int32 Aim)
{
    auto& R=Rigs[Id];
    if(!R.Alive() || TeamsAlive<=1) return;
    auto& Slot=R.Slots[R.Selected];
    if(!Slot.Charges) {Fire(Id,Aim,ECacheGear::Repeater,false);return;}
    if(Slot.Gear==ECacheGear::Repair) {
        if(R.Hull>=100 || R.FireReady>Clock) return;
        const float Before=R.Hull;
        R.Hull=FMath::Min(100.f,R.Hull+38.f);R.FireReady=Clock+.6f;
        if(R.BodyDamage.IsValid()) R.BodyDamage->SetHull(R.Hull,R.Hull-Before);
        R.LootMessage=TEXT("Repair kit used");R.LootFlashUntil=Clock+1.4f;
        if(!Id) PlayCue(LootSound,R.Position(),.6f,.86f);
    } else if(Slot.Gear==ECacheGear::MissilePod) {
        if(R.MissileReady>Clock || !R.PodMount.IsValid()) return;
        LaunchMissile(Id,Aim);
    } else {
        if(R.FireReady>Clock) return;
        Fire(Id,Aim,Slot.Gear,true);
    }
    ++R.ItemsUsed[int(Slot.Gear)];
    if(--Slot.Charges==0) {R.NextItem(); SyncLootMounts(R);}
}
int32 ACircuitRoyale::TacticalSlot(int32 Id,int32 Aim) const
{
    const auto& R=Rigs[Id];
    const bool Target=Rigs.IsValidIndex(Aim);
    const float Range=Target ? FVector::Dist2D(R.Position(),Rigs[Aim].Position()) : 0.f;
    int Best=INDEX_NONE; float Score=-1;
    for(int I=0;I<R.SlotCount;++I) {
        const auto& Slot=R.Slots[I];
        if(!Slot.Charges) {if(Target && Score<.5f){Best=I;Score=.5f;}continue;}
        float Value=0;
        switch(Slot.Gear) {
            case ECacheGear::Repair: Value=R.Hull<=62 ? 12.f : 0.f;break;
            case ECacheGear::Scatter: Value=Target && Range<2900 ? 7.f : 0.f;break;
            case ECacheGear::MissilePod: Value=Target && R.MissileReady<=Clock && Range>1000 ? 8.f : Target && R.MissileReady<=Clock ? 2.f : 0.f;break;
            default: Value=Target ? 5.f : 0.f;break;
        }
        if(Value>0 && Value>Score){Score=Value;Best=I;}
    }
    return Best;
}

