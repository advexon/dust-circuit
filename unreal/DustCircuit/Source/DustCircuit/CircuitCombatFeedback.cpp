#include "CircuitHUD.h"
#include "CircuitInterface.h"
#include "CircuitRaceView.h"
#include "CircuitSoundscape.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"
#include "WheeledVehiclePawn.h"

namespace
{
constexpr double NumberLife=.95, BannerLife=2.1, ChainWindow=12.;

const TCHAR* ChainName(int32 Count)
{
    return Count>=4 ? TEXT("RAMPAGE") : Count==3 ? TEXT("TRIPLE ELIMINATION") : Count==2 ? TEXT("DOUBLE ELIMINATION") : TEXT("ELIMINATED");
}
}

void ACircuitHUD::DrawCombatFeedback(const FCircuitRaceView& Race,float S)
{
    using namespace CircuitInterface;
    const auto& Local=Race.Rigs[Race.LocalId];
    auto* Player=Cast<ACircuitDriver>(PlayerOwner);
    auto* Sound=GetWorld()->GetSubsystem<UCircuitSoundscape>();
    const double Now=GetWorld()->GetTimeSeconds();
    const float Motion=Player?Player->ImpactScale():1.f;
    const float W=Canvas->SizeX/S,H=Canvas->SizeY/S;
    const bool Squads=Race.TeamSize()>1;
    const int32 Remaining=Squads?Race.TeamsAlive:Race.AliveCount;
    auto& F=Combat;

    // A new car, or a late join, starts from the current totals. Nothing that
    // happened before the driver was watching is announced.
    if(F.Driver.Get()!=Local.Car.Get()) {
        F={};
        F.Driver=Local.Car.Get();
        F.StrikeAt=Local.Strike.At;
        F.KillAt=Local.Strike.KillAt;
        F.Kills=Local.Kills;
        F.Remaining=Remaining;
        F.HullLow=Local.Hull<30.f;
    }
    if(Race.Stage!=ECircuitStage::Racing) return;

    const bool Struck=Local.Strike.At>F.StrikeAt, Killed=Local.Kills>F.Kills;
    if(Struck) {
        F.StrikeAt=Local.Strike.At;
        F.StrikeSeen=Now;
        ++StrikesShown;
        if(Sound && !Killed) Sound->Combat(ECircuitCue::Hit,FMath::Clamp(.96f+Local.Strike.Damage*.0022f,.96f,1.16f));
    }
    if(Killed) {
        F.Kills=Local.Kills;
        F.KillSeen=Now;
        F.Chain.RemoveAll([Now](double At){return Now-At>ChainWindow;});
        F.Chain.Add(Now);
        const FString Rival=Race.Rigs.IsValidIndex(Local.Strike.KillVictim)?Race.Rigs[Local.Strike.KillVictim].Name:FString(TEXT("Rival"));
        // A chain replaces the banner it grew from.
        F.Banners.RemoveAll([](const FBanner& B){return B.Tint==Amber;});
        F.Banners.Insert({ChainName(F.Chain.Num()),FString::Printf(TEXT("%s    /    %d %s"),*Rival.ToUpper(),Local.Kills,
            Local.Kills==1?TEXT("ELIMINATION"):TEXT("ELIMINATIONS")),Amber},0);
        if(Sound) Sound->Combat(ECircuitCue::Elimination,1.f+.05f*FMath::Min(3,F.Chain.Num()-1));
    }
    if(Remaining<F.Remaining && Local.Alive()) {
        const TCHAR* Call=nullptr;
        if(Squads) Call=Remaining==2 && Race.TeamPlace.Num()>2 ? TEXT("FINAL TWO TEAMS") : nullptr;
        else Call=Remaining==5?TEXT("FINAL FIVE"):Remaining==3?TEXT("FINAL THREE"):Remaining==2?TEXT("FINAL TWO"):nullptr;
        if(Call) {
            F.Banners.RemoveAll([](const FBanner& B){return B.Tint==Mint;});
            F.Banners.Add({Call,Remaining==2?TEXT("One rival left"):TEXT("The storm is closing on the last buggies"),Mint});
            if(Squads) F.Banners.Last().Detail=TEXT("One squad stands between you and the win");
        }
    }
    F.Remaining=Remaining;
    const bool Low=Local.Alive() && Local.Hull<30.f;
    if(Low && !F.HullLow && Sound) Sound->Combat(ECircuitCue::HullLow);
    F.HullLow=Low;
    if(Race.ShowAtlas) return;
    auto* Game=GetWorld()->GetAuthGameMode<ACircuitRoyale>();
    const bool Recording=Game && Game->IsPlaytest();

    if(Low) {
        // A steady rim with motion reduced, a slow breath otherwise.
        const float Breath=Motion>0.f ? .5f+.5f*FMath::Sin(float(Now)*4.4f) : .5f;
        const float Weight=(.10f+.10f*FMath::GetRangePct(30.f,0.f,Local.Hull))*(.65f+.35f*Breath);
        const auto Edge=Danger.CopyWithNewOpacity(Weight),Clear=Danger.CopyWithNewOpacity(0.f);
        DrawScrim({0,0},{W,74},S,Edge,Clear);
        DrawScrim({0,H-74},{W,74},S,Clear,Edge);
        DrawScrim({0,0},{96,H},S,Edge,Clear,true);
        DrawScrim({W-96,0},{96,H},S,Clear,Edge,true);
        if(Recording && !F.CapturedHull) {Game->TestCapture(TEXT("hull-low"));F.CapturedHull=true;}
    }

    const double Age=Now-F.StrikeSeen;
    if(Age>=0. && Age<NumberLife && Local.Strike.Damage>=.5f && (!Player || Player->ShowDamageNumbers())) {
        FVector2D At(W*.5f+38,H*.5f-34);
        const auto* Victim=Race.Rigs.IsValidIndex(Local.Strike.Victim)?&Race.Rigs[Local.Strike.Victim]:nullptr;
        FVector2D Pixel;
        if(Victim && Victim->Car.IsValid() && PlayerOwner->ProjectWorldLocationToScreen(Victim->Position()+FVector(0,0,185),Pixel,true)) {
            // Clear of the nameplate, instruments and minimap at any range.
            const FVector2D P=Pixel/S+FVector2D(34,-10);
            if(P.X>330 && P.X<W-345 && P.Y>150 && P.Y<H-230) At=P;
        }
        const float Rise=float(Age/NumberLife);
        const bool Final=Now-F.KillSeen<NumberLife && Local.Strike.KillVictim==Local.Strike.Victim;
        const float Pop=Motion*FMath::Clamp(1.f-float(Age)/.12f,0.f,1.f);
        auto Tint=Final?Danger:Local.Strike.Damage>=30.f?Amber:Paper;
        Tint.A=FMath::Clamp((1.f-Rise)/.35f,0.f,1.f);
        DrawLabel(FString::FromInt(FMath::RoundToInt(Local.Strike.Damage)),At-FVector2D(0,20.f*Rise),
            (Local.Strike.Damage>=30.f?25.f:21.f)+5.f*Pop,S,Tint,TEXT("Bold"),.5f,true);
    }

    if(F.Banners.IsEmpty() || (Race.Clock<.9f)) return;
    auto& Banner=F.Banners[0];
    if(Banner.Shown<0.) {Banner.Shown=Now;++BannersShown;}
    const float Shown=float(Now-Banner.Shown);
    if(Shown>=BannerLife) {F.Banners.RemoveAt(0);return;}
    const float In=FMath::Clamp(Shown/.16f,0.f,1.f),Out=FMath::Clamp((BannerLife-Shown)/.35f,0.f,1.f);
    const float Alpha=FMath::Min(In,Out),Slide=(1.f-In)*(1.f-In)*14.f*Motion;
    const float Mid=W*.5f,Top=94.f-Slide;
    const auto Core=Color(0x0c1116,.80f*Alpha),Fade=Color(0x0c1116,0.f);
    DrawScrim({Mid-250,Top},{120,59},S,Fade,Core,true);
    DrawRect(Core,(Mid-130)*S,Top*S,260*S,59*S);
    DrawScrim({Mid+130,Top},{120,59},S,Core,Fade,true);
    if(Recording && !F.CapturedBanner && Banner.Tint==Amber && Shown>.2f) {
        Game->TestCapture(TEXT("elimination"));
        F.CapturedBanner=true;
    }
    const auto Accent=Banner.Tint.CopyWithNewOpacity(Alpha);
    const float Reach=84.f*FMath::InterpEaseOut(0.f,1.f,In,3.f);
    DrawRect(Accent,(Mid-Reach)*S,Top*S,Reach*2*S,2*S);
    DrawLabel(Banner.Title,{Mid,Top+6},29,S,Accent,TEXT("Bold Italic"),.5f);
    DrawLabel(Banner.Detail,{Mid,Top+38},14,S,Paper.CopyWithNewOpacity(Alpha),TEXT("Bold"),.5f);
}
