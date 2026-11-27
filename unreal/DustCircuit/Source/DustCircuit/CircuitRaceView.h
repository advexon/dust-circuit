#pragma once
#include "CircuitRoyale.h"

// Read-only inputs to the race HUD. The host reads its simulation; a guest reads replicated state.
struct FCircuitRaceView
{
    const TArray<FCircuitRig>& Rigs;
    const TArray<FCircuitCache>& Caches;
    const TArray<ACircuitRoyale::FSite>& Sites;
    const TArray<FCircuitFeed>& Feed;
    const TArray<int32>& TeamPlace;
    FCircuitZone Zone;
    ECircuitStage Stage;
    ECircuitFormat Format;
    int32 Venue, LocalId, Watched, Waypoint, AliveCount, TeamsAlive, Winner, Lock;
    float Clock, Countdown;
    bool ShowAtlas, WideMinimap;
    int32 SupplySite=INDEX_NONE, SquadSite=INDEX_NONE;
    ECircuitBotDifficulty BotDifficulty=ECircuitBotDifficulty::Medium;
    FString MatchTitle() const {
        FString Title=FString::Printf(TEXT("%s  /  %s"),VenueName(Venue),FormatName(Format));
        if(Format==ECircuitFormat::Solo)
            Title+=FString::Printf(TEXT("  /  %s"),ACircuitRoyale::BotDifficultyName(BotDifficulty));
        return Title.ToUpper();
    }
    int32 RouteSite() const {
        if(Sites.IsValidIndex(Waypoint)) return Waypoint;
        return Sites.IsValidIndex(SquadSite)?SquadSite:SupplySite;
    }
    static const TCHAR* VenueName(int32 I){return ACircuitRoyale::VenueName(I);}
    static const TCHAR* FormatName(ECircuitFormat F){return ACircuitRoyale::FormatName(F);}
    static const TCHAR* ItemName(ECacheGear G){return ACircuitRoyale::ItemName(G);}
    static FString TeamName(int32 T){return ACircuitRoyale::TeamName(T);}
    int32 TeamSize() const {return Format==ECircuitFormat::Solo?1:Format==ECircuitFormat::Duos?2:5;}
    bool Allied(int32 A,int32 B) const {return Rigs.IsValidIndex(A)&&Rigs.IsValidIndex(B)&&Rigs[A].Team==Rigs[B].Team;}
    bool Outside(int32 I) const {return Zone.Radius<=0 || FVector2D::Distance(FVector2D(Rigs[I].Position()),Zone.Center)>Zone.Radius;}
};

