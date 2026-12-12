#include "CircuitHUD.h"
#include "CircuitInterface.h"
#include "CircuitRaceView.h"
#include "Engine/Canvas.h"
#include "WheeledVehiclePawn.h"

namespace
{
FString RaceDistance(double Centimetres)
{
    return Centimetres>=100000. ? FString::Printf(TEXT("%.1f km"),Centimetres/100000.) :
        FString::Printf(TEXT("%d m"),FMath::CeilToInt(FMath::Max(0.,Centimetres)*.01));
}
}

void ACircuitHUD::DrawRaceStatus(const FCircuitRaceView& Race,float S)
{
    using namespace CircuitInterface;
    const float W=Canvas->SizeX/S;
    const auto& Local=Race.Rigs[Race.LocalId];
    const auto& Watched=Race.Rigs[Race.Watched];
    const FVector2D Position(Watched.Position());
    const auto& Zone=Race.Zone;
    auto Box=[&](float X,float Y,float Width,float Height,FLinearColor Tint){
        DrawRect(Tint,X*S,Y*S,Width*S,Height*S);
    };
    auto Label=[&](const FString& Text,float X,float Y,float Size,FLinearColor Tint,float Anchor=0.f){
        DrawLabel(Text,{X,Y},Size,S,Tint,TEXT("Bold"),Anchor);
    };
    auto Line=[&](FVector2D A,FVector2D B,FLinearColor Tint,float Thickness){
        DrawLine(A.X*S,A.Y*S,B.X*S,B.Y*S,Tint,Thickness*S);
    };

    // Match identity and live standings. Keep all team rows readable against snow.
    const auto Back=Color(0x10191b,.91f);
    const bool Squads=Race.TeamSize()>1;
    Box(24,18,292,67,Back);
    Box(24,18,3,67,Amber);
    Label(Race.MatchTitle(),38,25,14,Amber);
    DrawLabel(FString::Printf(TEXT("%02d"),Race.AliveCount),{37,40},35,S,Paper,TEXT("Bold Italic"));
    Label(TEXT("ALIVE"),82,56,13,Muted);
    if(Squads) {
        Label(FString::FromInt(Race.TeamsAlive),148,46,26,Paper);
        Label(Race.TeamsAlive==1?TEXT("TEAM"):TEXT("TEAMS"),166,56,13,Muted);
    }
    Label(FString::Printf(TEXT("%d ELIMS"),Local.Kills),302,52,16,Paper,1);
    if(Squads) {
        int32 Row=0;
        for(int32 Index=0;Index<Race.Rigs.Num();++Index) {
            if(Index==Race.LocalId || !Race.Allied(Race.LocalId,Index)) continue;
            const auto& Mate=Race.Rigs[Index];
            const float Y=90+Row++*27;
            const bool Active=Mate.Alive();
            const auto Tint=Active ? (Mate.Hull<=30 ? Danger : Mint) : Muted;
            Box(24,Y,212,25,Back);
            Box(24,Y,3,25,Active ? Mint : Rail);
            Label(Mate.Name,35,Y+3,15,Active?Paper:Muted);
            if(Active) {
                Box(121,Y+10,49,5,Rail);
                Box(121,Y+10,49*FMath::Clamp(Mate.Hull*.01f,0.f,1.f),5,Tint);
            }
            const FString Status=!Active ? FString(TEXT("OUT")) : Index==Race.Watched ? FString(TEXT("VIEW")) :
                RaceDistance(FVector2D::Distance(Position,FVector2D(Mate.Position())));
            Label(Status,229,Y+4,14,Tint,1);
        }
    }

    // The storm readout always uses the currently watched buggy, including on a guest.
    const bool Outside=Race.Outside(Race.Watched);
    const int32 Seconds=FMath::Max(0,FMath::CeilToInt(Zone.Seconds));
    const bool ClosingSoon=!Zone.Closing && Seconds<=10;
    const auto Signal=Outside ? Danger : (Zone.Closing || ClosingSoon ? Amber : Mint);
    const float Left=W-253;
    Box(Left,18,229,67,Back);
    Box(W-27,18,3,67,Signal);
    Label(FString::Printf(TEXT("STORM   /   PHASE %d"),Zone.Phase),Left+13,25,14,Muted);
    Label(Zone.Radius<=0 ? TEXT("OVERTIME") : Zone.Closing ? TEXT("CLOSING") : TEXT("CLOSES IN"),Left+13,54,15,Signal);
    DrawLabel(FString::Printf(TEXT("%d:%02d"),Seconds/60,Seconds%60),{W-39,40},35,S,Paper,TEXT("Bold Italic"),1);

    const double Yaw=Watched.Car->GetActorRotation().Yaw;
    const FVector2D Target=Outside ? Zone.Center : Zone.Forecast;
    const double Radius=Outside ? Zone.Radius : Zone.NextRadius;
    const FVector2D Offset=Target-Position;
    const double Gap=Offset.Size()-Radius;
    const bool ShowEscape=Zone.Radius>0 && (Outside || Gap>0);
    const bool Urgent=Outside || (ShowEscape && (ClosingSoon || Zone.Closing));
    const double Bearing=FMath::RadiansToDegrees(FMath::Atan2(Offset.Y,Offset.X));
    const double Steering=FMath::FindDeltaAngleDegrees(Yaw,Bearing);
    float RowY=90;
    if(ShowEscape) {
        const auto Cue=Outside?Mint:Amber;
        const FVector2D Center(Left+18,RowY+14);
        const double Theta=FMath::DegreesToRadians(Steering);
        const FVector2D Nose(FMath::Sin(Theta),-FMath::Cos(Theta)),Side(-Nose.Y,Nose.X);
        Box(Left,RowY,229,28,Back);
        Line(Center-Nose*7,Center+Nose*7,Cue,2.3f);
        for(int Sign : {-1,1}) Line(Center+Nose*7,Center+Side*6*Sign,Cue,2.3f);
        Label(Outside ? TEXT("SAFE ZONE") : Radius<=0 ? TEXT("FINAL CENTER") : TEXT("NEXT ZONE"),Left+36,RowY+5,14,Cue);
        Label(RaceDistance(Gap),W-38,RowY+4,16,Paper,1);
        RowY+=32;
    }
    if(Outside) {
        Box(Left,RowY,229,27,Color(0x531f18,.96f));
        Label(FString::Printf(TEXT("STORM    -%.1f HULL/S"),Zone.Damage),Left+13,RowY+4,16,Paper);
        RowY+=31;
    }
    if(Zone.DuelIn>=0.f) {
        Box(Left,RowY,229,28,Back);
        Label(Zone.DuelIn>0.f ? FString::Printf(TEXT("FINAL TWO   /   SURGE IN %ds"),FMath::CeilToInt(Zone.DuelIn)) :
            FString(TEXT("FINAL TWO   /   SURGE ACTIVE")),Left+12,RowY+5,14,Amber);
        RowY+=32;
    }
    for(int32 I=Race.Feed.Num()-1; I>=0 && I>=Race.Feed.Num()-3; --I) {
        const auto& Event=Race.Feed[I];
        const bool OwnElim=Event.Text.StartsWith(Local.Name+TEXT("  >  "));
        Box(Left,RowY,229,23,Back);
        if(OwnElim) Box(W-27,RowY,3,23,Amber);
        Label(Event.Text,W-37,RowY+3,15,OwnElim?Amber:Paper,1);
        RowY+=26;
    }
    if(Race.ShowAtlas) return;

    // Heading tape, world north = +X. Crossing 359/0 degrees scrolls continuously.
    const float Mid=W*.5f;
    constexpr float Extent=223, PixelsPerDegree=3.6f;
    const int32 Major=FMath::RoundToInt(Yaw/5.);
    const TCHAR* Points[]={TEXT("N"),TEXT("NE"),TEXT("E"),TEXT("SE"),TEXT("S"),TEXT("SW"),TEXT("W"),TEXT("NW")};
    DrawScrim({Mid-257,18},{75,37},S,Color(0x10191b,0),Back,true);
    Box(Mid-182,18,364,37,Back);
    DrawScrim({Mid+182,18},{75,37},S,Back,Color(0x10191b,0),true);
    for(int32 I=Major-12;I<=Major+12;++I) {
        const int32 Degrees=(I*5+720)%360;
        const float Delta=(I*5-Yaw)*PixelsPerDegree;
        if(FMath::Abs(Delta)>Extent) continue;
        const float X=Mid+Delta;
        const bool Landmark=Degrees%45==0;
        const bool Number=Degrees%15==0;
        const auto Tint=Landmark?Paper:Muted;
        Box(X,Number?45:49,Landmark?2:1,Number?8:4,Tint);
        if(!Number || FMath::Abs(Delta)<39) continue;
        if(Landmark) Label(Points[Degrees/45],X,22,17,Degrees==0?Amber:Paper,.5f);
        else Label(FString::FromInt(Degrees),X,24,14,Muted,.5f);
    }
    const int32 Heading=FMath::RoundToInt(FRotator::ClampAxis(Yaw))%360;
    Box(Mid-27,15,54,27,Carbon);
    Label(FString::Printf(TEXT("%03d°"),Heading),Mid,17,19,Paper,.5f);
    Line({Mid-5,43},{Mid,49},Amber,2);
    Line({Mid+5,43},{Mid,49},Amber,2);

    // Active danger supersedes the pinned destination. A chevron means off the tape.
    const int32 RouteSite=Race.RouteSite();
    const bool Escape=Urgent && ShowEscape;
    if(!Escape && !Race.Sites.IsValidIndex(RouteSite)) return;
    const auto Goal=Escape?Offset:FVector2D(Race.Sites[RouteSite].Position)-Position;
    if(!Escape && Goal.SizeSquared()<=FMath::Square(2500.)) return;
    const double Direction=Escape ? Steering :
        FMath::FindDeltaAngleDegrees(Yaw,FMath::RadiansToDegrees(FMath::Atan2(Goal.Y,Goal.X)));
    const float DistanceOnTape=Direction*PixelsPerDegree;
    const float X=Mid+FMath::Clamp(DistanceOnTape,-Extent,Extent);
    const auto Accent=Escape ? (Outside ? Mint : Amber) : (RouteSite==Race.SquadSite ? Mint : Ice);
    if(Escape || FMath::Abs(DistanceOnTape)>Extent) Box(X-9,55,18,13,Back);
    if(FMath::Abs(DistanceOnTape)>Extent) {
        const float Side=FMath::Sign(DistanceOnTape);
        for(int Sign : {-1,1}) Line({X+5*Side,61},{X-2*Side,61+Sign*5.},Accent,2.5f);
    } else if(Escape) {
        for(int Sign : {-1,1}) Line({X,58},{X+Sign*6.,64},Accent,2.5f);
    } else DrawFlag({X-4,67},S,Accent);
}

