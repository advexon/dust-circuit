#include "CircuitHUD.h"
#include "CircuitInterface.h"
#include "CircuitOnline.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"

namespace
{
FString DurationText(float Seconds)
{
    const int32 Clock=FMath::Max(0,FMath::FloorToInt(Seconds));
    return FString::Printf(TEXT("%d:%02d"),Clock/60,Clock%60);
}
}

void ACircuitHUD::DrawResults(const FCircuitRaceView& Race,float S,bool Host)
{
    using namespace CircuitInterface;
    const auto& Local=Race.Rigs[Race.LocalId];
    if(!Race.Rigs.IsValidIndex(Race.Winner) || !Race.TeamPlace.IsValidIndex(Local.Team)) return;
    const auto& Winner=Race.Rigs[Race.Winner];
    const bool Solo=Race.TeamSize()==1;
    const int Rank=Race.TeamPlace[Local.Team];
    const auto Accent=Rank==1?Amber:Mint;
    const bool Pad=CastChecked<ACircuitDriver>(PlayerOwner)->UsingGamepad();
    const float L=(Canvas->SizeX/S-1200.f)*.5f,T=(Canvas->SizeY/S-664.f)*.5f;
    const auto Box=[&](float X,float Y,float W,float H,FLinearColor C){
        DrawRect(C,(L+X)*S,(T+Y)*S,W*S,H*S);
    };
    const auto Text=[&](const FString& Label,float X,float Y,float Size,FLinearColor C,FName Face=TEXT("Bold"),float Anchor=0.f){
        DrawLabel(Label,{L+X,T+Y},Size,S,C,Face,Anchor);
    };
    const FLinearColor Clear=Carbon.CopyWithNewOpacity(0.f);
    const FLinearColor Rule=Color(0x35404b);
    // Keep the final camera view at the margins. Thin table rules and a
    // single highlighted row make the driver's entry easy to pick out.
    DrawRect(Color(0x080c11,.87f),0,0,Canvas->SizeX,Canvas->SizeY);
    DrawScrim({0,T},{Canvas->SizeX/S,600},S,Color(0x0c1116,.35f),Carbon);
    for(int32 I=0;I<3;++I)
        DrawLine((L+3+I*9)*S,(T+35)*S,(L+12+I*9)*S,(T+10)*S,Amber,4*S);
    Text(TEXT("RACE REPORT"),40,2,34,Paper,TEXT("Bold Italic"));
    Text(Race.MatchTitle(),1200,13,18,Muted,TEXT("Bold"),1);
    Box(0,60,1200,523,Carbon);
    if(VenueArt.IsValidIndex(Race.Venue) && VenueArt[Race.Venue])
        DrawTexture(VenueArt[Race.Venue],L*S,(T+60)*S,342*S,222*S,.067,.0,.866,1.,FLinearColor::White,BLEND_Opaque);
    DrawScrim({L,T+60},{342,222},S,Color(0x090d12,.46f),Carbon);
    DrawScrim({L+262,T+60},{80,222},S,Clear,Carbon,true);
    Box(0,60,328,2,Accent);
    Text(Solo?TEXT("DRIVER PLACEMENT"):TEXT("SQUAD PLACEMENT"),20,80,15,Paper);
    const FString Place=FString::Printf(TEXT("%02d"),Rank);
    const float RankWidth=DrawLabel(Place,{L+12,T+90},95,S,Accent,TEXT("Bold Italic"));
    Text(FString::Printf(TEXT("/ %02d"),Race.TeamPlace.Num()),25+RankWidth,148,25,Paper);
    const FString Result=Rank==1?(Solo?TEXT("Victory"):TEXT("Squad victory")):
        (Solo?Winner.Name+TEXT(" wins"):Race.TeamName(Winner.Team)+TEXT(" squad wins"));
    Text(Result,19,198,26,Paper);
    Text(TEXT("Match time   ")+DurationText(Race.Clock),20,235,17,Muted,TEXT("Regular"));
    Box(20,272,288,1,Rule);
    Text(TEXT("DRIVER STATS"),20,287,15,Paper);
    const TCHAR* Captions[]={TEXT("Eliminations"),TEXT("Hits / shots"),TEXT("Crates broken"),TEXT("Distance"),TEXT("Survival time")};
    const float Metres=Local.DistanceDriven*.01f;
    const FString Values[]={FString::FromInt(Local.Kills),FString::Printf(TEXT("%d / %d"),Local.Hits,Local.Shots),
        FString::FromInt(Local.BoxesBroken),Metres>=1000?FString::Printf(TEXT("%.2f km"),Metres*.001f):FString::Printf(TEXT("%.0f m"),Metres),
        DurationText(Local.EliminatedAt>=0?Local.EliminatedAt:Race.Clock)};
    for(int I=0;I<5;++I){
        const float Row=315+I*30;
        Text(Captions[I],20,Row,18,Muted,TEXT("Regular"));
        Text(Values[I],308,Row-1,19,Paper,TEXT("Bold"),1);
    }
    Box(20,472,288,1,Rule);
    Text(Local.EliminatedAt<0?TEXT("Survived to the finish"):
        FString(TEXT("Eliminated by  "))+Local.EliminatedBy,20,490,18,Local.EliminatedAt<0?Mint:Paper);
    if(const auto* Session=GetGameInstance<UCircuitSession>()){
        const auto& Record=Session->DriverRecords[int32(Race.Format)];
        Text(FString::Printf(TEXT("Wins  %d      Finishes  %d"),Record.Wins,Record.Finishes),20,537,16,Muted);
    }

    Box(342,60,1,523,Rule);
    Text(TEXT("MAP REPLAY"),360,72,17,Paper);
    Text(TEXT("YOU"),545,74,14,Amber);
    if(!Solo) Text(TEXT("SQUAD"),596,74,14,Mint);
    Text(TEXT("RIVALS"),661,74,14,Danger);
    Text(TEXT("ZONE"),764,74,14,Ice,TEXT("Bold"),1);
    DrawReplay(Race,{L+360,T+99},S);

    Box(781,60,1,523,Rule);
    Text(TEXT("FINAL STANDINGS"),814,73,17,Paper);
    Text(TEXT("POS"),814,110,14,Muted);
    Text(TEXT("DRIVER"),875,110,14,Muted);
    if(!Solo) Text(TEXT("SQUAD"),1040,110,14,Muted);
    Text(TEXT("ELIMS"),1180,110,14,Muted,TEXT("Bold"),1);
    Box(812,136,372,1,Rule);
    int Row=0;
    for(int PlaceIndex=1;PlaceIndex<=Race.TeamPlace.Num();++PlaceIndex){
        const int Team=Race.TeamPlace.IndexOfByKey(PlaceIndex);
        if(Team==INDEX_NONE) continue;
        bool First=true;
        for(int I=0;I<Race.Rigs.Num();++I){
            const auto& R=Race.Rigs[I];
            if(R.Team!=Team) continue;
            const bool Mine=I==Race.LocalId;
            const float Y=144+Row*42;
            if(Mine){
                DrawScrim({L+806,T+Y},{384,39},S,Color(0x233938),Color(0x14272b),true);
                Box(806,Y,3,39,Mint);
            }else if(First && PlaceIndex>1){
                Box(812,Y-2,372,1,Rule);
            }
            if(First) Text(FString::Printf(TEXT("%02d"),PlaceIndex),815,Y+8,19,PlaceIndex==1?Amber:Muted);
            Text(R.Name,875,Y+8,18,Mine?Mint:Paper);
            if(Mine) Text(TEXT("YOU"),1021,Y+11,13,Mint,TEXT("Bold"),1);
            if(!Solo) Text(Race.TeamName(Team),1040,Y+9,17,R.Team==Local.Team?Mint:Muted,TEXT("Regular"));
            Text(FString::FromInt(R.Kills),1180,Y+7,20,Paper,TEXT("Bold"),1);
            First=false;
            ++Row;
        }
    }
    Box(0,599,1200,1,Rule);
    if(Host){
        PanelButton(TEXT("ResultReplay"),TEXT("Play again"),Pad?TEXT("A"):TEXT("ENTER"),{L,T+615},{246,47},S,true);
        PanelButton(TEXT("ResultDistricts"),TEXT("District selection"),Pad?TEXT("B"):TEXT("M"),{L+258,T+615},{230,47},S);
        PanelButton(TEXT("ResultQuit"),TEXT("Quit"),TEXT("Q"),{L+1062,T+615},{138,47},S);
    }else{
        PanelButton(TEXT("ResultDistricts"),TEXT("Leave match"),Pad?TEXT("B"):TEXT("M"),{L,T+615},{224,47},S);
        Text(TEXT("Waiting for the host to start a rematch"),246,626,17,Muted);
    }
}
