#include "CircuitReplay.h"
#include "CircuitHUD.h"
#include "CircuitInterface.h"
#include "CircuitMapInk.h"
#include "CircuitRaceView.h"
#include "CircuitSoundscape.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "WheeledVehiclePawn.h"

namespace
{
FString RunTime(float Seconds)
{
    const int32 Whole=FMath::Max(0,FMath::FloorToInt(Seconds));
    return FString::Printf(TEXT("%d:%02d"),Whole/60,Whole%60);
}
constexpr float ReplaySpeed=8.f;
}

void FCircuitReplay::Record(const FCircuitRaceView& Race)
{
    if(Complete || Race.Rigs.Num()!=ACircuitRoyale::Entrants || !Race.Rigs.IsValidIndex(Race.LocalId)) return;
    const bool Final=Race.Stage==ECircuitStage::Results;
    if(!Final && Race.Stage!=ECircuitStage::Racing && Race.Stage!=ECircuitStage::Countdown) return;
    const auto& Local=Race.Rigs[Race.LocalId];
    if(!Frames.IsEmpty()){
        const FFrame& Last=Frames.Last();
        if(!Final && Race.Clock<Last.Time+.4f && Local.Kills==Last.Kills && Local.BoxesBroken==Last.Crates) return;
        if(Race.Clock<=Last.Time) Frames.Pop(EAllowShrinking::No);
    }
    auto& Frame=Frames.AddDefaulted_GetRef();
    Frame.Time=Race.Clock;
    Frame.Center=FVector2f(Race.Zone.Center);
    Frame.Radius=Race.Zone.Radius;
    Frame.Crates=Local.BoxesBroken;
    Frame.Kills=Local.Kills;
    for(int32 Id=0;Id<Race.Rigs.Num();++Id){
        const auto& Driver=Race.Rigs[Id];
        // Network references resolve separately from replicated health. A missing
        // actor means the position is unknown, not that the driver was eliminated.
        if(Driver.Hull>0) Frame.Alive|=1u<<Id;
        // A guest may still be waiting for a remote vehicle to resolve.
        Frame.Positions.Add(Driver.Car.IsValid()?FVector2f(FVector2D(Driver.Position())):FVector2f(MAX_flt,MAX_flt));
    }
    Cursor=Frame.Time;
    Complete=Final;
}

void FCircuitReplay::Seek(float Time)
{
    if(!Complete || Frames.Num()<2) return;
    Cursor=FMath::Clamp(Time,Frames[0].Time,Frames.Last().Time);
    Playing=false;
}

void FCircuitReplay::PlayPause()
{
    if(!Complete || Frames.Num()<2) return;
    if(Cursor>=Frames.Last().Time) Cursor=Frames[0].Time;
    Playing=!Playing;
    LastUpdate=FPlatformTime::Seconds();
}

void FCircuitReplay::Update()
{
    if(!Playing) return;
    const double Now=FPlatformTime::Seconds();
    if(LastUpdate>0.) Cursor+=float(Now-LastUpdate)*ReplaySpeed;
    LastUpdate=Now;
    if(Cursor>=Frames.Last().Time) Seek(Frames.Last().Time);
}

bool ACircuitHUD::HandleReplayKey(FKey Key)
{
    if(!Replay.Complete || Replay.Frames.Num()<2) return false;
    if(Key==EKeys::R || Key==EKeys::Gamepad_FaceButton_Left) Replay.PlayPause();
    else if(Key==EKeys::Left || Key==EKeys::Gamepad_DPad_Left) Replay.Seek(Replay.Cursor-10);
    else if(Key==EKeys::Right || Key==EKeys::Gamepad_DPad_Right) Replay.Seek(Replay.Cursor+10);
    else return false;
    if(auto* Audio=GetWorld()->GetSubsystem<UCircuitSoundscape>()) Audio->Panel(false);
    return true;
}

bool ACircuitHUD::HandleReplayClick(FName Name)
{
    if(Name==TEXT("ReplayPlay")) return HandleReplayKey(EKeys::R);
    if(Name==TEXT("ReplayBack")) return HandleReplayKey(EKeys::Left);
    if(Name==TEXT("ReplayForward")) return HandleReplayKey(EKeys::Right);
    if(Name!=TEXT("ReplaySeek") || !Replay.Complete || Replay.Frames.Num()<2) return false;
    float X,Y;
    if(Replay.BarWidth>0 && PlayerOwner->GetMousePosition(X,Y)){
        const float T=FMath::Clamp((X-Replay.BarLeft)/Replay.BarWidth,0.f,1.f);
        Replay.Seek(FMath::Lerp(Replay.Frames[0].Time,Replay.Frames.Last().Time,T));
    }
    return true;
}

