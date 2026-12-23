#pragma once
#include "CoreMinimal.h"

// The facts of one finished match. The host reads its simulation and a guest
// reads replicated state, so both drivers are paid by the same rules.
struct FCircuitMatchResult
{
    int32 Format=0, Place=0, Teams=0, Kills=0, Hits=0, Crates=0;
    int32 Difficulty=1;
    float Damage=0.f, Metres=0.f, Seconds=0.f;
    bool Valid() const {
        return Format>=0 && Format<3 && Teams>=2 && Teams<=10 && Place>=1 && Place<=Teams && Kills>=0;
    }
};

struct FCircuitAward
{
    struct FLine { FString Label; int32 Xp=0; };
    TArray<FLine> Lines;
    TArray<FString> Completed;
    int32 Total=0, Before=0, After=0;
};

struct FCircuitContract
{
    int32 Card=INDEX_NONE, Progress=0;
};

class FCircuitCareer
{
public:
    static constexpr int32 MaxLevel=50, Slots=3;
    void Load(int32 PastFinishes,int32 PastWins);
    void Save() const;
    FCircuitAward Settle(const FCircuitMatchResult& Match);

    int32 Xp() const { return Points; }
    // The level reached at a point total, with progress toward the next one.
    static int32 LevelAt(int32 Total,int32* Into=nullptr,int32* Span=nullptr);
    static const TCHAR* Title(int32 Level);
    static FString Describe(const FCircuitContract& Contract);
    static FString Count(const FCircuitContract& Contract);
    static int32 Goal(const FCircuitContract& Contract);
    static int32 Reward(const FCircuitContract& Contract);
    const FCircuitContract& Contract(int32 Slot) const { return Active[Slot]; }

private:
    int32 Points=0, NextCard=0;
    FCircuitContract Active[Slots];
    void Deal(int32 Slot);
};
