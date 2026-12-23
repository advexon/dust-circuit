#include "CircuitCareer.h"
#include "Misc/ConfigCacheIni.h"

namespace
{
constexpr const TCHAR* CareerSection=TEXT("DustCircuit.Career");
constexpr int32 PointCeiling=10000000;

enum class EGoal : uint8 { Eliminate, Damage, Crates, Distance, Podium, Finish, Hits, Win, Survive, Spree };
struct FCard { EGoal Goal; int32 Target; int32 Reward; const TCHAR* Text; };

// Neighbouring cards never share a goal, so three consecutive deals always differ.
const FCard Deck[]={
    {EGoal::Eliminate,5,200,TEXT("Eliminate 5 rivals")},
    {EGoal::Crates,12,120,TEXT("Break 12 crates")},
    {EGoal::Distance,6000,120,TEXT("Drive 6 km")},
    {EGoal::Damage,600,180,TEXT("Deal 600 damage")},
    {EGoal::Podium,2,180,TEXT("Finish top half twice")},
    {EGoal::Survive,600,140,TEXT("Survive 10 minutes")},
    {EGoal::Hits,40,150,TEXT("Land 40 hits")},
    {EGoal::Win,1,300,TEXT("Win a match")},
    {EGoal::Finish,4,140,TEXT("Finish 4 matches")},
    {EGoal::Spree,1,220,TEXT("3 eliminations in a match")},
    {EGoal::Crates,20,180,TEXT("Break 20 crates")},
    {EGoal::Eliminate,10,340,TEXT("Eliminate 10 rivals")},
    {EGoal::Distance,15000,240,TEXT("Drive 15 km")},
    {EGoal::Damage,1500,360,TEXT("Deal 1,500 damage")},
    {EGoal::Win,3,700,TEXT("Win 3 matches")}
};
constexpr int32 DeckSize=UE_ARRAY_COUNT(Deck);

int32 ReadInt(const TCHAR* Key,int32 Fallback)
{
    int32 Value=Fallback;
    GConfig->GetInt(CareerSection,Key,Value,GGameUserSettingsIni);
    return Value;
}

int32 Earned(EGoal Goal,const FCircuitMatchResult& M)
{
    switch(Goal) {
    case EGoal::Eliminate: return M.Kills;
    case EGoal::Damage: return FMath::FloorToInt(M.Damage);
    case EGoal::Crates: return M.Crates;
    case EGoal::Distance: return FMath::FloorToInt(M.Metres);
    case EGoal::Podium: return M.Place*2<=M.Teams ? 1 : 0;
    case EGoal::Finish: return 1;
    case EGoal::Hits: return M.Hits;
    case EGoal::Win: return M.Place==1 ? 1 : 0;
    case EGoal::Survive: return FMath::FloorToInt(M.Seconds);
    case EGoal::Spree: return M.Kills>=3 ? 1 : 0;
    }
    return 0;
}
}

int32 FCircuitCareer::LevelAt(int32 Total,int32* Into,int32* Span)
{
    int32 Level=1, Left=FMath::Max(0,Total), Need=400;
    while(Level<MaxLevel && Left>=Need) {
        Left-=Need;
        ++Level;
        Need=400+75*(Level-1);
    }
    if(Level==MaxLevel) Left=Need;
    if(Into) *Into=Left;
    if(Span) *Span=Need;
    return Level;
}

const TCHAR* FCircuitCareer::Title(int32 Level)
{
    struct FRank { int32 From; const TCHAR* Name; };
    static const FRank Ranks[]={{50,TEXT("Circuit Legend")},{40,TEXT("Storm Marshal")},{32,TEXT("Champion")},{25,TEXT("Ace")},
        {18,TEXT("Veteran")},{12,TEXT("Contender")},{7,TEXT("Privateer")},{3,TEXT("Scrapper")}};
    for(const auto& Rank:Ranks) if(Level>=Rank.From) return Rank.Name;
    return TEXT("Rookie");
}

FString FCircuitCareer::Describe(const FCircuitContract& C) { return Deck[C.Card].Text; }
FString FCircuitCareer::Count(const FCircuitContract& C)
{
    const auto& Card=Deck[C.Card];
    if(Card.Goal==EGoal::Distance) return FString::Printf(TEXT("%.1f / %d km"),C.Progress*.001f,Card.Target/1000);
    if(Card.Goal==EGoal::Survive) return FString::Printf(TEXT("%d:%02d / %d:00"),C.Progress/60,C.Progress%60,Card.Target/60);
    return FString::Printf(TEXT("%d / %d"),C.Progress,Card.Target);
}
int32 FCircuitCareer::Goal(const FCircuitContract& C) { return Deck[C.Card].Target; }
int32 FCircuitCareer::Reward(const FCircuitContract& C) { return Deck[C.Card].Reward; }

