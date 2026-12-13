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

    const auto* Driver=Cast<ACircuitDriver>(PlayerOwner);
    const bool Contrast=Driver && Driver->HighContrast();
    const auto Back=Color(0x091116,Contrast?.97f:.84f);
    const auto Glass=Color(0x091116,Contrast?.93f:.68f);
    const auto Clear=Color(0x091116,0.f);
    auto Strip=[&](float X,float Y,float Width,float Height,bool ToLeft) {
        const float Feather=Contrast?6.f:22.f;
        if(ToLeft) {
            DrawScrim({X-Feather,Y},{Feather,Height},S,Clear,Glass,true);
            DrawScrim({X,Y},{Width,Height},S,Glass,Back,true);
        } else {
            DrawScrim({X,Y},{Width,Height},S,Back,Glass,true);
            DrawScrim({X+Width,Y},{Feather,Height},S,Glass,Clear,true);
        }
    };
    // Keep a stable readout for the changing counts, with the roster underneath.
    const bool Squads=Race.TeamSize()>1;
    Strip(24,18,260,53,false);
    Box(24,18,3,53,Amber);
    Label(Race.MatchTitle(),36,21,13,Amber);
    auto Stat=[&](float X,int32 Count,const TCHAR* Caption,bool DoubleDigits) {
        const auto Value=DoubleDigits?FString::Printf(TEXT("%02d"),Count):FString::FromInt(Count);
        DrawLabel(Value,{X,35},29,S,Paper,TEXT("Bold Italic"));
        Label(Caption,X+(DoubleDigits?37:22),48,12,Muted);
    };
    Stat(35,Race.AliveCount,TEXT("ALIVE"),true);
    Box(119,42,1,21,Rail);
    if(Squads) {
        Stat(130,Race.TeamsAlive,Race.TeamsAlive==1?TEXT("TEAM"):TEXT("TEAMS"),false);
        Box(202,42,1,21,Rail);
    }
    Stat(Squads?212:130,Local.Kills,Local.Kills==1?TEXT("ELIM"):TEXT("ELIMS"),false);
    if(Squads) {
        int32 Row=0;
        for(int32 Index=0;Index<Race.Rigs.Num();++Index) {
            if(Index==Race.LocalId || !Race.Allied(Race.LocalId,Index)) continue;
            const auto& Mate=Race.Rigs[Index];
            const float Y=75+Row++*23;
            const bool Active=Mate.Alive();
            const auto Tint=Active ? (Mate.Hull<=30 ? Danger : Mint) : Muted;
            Strip(24,Y,209,22,false);
            Box(24,Y,2,22,Active ? Tint : Rail);
            Label(Mate.Name,35,Y+2,14,Active?Paper:Muted);
            if(Active) {
                Box(121,Y+9,49,4,Rail);
                Box(121,Y+9,49*FMath::Clamp(Mate.Hull*.01f,0.f,1.f),4,Tint);
            }
            const FString Status=!Active ? FString(TEXT("OUT")) : Index==Race.Watched ? FString(TEXT("VIEW")) :
                RaceDistance(FVector2D::Distance(Position,FVector2D(Mate.Position())));
            Label(Status,229,Y+3,13,Tint,1);
        }
    }

    // The storm readout always uses the currently watched buggy, including on a guest.
    const bool Outside=Race.Outside(Race.Watched);
    const int32 Seconds=FMath::Max(0,FMath::CeilToInt(Zone.Seconds));
    const bool ClosingSoon=!Zone.Closing && Seconds<=10;
    const auto Signal=Outside ? Danger : (Zone.Closing || ClosingSoon ? Amber : Mint);
    const float Left=W-233;
    Strip(Left,18,209,53,true);
    Box(W-27,18,3,53,Signal);
    Label(FString::Printf(TEXT("STORM  /  PHASE %d"),Zone.Phase),Left+3,23,13,Paper);
    Label(Zone.Radius<=0 ? TEXT("OVERTIME") : Zone.Closing ? TEXT("CLOSING") : TEXT("CLOSES IN"),Left+3,43,15,Signal);
    DrawLabel(FString::Printf(TEXT("%d:%02d"),Seconds/60,Seconds%60),{W-38,23},33,S,Paper,TEXT("Bold Italic"),1);

    const double Yaw=Watched.Car->GetActorRotation().Yaw;
    const FVector2D Target=Outside ? Zone.Center : Zone.Forecast;
    const double Radius=Outside ? Zone.Radius : Zone.NextRadius;
    const FVector2D Offset=Target-Position;
    const double Gap=Offset.Size()-Radius;
    const bool ShowEscape=Zone.Radius>0 && (Outside || Gap>0);
    const bool Urgent=Outside || (ShowEscape && (ClosingSoon || Zone.Closing));
    const double Bearing=FMath::RadiansToDegrees(FMath::Atan2(Offset.Y,Offset.X));
    const double Steering=FMath::FindDeltaAngleDegrees(Yaw,Bearing);
    float RowY=74;
    if(ShowEscape) {
        const auto Cue=Outside?Mint:Amber;
        const FVector2D Center(Left+10,RowY+13);
        const double Theta=FMath::DegreesToRadians(Steering);
        const FVector2D Nose(FMath::Sin(Theta),-FMath::Cos(Theta)),Side(-Nose.Y,Nose.X);
        Strip(Left,RowY,209,26,true);
        Line(Center-Nose*7,Center+Nose*7,Cue,2.3f);
        for(int Sign : {-1,1}) Line(Center+Nose*7,Center+Side*6*Sign,Cue,2.3f);
        Label(Outside ? TEXT("SAFE ZONE") : Radius<=0 ? TEXT("FINAL CENTER") : TEXT("NEXT ZONE"),Left+27,RowY+5,13,Cue);
        Label(RaceDistance(Gap),W-38,RowY+4,16,Paper,1);
        RowY+=29;
    }
    if(Outside) {
        Box(Left,RowY,209,27,Color(0x531f18,.96f));
        Label(FString::Printf(TEXT("STORM    -%.1f HULL/S"),Zone.Damage),Left+9,RowY+4,15,Paper);
        RowY+=31;
    }
    if(Zone.DuelIn>=0.f) {
        Strip(Left,RowY,209,26,true);
        Label(Zone.DuelIn>0.f ? FString::Printf(TEXT("FINAL TWO   /   SURGE IN %ds"),FMath::CeilToInt(Zone.DuelIn)) :
            FString(TEXT("FINAL TWO   /   SURGE ACTIVE")),Left+3,RowY+5,13,Amber);
        RowY+=29;
    }
    for(int32 I=Race.Feed.Num()-1; I>=0 && I>=Race.Feed.Num()-3; --I) {
        const auto& Event=Race.Feed[I];
        const bool OwnElim=Event.Text.StartsWith(Local.Name+TEXT("  >  "));
        Strip(Left-20,RowY,229,23,true);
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
    DrawScrim({Mid-258,18},{74,37},S,Clear,Glass,true);
    DrawScrim({Mid-184,18},{368,37},S,Glass,Back);
    DrawScrim({Mid+184,18},{74,37},S,Glass,Clear,true);
    for(int32 I=Major-12;I<=Major+12;++I) {
        const int32 Degrees=(I*5+720)%360;
        const float Delta=(I*5-Yaw)*PixelsPerDegree;
        if(FMath::Abs(Delta)>Extent) continue;
        const float X=Mid+Delta;
        const bool Landmark=Degrees%45==0;
        const bool Number=Degrees%15==0;
        if(FMath::Abs(Delta)<10) continue;
        const auto Tint=Landmark?Paper:Muted;
        Box(X,Number?45:49,Landmark?2:1,Number?8:4,Tint);
        if(!Number || FMath::Abs(Delta)<39) continue;
        if(Landmark) Label(Points[Degrees/45],X,22,17,Degrees==0?Amber:Paper,.5f);
        else Label(FString::FromInt(Degrees),X,24,14,Muted,.5f);
    }
    const int32 Heading=FMath::RoundToInt(FRotator::ClampAxis(Yaw))%360;
    Box(Mid-27,15,54,27,Carbon);
    Box(Mid-27,15,54,2,Amber);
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
    const auto Core=Color(0x091116,.91f);
    const auto Fade=Color(0x091116,0);
    const float Depth=Counting?82:57;
    DrawScrim({Mid-186,Top},{102,Depth},S,Fade,Core,true);
    DrawRect(Core,(Mid-84)*S,Top*S,168*S,Depth*S);
    DrawScrim({Mid+84,Top},{102,Depth},S,Core,Fade,true);
    DrawLabel(Counting?FString::FromInt(Count):FString(TEXT("GO")),{Mid,Top+3},43,S,Tint,TEXT("Bold Italic"),.5f);
    for(int I=0;I<4;++I) {
        const bool Active=!Counting || I<=4-Count;
        const float X=Mid+(I<2?-142.f:52.f)+(I%2)*48;
        DrawRect(Active?Tint:Rail,X*S,(Top+24)*S,41*S,7*S);
        if(Active) {
            auto Glow=Tint;
            Glow.A=.36f;
            DrawScrim({X,Top+16},{41,8},S,Fade,Glow);
            DrawScrim({X,Top+31},{41,8},S,Glow,Fade);
            DrawRect(Color(0xffffff,.6f),X*S,(Top+26)*S,41*S,2*S);
        }
    }
    if(Counting) {
        const auto Squad=Race.TeamName(Race.Rigs[Race.LocalId].Team);
        DrawLabel(Race.TeamSize()==1 ? FString(TEXT("Outlast the other 9 buggies")) : Squad+TEXT(" squad   /   Last team standing"),
            {Mid,Top+52},16,S,Paper,TEXT("Regular"),.5f,true);
        DrawRect(Amber,(Mid-74*Beat)*S,(Top+79)*S,148*Beat*S,2*S);
    }
}