void ACircuitHUD::DrawReplay(const FCircuitRaceView& Race,FVector2D P,float S)
{
    using namespace CircuitInterface;
    if(Replay.Frames.IsEmpty()) return;
    Replay.Update();
    const auto& Frames=Replay.Frames;
    const bool Pad=CastChecked<ACircuitDriver>(PlayerOwner)->UsingGamepad();
    const auto Text=[&](const FString& Str,float X,float Y,float Size,FLinearColor C,float Anchor=0.f){
        DrawLabel(Str,P+FVector2D(X,Y),Size,S,C,TEXT("Bold"),Anchor);
    };
    const auto Rect=[&](float X,float Y,float W,float H,FLinearColor C){
        DrawRect(C,(P.X+X)*S,(P.Y+Y)*S,W*S,H*S);
    };
    constexpr float Side=404.f;
    const auto Known=[](FVector2f Pos){return Pos.X!=MAX_flt;};
    const int32 Me=Race.LocalId;
    // Frame the roads and this driver's run instead of the empty land around them.
    const double Chart=ACircuitRoyale::ChartWidth(Race.Venue);
    double Reach=0;
    for(const auto& Node:FCircuitRoadPlanner::Nodes(Race.Venue)) Reach=FMath::Max(Reach,Node.GetAbsMax());
    Reach*=1.17;
    for(const auto& Frame:Frames) if(Known(Frame.Positions[Me]) && (Frame.Alive & (1u<<Me)))
        Reach=FMath::Max(Reach,double(Frame.Positions[Me].GetAbsMax())*1.05);
    Reach=FMath::Min(Reach,Chart*.5);
    const double Factor=Side*.5/Reach;
    const FBox2D Window(P,P+FVector2D(Side,Side));
    const auto Spot=[&](FVector2D World){ return P+FVector2D(Side*.5+World.Y*Factor,Side*.5-World.X*Factor); };
    const auto Map=[&](FVector2f World){
        const auto At=Spot(FVector2D(World));
        return FVector2D(FMath::Clamp(At.X,P.X+8.,P.X+Side-8.),FMath::Clamp(At.Y,P.Y+8.,P.Y+Side-8.));
    };

    int32 Index=0;
    while(Index+1<Frames.Num() && Frames[Index+1].Time<=Replay.Cursor) ++Index;
    const auto& Here=Frames[Index];
    const auto& Next=Frames[FMath::Min(Index+1,Frames.Num()-1)];
    const float Blend=Next.Time>Here.Time?(Replay.Cursor-Here.Time)/(Next.Time-Here.Time):0.f;
    const double Shown=2*Reach/Chart;
    if(Overviews.IsValidIndex(Race.Venue) && Overviews[Race.Venue])
        DrawTexture(Overviews[Race.Venue],P.X*S,P.Y*S,Side*S,Side*S,(1-Shown)*.5,(1-Shown)*.5,Shown,Shown,FLinearColor::White,BLEND_Opaque);

    CircuitMapInk::FDialInk Paint(Canvas,S,Window.GetCenter(),Side);
    Paint.Window=Window;
    Paint.Masked=true;
    Paint.Roads(Race.Venue,FMath::Max(3.4,2*FCircuitRoadPlanner::LaneHalfWidth(Race.Venue)*Factor),2.6,Spot);
    const auto Center=Spot(FVector2D(FMath::Lerp(Here.Center,Next.Center,Blend)));
    const double Radius=FMath::Lerp(Here.Radius,Next.Radius,Blend)*Factor;
    Paint.Storm(Center,FMath::Max(0.,Radius),Color(0x86183a,.33f),Color(0xff4a50,.42f));
    if(Radius>1) {
        Paint.Ring(Center,Radius,4.2,Carbon.CopyWithNewOpacity(.6f));
        Paint.Ring(Center,Radius,2.,Ice);
    }
    // Landmarks sit under the action, with their names on the side away from the middle.
    for(const auto& Site:Race.Sites) {
        const auto At=Spot(FVector2D(Site.Position));
        Paint.Disk(At,4.6,Carbon);
        Paint.Disk(At,3.1,Paper);
    }
    Paint.Flush();
    for(const auto& Site:Race.Sites) {
        const auto At=Spot(FVector2D(Site.Position));
        const double Half=Site.Name.Len()*3.4+6;
        const bool Above=At.Y<P.Y+Side*.5 && At.Y>P.Y+46;
        DrawLabel(Site.Name,{FMath::Clamp(At.X,P.X+Half,P.X+Side-Half),At.Y+(Above?-22:6)},12.5,S,Paper,TEXT("Bold"),.5,true);
    }

    // Trails brighten towards the present, which shows the direction of travel. The local
    // route stays after elimination; other drivers leave short tails.
    for(int Turn=0;Turn<2;++Turn) for(int32 Id=0;Id<Race.Rigs.Num();++Id){
        if((Id==Me)!=(Turn==1)) continue;
        const bool Mine=Id==Me,Alive=(Here.Alive & (1u<<Id))!=0;
        if(!Alive && !Mine) continue;
        const auto Tint=Mine?Amber:Race.Allied(Me,Id)?Mint:Danger;
        const int32 First=Mine?0:FMath::Max(0,Index-14);
        int32 Latest=Index;
        while(Latest>First && !(Frames[Latest].Alive & (1u<<Id))) --Latest;
        for(int32 Pass=Mine?0:1;Pass<2;++Pass) {
            bool Started=false;
            FVector2D Last=FVector2D::ZeroVector;
            for(int32 N=First;N<=Index;++N){
                if(!(Frames[N].Alive & (1u<<Id)) || !Known(Frames[N].Positions[Id])) { Started=false; continue; }
                const auto At=Map(Frames[N].Positions[Id]);
                if(!Started) { Started=true; Last=At; continue; }
                if(N<Index && FVector2D::DistSquared(At,Last)<1.8*1.8) continue;
                const float Age=FMath::Min(1.f,float(N-First)/FMath::Max(1,Latest-First));
                const auto Ink=Pass==0?Carbon.CopyWithNewOpacity(.85f):
                    Mine?FMath::Lerp(Color(0xdc7f26),Color(0xffd07a),Age):Tint.CopyWithNewOpacity(Age);
                const double Width=Pass==0?5.4:Mine?3.:2.;
                Paint.Line(Last,At,Width,Ink);
                if(Mine) Paint.Disk(At,Width*.5,Ink);
                Last=At;
            }
        }
    }
    const auto Fell=[&](int32 Id,FVector2D& At) {
        for(int32 N=Index;N>=0;--N) if((Frames[N].Alive & (1u<<Id)) && Known(Frames[N].Positions[Id])) { At=Map(Frames[N].Positions[Id]); return true; }
        return false;
    };
    // Where everyone else went out, then this driver's start and eliminations.
    FVector2D At;
    for(int32 Id=0;Id<Race.Rigs.Num();++Id)
        if(Id!=Me && !(Here.Alive & (1u<<Id)) && Fell(Id,At)) Paint.Cross(At,2.8,1.7,Race.Allied(Me,Id)?Mint:Color(0xc9a49b));
    if(Known(Frames[0].Positions[Me])) {
        At=Map(Frames[0].Positions[Me]);
        Paint.Disk(At,6.4,Carbon);
        Paint.Disk(At,4.9,Paper);
        Paint.Disk(At,2.6,Color(0x9c5a1c));
    }
    for(int32 N=1;N<=Index;++N) if(Frames[N].Kills>Frames[N-1].Kills && Known(Frames[N].Positions[Me])) {
        At=Map(Frames[N].Positions[Me]);
        Paint.Disk(At,7.2,Carbon);
        Paint.Disk(At,5.8,Paper);
        Paint.Ring(At,3.1,1.3,Color(0xb5301f));
        Paint.Disk(At,1.1,Color(0xb5301f));
    }
    const int32 AliveCount=FMath::CountBits(uint64(Here.Alive));
    // Your marker is on top while you drive; afterwards the survivors are.
    const int MyPass=(Here.Alive & (1u<<Me))?1:0;
    for(int Pass=0;Pass<2;++Pass) for(int32 Id=0;Id<Race.Rigs.Num();++Id){
        if((Id==Me)!=(Pass==MyPass)) continue;
        if(!(Here.Alive & (1u<<Id))) {
            if(Id!=Me || !Fell(Id,At)) continue;
            Paint.Disk(At,10.4,Carbon);
            Paint.Disk(At,8.8,Color(0xd63b2c));
            for(int32 Sign:{-1,1}) Paint.Line(At+FVector2D(-3.4,Sign*-3.4),At+FVector2D(3.4,Sign*3.4),2.4,Paper);
            continue;
        }
        if(!Known(Here.Positions[Id])) continue;
        At=Map(Known(Next.Positions[Id])?FMath::Lerp(Here.Positions[Id],Next.Positions[Id],Blend):Here.Positions[Id]);
        // Face the way the buggy last moved by a few metres.
        FVector2D Facing(0,-1);
        for(int32 N=Index;N>=FMath::Max(0,Index-12);--N) if(Known(Frames[N].Positions[Id])) {
            const auto Moved=Here.Positions[Id]-Frames[N].Positions[Id];
            if(Moved.SizeSquared()<FMath::Square(400.f)) continue;
            Facing=FVector2D(Moved.Y,-Moved.X).GetSafeNormal();
            break;
        }
        Paint.Arrow(At,Facing,Id==Me?10.5:6.8,Id==Me?Color(0xffc062):Race.Allied(Me,Id)?Mint:Danger,Id==Me?1.8:1.4);
    }
    Paint.Masked=false;
    const FVector2D Corners[]={P,P+FVector2D(Side,0),P+FVector2D(Side,Side),P+FVector2D(0,Side)};
    for(int32 I=0;I<4;++I) Paint.Line(Corners[I],Corners[(I+1)%4],1.4,Color(0x55636c));
    Paint.Flush();
    Rect(8,8,90,24,Color(0x071111,.90f));
    Rect(8,8,2,24,Ice);
    Text(FString::Printf(TEXT("%d  ALIVE"),AliveCount),54,11,15,Paper,.5f);
    const float Progress=(Replay.Cursor-Frames[0].Time)/FMath::Max(.01f,Frames.Last().Time-Frames[0].Time);
    Paint.Line(P+FVector2D(2,419),P+FVector2D(Side-2,419),4,Rail);
    Paint.Line(P+FVector2D(2,419),P+FVector2D(FMath::Max(2.f,Side*Progress),419),4,Amber);
    for(int N=1;N<Frames.Num();++N){
        const auto& Frame=Frames[N];
        const bool Elim=Frame.Kills>Frames[N-1].Kills;
        const bool Out=(Frames[N-1].Alive & (1u<<Me)) && !(Frame.Alive & (1u<<Me));
        if(!Elim && !Out && Frame.Crates==Frames[N-1].Crates) continue;
        const float Point=(Frame.Time-Frames[0].Time)/FMath::Max(.01f,Frames.Last().Time-Frames[0].Time);
        const auto Tick=P+FVector2D(FMath::Clamp(Side*Point,4.f,Side-4.f),419);
        Paint.Disk(Tick,Elim||Out?5.2:3.6,Carbon);
        Paint.Disk(Tick,Elim||Out?3.8:2.3,Out?Danger:Elim?Paper:Mint);
    }
    const auto Knob=P+FVector2D(FMath::Clamp(Side*Progress,5.f,Side-5.f),419);
    Paint.Disk(Knob,7.4,Carbon);
    Paint.Disk(Knob,5.8,Paper);
    Paint.Flush();
    if(Frames.Num()<2) return;
    Replay.BarLeft=P.X*S;
    Replay.BarWidth=Side*S;
    AddHitBox((P+FVector2D(0,406))*S,FVector2D(Side,24)*S,TEXT("ReplaySeek"),true,10);
    const auto Button=[&](FName Id,const FString& Label,float X,float Width){
        Rect(X,435,Width,34,HitBoxesOver.Contains(Id)?Color(0x405556):Color(0x253638));
        Text(Label,X+Width*.5f,442,16,Paper,.5f);
        AddHitBox((P+FVector2D(X,435))*S,FVector2D(Width,34)*S,Id,true,10);
    };
    Button(TEXT("ReplayBack"),TEXT("-10s"),0,49);
    const FString Key=Pad?TEXT("X"):TEXT("R");
    Button(TEXT("ReplayPlay"),Key+(Replay.Playing?TEXT("   Pause"):TEXT("   Play  8x")),54,113);
    Button(TEXT("ReplayForward"),TEXT("+10s"),172,49);
    Text(RunTime(Replay.Cursor)+TEXT("  /  ")+RunTime(Frames.Last().Time),404,441,18,Muted,1.f);
}