void FCircuitCareer::Deal(int32 Slot)
{
    // Skip a goal another slot is already tracking. There are more goals than slots.
    for(int32 Tries=0;Tries<DeckSize;++Tries) {
        const int32 Card=NextCard;
        NextCard=(NextCard+1)%DeckSize;
        bool Clash=false;
        for(int32 I=0;I<Slots;++I)
            Clash|=I!=Slot && Active[I].Card!=INDEX_NONE && Deck[Active[I].Card].Goal==Deck[Card].Goal;
        if(Clash) continue;
        Active[Slot]={Card,0};
        return;
    }
}

void FCircuitCareer::Load(int32 PastFinishes,int32 PastWins)
{
    // Drivers with a record from an earlier release start with credit for it.
    const int32 Credit=FMath::Clamp(PastFinishes,0,2000)*180+FMath::Clamp(PastWins,0,2000)*220;
    Points=FMath::Clamp(ReadInt(TEXT("Xp"),Credit),0,PointCeiling);
    NextCard=ReadInt(TEXT("NextContract"),0);
    if(NextCard<0 || NextCard>=DeckSize) NextCard=0;
    for(int32 I=0;I<Slots;++I) {
        const int32 Card=ReadInt(*FString::Printf(TEXT("Contract%d"),I),INDEX_NONE);
        const int32 Progress=ReadInt(*FString::Printf(TEXT("Progress%d"),I),0);
        Active[I]={};
        if(Card>=0 && Card<DeckSize) Active[I]={Card,FMath::Clamp(Progress,0,Deck[Card].Target-1)};
    }
    for(int32 I=0;I<Slots;++I) if(Active[I].Card==INDEX_NONE) Deal(I);
}

void FCircuitCareer::Save() const
{
    GConfig->SetInt(CareerSection,TEXT("Xp"),Points,GGameUserSettingsIni);
    GConfig->SetInt(CareerSection,TEXT("NextContract"),NextCard,GGameUserSettingsIni);
    for(int32 I=0;I<Slots;++I) {
        GConfig->SetInt(CareerSection,*FString::Printf(TEXT("Contract%d"),I),Active[I].Card,GGameUserSettingsIni);
        GConfig->SetInt(CareerSection,*FString::Printf(TEXT("Progress%d"),I),Active[I].Progress,GGameUserSettingsIni);
    }
}

FCircuitAward FCircuitCareer::Settle(const FCircuitMatchResult& M)
{
    FCircuitAward Award;
    Award.Before=Award.After=Points;
    if(!M.Valid()) return Award;
    auto Pay=[&](const FString& Label,int32 Xp) {
        if(Xp==0) return;
        Award.Lines.Add({Label,Xp});
        Award.Total+=Xp;
    };
    Pay(TEXT("Finish"),100);
    Pay(TEXT("Placement"),FMath::RoundToInt(180.f*(M.Teams-M.Place)/(M.Teams-1)));
    if(M.Place==1) Pay(TEXT("Victory"),200);
    Pay(TEXT("Eliminations"),50*M.Kills);
    Pay(TEXT("Damage"),FMath::Clamp(FMath::FloorToInt(M.Damage*.25f),0,250));
    Pay(TEXT("Crates"),5*FMath::Clamp(M.Crates,0,20));
    // Only solo grids choose a bot difficulty. Squads always pay the standard rate.
    if(M.Format==0 && M.Difficulty!=1)
        Pay(M.Difficulty>1?TEXT("Hard bots"):TEXT("Easy bots"),FMath::RoundToInt(Award.Total*(M.Difficulty>1?.25f:-.25f)));
    int32 Bonus=0;
    for(int32 I=0;I<Slots;++I) {
        auto& Slot=Active[I];
        const FCard& Card=Deck[Slot.Card];
        Slot.Progress=FMath::Min(Card.Target,Slot.Progress+Earned(Card.Goal,M));
        if(Slot.Progress<Card.Target) continue;
        Bonus+=Card.Reward;
        Award.Completed.Add(Card.Text);
        Deal(I);
    }
    Pay(TEXT("Contracts"),Bonus);
    Points=FMath::Min(PointCeiling,Points+Award.Total);
    Award.After=Points;
    return Award;
}