void ACircuitHUD::DrawStartLights(const FCircuitRaceView& Race,float S)
{
    using namespace CircuitInterface;
    if(Race.ShowAtlas) return;
    const bool Counting=Race.Stage==ECircuitStage::Countdown;
    if(!Counting && (Race.Stage!=ECircuitStage::Racing || Race.Clock>=.87f)) return;
    const float Mid=Canvas->SizeX/S*.5f;
    const int32 Count=FMath::Clamp(FMath::CeilToInt(Race.Countdown),1,4);
    const float Beat=Counting?FMath::Clamp(Count-Race.Countdown,0.f,1.f):FMath::Clamp(Race.Clock/.87f,0.f,1.f);
    const float Top=Counting?101.f:101.f-9.f*Beat;
    const auto Tint=Counting?Amber:Mint;
    DrawRect(Panel,(Mid-158)*S,Top*S,316*S,(Counting?88:58)*S);
    DrawLabel(Counting?FString::FromInt(Count):FString(TEXT("GO")),{Mid,Top+3},43,S,Tint,TEXT("Bold Italic"),.5f);
    for(int I=0;I<4;++I) {
        const bool Active=!Counting || I<=4-Count;
        const float X=Mid+(I<2?-142.f:52.f)+(I%2)*48;
        DrawRect(Active?Tint:Rail,X*S,(Top+24)*S,41*S,9*S);
    }
    if(Counting) {
        const auto Squad=Race.TeamName(Race.Rigs[Race.LocalId].Team);
        DrawLabel(Race.TeamSize()==1 ? FString(TEXT("Outlast the other 9 buggies")) : Squad+TEXT(" squad   /   Last team standing"),
            {Mid,Top+57},16,S,Paper,TEXT("Regular"),.5f);
        DrawRect(Amber,(Mid-158)*S,(Top+86)*S,316*Beat*S,2*S);
    }
}
