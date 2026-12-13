#include "CircuitReplay.h"
#include "CircuitHUD.h"
#include "CircuitInterface.h"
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
    const auto Stroke=[&](FVector2D A,FVector2D B,float Width,FLinearColor C){
        DrawLine((P.X+A.X)*S,(P.Y+A.Y)*S,(P.X+B.X)*S,(P.Y+B.Y)*S,C,S*Width);
    };
    constexpr float Side=404.f;
    const double Factor=Side/ACircuitRoyale::ChartWidth(Race.Venue);
    const auto Map=[&](FVector2f Pos){
        return FVector2D(FMath::Clamp(202.+Pos.Y*Factor,5.,399.),FMath::Clamp(202.-Pos.X*Factor,5.,399.));
    };
    const auto Known=[](FVector2f Pos){return Pos.X!=MAX_flt;};
    const auto Marker=[&](FVector2D At,float R,FLinearColor C){
        Rect(At.X-R-1,At.Y-R-1,R*2+2,R*2+2,Carbon);
        Rect(At.X-R,At.Y-R,R*2,R*2,C);
    };

    int32 Index=0;
    while(Index+1<Frames.Num() && Frames[Index+1].Time<=Replay.Cursor) ++Index;
    const auto& Here=Frames[Index];
    const auto& Next=Frames[FMath::Min(Index+1,Frames.Num()-1)];
    const float Blend=Next.Time>Here.Time?(Replay.Cursor-Here.Time)/(Next.Time-Here.Time):0.f;
    if(Atlases.IsValidIndex(Race.Venue) && Atlases[Race.Venue])
        DrawTexture(Atlases[Race.Venue],P.X*S,P.Y*S,Side*S,Side*S,0,0,1,1,FLinearColor::White,BLEND_Opaque);
    Rect(0,0,Side,Side,Color(0x04161e,.20f));
    const auto Center=Map(FMath::Lerp(Here.Center,Next.Center,Blend));
    const float Radius=FMath::Lerp(Here.Radius,Next.Radius,Blend)*Factor;
    for(int Segment=0;Segment<96 && Radius>1;++Segment){
        const float A=Segment*2*PI/96, B=(Segment+1)*2*PI/96;
        const auto From=Center+FVector2D(FMath::Cos(A),FMath::Sin(A))*Radius;
        const auto To=Center+FVector2D(FMath::Cos(B),FMath::Sin(B))*Radius;
        if(From.X>=0 && From.Y>=0 && From.X<Side && From.Y<Side && To.X>=0 && To.Y>=0 && To.X<Side && To.Y<Side)
            Stroke(From,To,1.4,Ice);
    }

    // Keep the player's route visible after elimination. Other drivers leave short trails.
    const int32 Me=Race.LocalId;
    for(int Id=0;Id<Race.Rigs.Num();++Id){
        const auto ColorId=Id==Me?Amber:Race.Allied(Me,Id)?Mint:Danger;
        const int First=Id==Me?0:FMath::Max(0,Index-9);
        const bool Alive=(Here.Alive & (1u<<Id))!=0;
        if(!Alive && Id!=Me) continue;
        for(int Pass=Id==Me?0:1;Pass<2;++Pass) for(int N=First;N<Index;++N){
            const auto& A=Frames[N];
            const auto& B=Frames[N+1];
            if(!(A.Alive & (1u<<Id)) || !Known(A.Positions[Id]) || !Known(B.Positions[Id])) continue;
            const auto Start=Map(A.Positions[Id]),End=Map(B.Positions[Id]);
            if(Pass==0) Stroke(Start,End,4.3f,Carbon);
            else Stroke(Start,End,Id==Me?2.5f:1.3f,ColorId);
        }
    }
    for(int N=1;N<=Index;++N){
        if(Frames[N].Kills>Frames[N-1].Kills && Known(Frames[N].Positions[Me]))
            Marker(Map(Frames[N].Positions[Me]),3,Paper);
    }
    if(Known(Frames[0].Positions[Me])) DrawFlag(P+Map(Frames[0].Positions[Me]),S,Paper);
    const int32 AliveCount=FMath::CountBits(uint64(Here.Alive));
    for(int Pass=0;Pass<2;++Pass) for(int32 Id=0;Id<Race.Rigs.Num();++Id){
        if((Id==Me)!=(Pass==1) || !Known(Here.Positions[Id])) continue;
        const bool Alive=(Here.Alive & (1u<<Id))!=0;
        if(!Alive && Id!=Me) continue;
        const auto Pos=Map(Known(Next.Positions[Id])?FMath::Lerp(Here.Positions[Id],Next.Positions[Id],Blend):Here.Positions[Id]);
        if(!Alive){
            Stroke(Pos-FVector2D(5,5),Pos+FVector2D(5,5),3,Paper);
            Stroke(Pos+FVector2D(5,-5),Pos+FVector2D(-5,5),3,Paper);
        } else Marker(Pos,Id==Me?5:3,Id==Me?Amber:Race.Allied(Me,Id)?Mint:Danger);
    }
    Rect(8,8,94,24,Color(0x071111,.87f));
    Text(FString::Printf(TEXT("%02d  ALIVE"),AliveCount),55,11,15,Paper,.5f);
    const float Progress=(Replay.Cursor-Frames[0].Time)/FMath::Max(.01f,Frames.Last().Time-Frames[0].Time);
    Rect(0,417,Side,4,Rail);
    Rect(0,417,Side*Progress,4,Amber);
    for(int N=1;N<Frames.Num();++N){
        const auto& Frame=Frames[N];
        const bool Elim=Frame.Kills>Frames[N-1].Kills;
        const bool Out=(Frames[N-1].Alive & (1u<<Me)) && !(Frame.Alive & (1u<<Me));
        if(!Elim && !Out && Frame.Crates==Frames[N-1].Crates) continue;
        const float Point=(Frame.Time-Frames[0].Time)/FMath::Max(.01f,Frames.Last().Time-Frames[0].Time);
        Rect(Side*Point-1,414,2,10,Out?Danger:Elim?Paper:Mint);
    }
    Rect(Side*Progress-2,413,4,12,Paper);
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
