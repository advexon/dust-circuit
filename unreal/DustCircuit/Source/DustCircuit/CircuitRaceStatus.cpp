#include "CircuitHUD.h"
#include "CircuitInterface.h"
#include "CircuitRaceView.h"
#include "CanvasItem.h"
#include "GlobalRenderResources.h"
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
    const auto Back=Color(0x0c1116,Contrast?.99f:.90f);
    const auto Glass=Color(0x101821,Contrast?.96f:.77f);
    const auto Clear=Color(0x0c1116,0.f);
    const auto Rule=Color(Contrast?0x687885:0x42505a);
    auto Strip=[&](float X,float Y,float Width,float Depth,bool ToLeft) {
        DrawScrim({X,Y},{Width,Depth},S,ToLeft?Glass:Back,ToLeft?Back:Glass,true);
    };
    const bool Squads=Race.TeamSize()>1;

    // Match identification sits apart from the changing counters so the
    // figures and dividing rules never jump as drivers leave the race.
    constexpr float Card=260.f;
    Strip(24,18,Card,60,false);
    Box(24,18,Card,1,Rule);
    Box(24,18,33,2,Amber);
    for(int32 I=0;I<3;++I) {
        const float X=36+I*5.f;
        Line({X,35},{X+4,25},Amber,2.6f);
    }
    const auto Header=Race.MatchTitle();
    Label(Header,56,23,Header.Len()>32?12:13,Paper);
    Box(36,42,Card-24,1,Rail);
    auto Stat=[&](float X,int32 Count,const TCHAR* Caption,bool DoubleDigits) {
        const auto Value=DoubleDigits?FString::Printf(TEXT("%02d"),Count):FString::FromInt(Count);
        Label(Value,X,44,26,Paper);
        Label(Caption,X+(DoubleDigits?34:20),55,12,Muted);
    };
    Stat(35,Race.AliveCount,TEXT("ALIVE"),true);
    if(Squads) {
        Box(117,50,1,21,Rule);
        Stat(130,Race.TeamsAlive,Race.TeamsAlive==1?TEXT("TEAM"):TEXT("TEAMS"),false);
        Box(200,50,1,21,Rule);
        Stat(212,Local.Kills,Local.Kills==1?TEXT("ELIM"):TEXT("ELIMS"),false);
    } else {
        Box(153,50,1,21,Rule);
        Stat(173,Local.Kills,Local.Kills==1?TEXT("ELIMINATION"):TEXT("ELIMINATIONS"),false);
    }
    if(Squads) {
        int32 Row=0;
        for(int32 Index=0;Index<Race.Rigs.Num();++Index) {
            if(Index==Race.LocalId || !Race.Allied(Race.LocalId,Index)) continue;
            const auto& Mate=Race.Rigs[Index];
            const float Y=81+Row++*23;
            const bool Active=Mate.Alive();
            const auto Tint=Active ? (Mate.Hull<=30 ? Danger : Mint) : Muted;
            Strip(24,Y,212,22,false);
            Box(24,Y+4,2,14,Active ? Tint : Rail);
            Label(Mate.Name,35,Y+2,14,Active?Paper:Muted);
            if(Active) {
                Box(121,Y+9,50,4,Rule);
                Box(121,Y+9,50*FMath::Clamp(Mate.Hull*.01f,0.f,1.f),4,Tint);
            }
            const FString Status=!Active ? FString(TEXT("OUT")) : Index==Race.Watched ? FString(TEXT("VIEW")) :
                RaceDistance(FVector2D::Distance(Position,FVector2D(Mate.Position())));
            Label(Status,226,Y+3,13,Tint,1);
        }
    }

    // The storm readout always uses the currently watched buggy, including on a guest.
    const bool Outside=Race.Outside(Race.Watched);
    const int32 Seconds=FMath::Max(0,FMath::CeilToInt(Zone.Seconds));
    const bool ClosingSoon=!Zone.Closing && Seconds<=10;
    const auto Signal=Outside ? Danger : (Zone.Closing || ClosingSoon ? Amber : Mint);
    const float Left=W-233;
    Strip(Left,18,209,60,true);
    Box(Left,18,209,1,Rule);
    Box(W-57,18,33,2,Signal);
    Label(FString::Printf(TEXT("STORM  /  PHASE %d"),Zone.Phase),Left+12,24,13,Paper);
    Label(Zone.Radius<=0 ? TEXT("OVERTIME") : Zone.Closing ? TEXT("CLOSING") : TEXT("CLOSES IN"),Left+12,43,15,Signal);
    Label(FString::Printf(TEXT("%d:%02d"),Seconds/60,Seconds%60),W-36,24,33,Outside?Danger:Paper,1);
    for(int32 I=0;I<5;++I)
        Box(Left+12+I*38,68,33,3,I<Zone.Phase?Signal:Rule);

    const double Yaw=Watched.Car->GetActorRotation().Yaw;
    const FVector2D Target=Outside ? Zone.Center : Zone.Forecast;
    const double Radius=Outside ? Zone.Radius : Zone.NextRadius;
    const FVector2D Offset=Target-Position;
    const double Gap=Offset.Size()-Radius;
    const bool ShowEscape=Zone.Radius>0 && (Outside || Gap>0);
    const bool Urgent=Outside || (ShowEscape && (ClosingSoon || Zone.Closing));
    const double Bearing=FMath::RadiansToDegrees(FMath::Atan2(Offset.Y,Offset.X));
    const double Steering=FMath::FindDeltaAngleDegrees(Yaw,Bearing);
    float RowY=81;
    if(ShowEscape) {
        const auto Cue=Outside?Mint:Amber;
        const FVector2D Center(Left+18,RowY+13);
        const double Theta=FMath::DegreesToRadians(Steering);
        const FVector2D Nose(FMath::Sin(Theta),-FMath::Cos(Theta)),Side(-Nose.Y,Nose.X);
        Strip(Left,RowY,209,26,true);
        Line(Center-Nose*7,Center+Nose*7,Cue,2.3f);
        for(int Sign : {-1,1}) Line(Center+Nose*7,Center+Side*6*Sign,Cue,2.3f);
        Label(Outside ? TEXT("SAFE ZONE") : Radius<=0 ? TEXT("FINAL CENTER") : TEXT("NEXT ZONE"),Left+36,RowY+5,13,Cue);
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
            FString(TEXT("FINAL TWO   /   SURGE ACTIVE")),Left+12,RowY+5,13,Amber);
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
    Box(Mid-184,18,368,37,Glass);
    DrawScrim({Mid+184,18},{74,37},S,Glass,Clear,true);
    Box(Mid-Extent,53,Extent*2,1,Rule);
    for(int32 I=Major-12;I<=Major+12;++I) {
        const int32 Degrees=(I*5+720)%360;
        const float Delta=(I*5-Yaw)*PixelsPerDegree;
        if(FMath::Abs(Delta)>Extent) continue;
        const float X=Mid+Delta;
        const bool Landmark=Degrees%45==0;
        const bool Number=Degrees%15==0;
        if(FMath::Abs(Delta)<30) continue;
        const auto Tint=Landmark?Paper:Muted;
        Box(X,Number?45:49,Landmark?2:1,Number?8:4,Landmark?Tint:Rule);
        if(!Number || FMath::Abs(Delta)<45) continue;
        if(Landmark) Label(Points[Degrees/45],X,22,17,Degrees==0?Amber:Paper,.5f);
        else Label(FString::FromInt(Degrees),X,24,14,Muted,.5f);
    }
    const int32 Heading=FMath::RoundToInt(FRotator::ClampAxis(Yaw))%360;
    Box(Mid-29,18,58,35,Carbon);
    Box(Mid-29,18,58,2,Amber);
    Label(FString::Printf(TEXT("%03d°"),Heading),Mid,20,19,Paper,.5f);
    Line({Mid-5,44},{Mid,50},Amber,2);
    Line({Mid+5,44},{Mid,50},Amber,2);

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
    const auto Core=Color(0x0c1116,.95f);
    const auto Fade=Color(0x0c1116,0);
    const float Depth=Counting?82:57;
    DrawScrim({Mid-196,Top},{54,Depth},S,Fade,Core,true);
    DrawRect(Core,(Mid-142)*S,Top*S,284*S,Depth*S);
    DrawScrim({Mid+142,Top},{54,Depth},S,Core,Fade,true);
    DrawLabel(Counting?FString::FromInt(Count):FString(TEXT("GO")),{Mid,Top+3},43,S,Counting?Paper:Mint,TEXT("Bold"),.5f);

    // Four starter lamps advance on the authoritative countdown. Their
    // reflected highlights and centre falloff share a single canvas batch.
    TArray<FCanvasUVTri> Lenses;
    constexpr int32 Sectors=28;
    Lenses.Reserve(Sectors*4*3);
    static const TArray<FVector2D> Rim=[] {
        TArray<FVector2D> Unit;
        Unit.Reserve(Sectors+1);
        for(int32 I=0;I<=Sectors;++I) {
            const double Phase=I*2.*PI/Sectors;
            Unit.Add({FMath::Sin(Phase),-FMath::Cos(Phase)});
        }
        return Unit;
    }();
    for(int32 I=0;I<4;++I) {
        const bool Active=!Counting || I<=4-Count;
        const float X=Mid+(I<2?-107.f:64.f)+(I%2)*43;
        const FVector2D Center(X,Top+28);
        auto Lens=[&](float Radius,FLinearColor Middle,FLinearColor Edge,float Lift) {
            for(int32 K=0;K<Sectors;++K) {
                auto& T=Lenses.AddDefaulted_GetRef();
                T.V0_Pos=(Center-FVector2D(0,Lift))*S;
                T.V1_Pos=(Center+Rim[K]*Radius)*S;
                T.V2_Pos=(Center+Rim[K+1]*Radius)*S;
                T.V0_Color=Middle;
                T.V1_Color=T.V2_Color=Edge;
            }
        };
        Lens(17,Carbon,Color(0x495560),0);
        Lens(15,Carbon,Color(0x06090d),0);
        const auto Lit=Counting?Color(0xfc774e):Color(0x9de1c1);
        const auto Outer=Counting?Color(0xa02d16):Color(0x1d7a5c);
        Lens(12,Active?Lit:Color(0x36414c),Active?Outer:Color(0x17212b),4.f);
    }
    FCanvasTriangleItem Starter(Lenses,GWhiteTexture);
    Starter.BlendMode=SE_BLEND_Translucent;
    Canvas->DrawItem(Starter);
    if(Counting) {
        const auto Squad=Race.TeamName(Race.Rigs[Race.LocalId].Team);
        DrawLabel(Race.TeamSize()==1 ? FString(TEXT("Outlast the other 9 buggies")) : Squad+TEXT(" squad   /   Last team standing"),
            {Mid,Top+52},16,S,Paper,TEXT("Regular"),.5f,true);
        DrawRect(Amber,(Mid-74*Beat)*S,(Top+79)*S,148*Beat*S,2*S);
    }
}
