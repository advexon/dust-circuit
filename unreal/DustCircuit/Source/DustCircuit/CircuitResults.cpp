#include "CircuitHUD.h"
#include "CircuitInterface.h"
#include "CircuitOnline.h"
#include "CircuitSoundscape.h"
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
    Text(TEXT("DRIVER STATS"),20,283,15,Paper);
    const TCHAR* Captions[]={TEXT("Eliminations"),TEXT("Damage dealt"),TEXT("Hits / shots"),TEXT("Crates broken"),TEXT("Distance"),TEXT("Survival time")};
    const float Metres=Local.DistanceDriven*.01f;
    const FString Values[]={FString::FromInt(Local.Kills),FString::FromInt(FMath::RoundToInt(Local.DamageDealt)),FString::Printf(TEXT("%d / %d"),Local.Hits,Local.Shots),
        FString::FromInt(Local.BoxesBroken),Metres>=1000?FString::Printf(TEXT("%.2f km"),Metres*.001f):FString::Printf(TEXT("%.0f m"),Metres),
        DurationText(Local.EliminatedAt>=0?Local.EliminatedAt:Race.Clock)};
    for(int I=0;I<UE_ARRAY_COUNT(Captions);++I){
        const float Row=307+I*25;
        Text(Captions[I],20,Row,17,Muted,TEXT("Regular"));
        Text(Values[I],308,Row-1,18,Paper,TEXT("Bold"),1);
    }
    Box(20,493,288,1,Rule);
    Text(Local.EliminatedAt<0?TEXT("Survived to the finish"):
        FString(TEXT("Eliminated by  "))+Local.EliminatedBy,20,463,17,Local.EliminatedAt<0?Mint:Paper);
    if(const auto* Session=GetGameInstance<UCircuitSession>()){
        const auto& Record=Session->DriverRecords[int32(Race.Format)];
        Text(FString::Printf(TEXT("Wins %d   Starts %d"),Record.Wins,Record.Finishes),308,284,14,Muted,TEXT("Regular"),1);
        const auto& Award=Session->LastAward;
        const double Now=GetWorld()->GetTimeSeconds();
        if(ReportSeen<0.) ReportSeen=Now;
        // Count the points in quickly, then leave the settled total on screen.
        const float Fill=FMath::InterpEaseInOut(0.f,1.f,FMath::Clamp(float(Now-ReportSeen-.12)/.6f,0.f,1.f),2.f);
        const int32 Points=FMath::RoundToInt(FMath::Lerp(float(Award.Before),float(Award.After),Fill));
        int32 Into=0,Span=1;
        const int32 Level=FCircuitCareer::LevelAt(Points,&Into,&Span);
        const bool Promoted=Level>FCircuitCareer::LevelAt(Award.Before);
        if(Promoted && !PlayedLevelUp) {
            PlayedLevelUp=true;
            if(auto* Audio=GetWorld()->GetSubsystem<UCircuitSoundscape>()) Audio->Combat(ECircuitCue::LevelUp);
        }
        Box(20,507,38,36,Amber);
        Box(22,509,34,32,Carbon);
        Text(FString::FromInt(Level),39,513,23,Amber,TEXT("Bold"),.5f);
        Text(FString(FCircuitCareer::Title(Level)).ToUpper(),70,506,17,Paper);
        Text(FString::Printf(TEXT("+%d XP"),FMath::RoundToInt(Award.Total*Fill)),308,505,19,Amber,TEXT("Bold"),1);
        Box(70,532,238,5,Rule);
        Box(70,532,238*FMath::Clamp(float(Into)/Span,0.f,1.f),5,Amber);
        Text(Promoted?TEXT("LEVEL UP"):Level>=FCircuitCareer::MaxLevel?TEXT("TOP LEVEL"):TEXT("NEXT LEVEL"),70,545,13,Promoted?Mint:Muted);
        Text(FString::Printf(TEXT("%d / %d"),Into,Span),308,545,13,Muted,TEXT("Bold"),1);

        // Itemise the award between the report's two action groups.
        const float Left=Host?510.f:590.f,Right=Host?1040.f:1200.f;
        float X=Left;
        for(const auto& Item:Award.Lines) {
            const FString Value=FString::Printf(TEXT("%+d"),Item.Xp);
            const float Name=DrawLabel(Item.Label,{L+X,T+617},13,S,Muted,TEXT("Bold"));
            const float Number=DrawLabel(Value,{L+X,T+633},17,S,Item.Label==TEXT("Contracts")?Mint:Paper,TEXT("Bold"));
            X+=FMath::Max(Name,Number)+15.f;
            if(X>Right-40.f) break;
        }
        if(!Award.Completed.IsEmpty())
            Text(TEXT("Contract complete:  ")+FString::Join(Award.Completed,TEXT(",  ")),Left,655,14,Mint);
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
