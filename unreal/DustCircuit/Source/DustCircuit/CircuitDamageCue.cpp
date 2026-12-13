#include "CircuitDamageCue.h"
#include "CircuitHUD.h"
#include "CircuitInterface.h"
#include "CircuitRaceView.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

void ACircuitHUD::DrawDamageCue(const FCircuitRaceView& Race,float S)
{
    const auto& Hit=Race.Rigs[Race.LocalId].DamageCue;
    const float Age=Race.Clock-Hit.At;
    constexpr float Lifetime=1.25f;
    if(Age<0.f || Age>=Lifetime || Hit.Cause==ECircuitDamageCause::Storm) return;

    const TCHAR* Label;
    const TCHAR* Capture;
    switch(Hit.Cause) {
        case ECircuitDamageCause::Gun: Label=TEXT("GUNFIRE");Capture=TEXT("hit-gun");break;
        case ECircuitDamageCause::Missile: Label=TEXT("MISSILE BLAST");Capture=TEXT("hit-missile");break;
        case ECircuitDamageCause::Ram: Label=TEXT("RAM");Capture=TEXT("hit-ram");break;
        case ECircuitDamageCause::Wall: Label=TEXT("WALL IMPACT");Capture=TEXT("hit-wall");break;
        case ECircuitDamageCause::Tree: Label=TEXT("TREE IMPACT");Capture=TEXT("hit-tree");break;
        case ECircuitDamageCause::Rock: Label=TEXT("ROCK IMPACT");Capture=TEXT("hit-rock");break;
        default: return;
    }
    const auto Center=FVector2D(Canvas->SizeX,Canvas->SizeY)*.5;
    const float Alpha=FMath::Clamp((Lifetime-Age)/.60f,0.f,1.f);
    const bool Weapon=Hit.Cause==ECircuitDamageCause::Gun || Hit.Cause==ECircuitDamageCause::Missile;
    auto Color=Weapon ? CircuitInterface::Danger : CircuitInterface::Amber;
    Color.A=Alpha;
    if(Hit.WorldSector<FCircuitDamageCue::SectorCount && PlayerOwner->PlayerCameraManager) {
        const float Heading=Hit.WorldSector*(360.f/FCircuitDamageCue::SectorCount);
        const float ScreenAngle=FMath::FindDeltaAngleDegrees(float(PlayerOwner->PlayerCameraManager->GetCameraRotation().Yaw),Heading);
        const auto* Driver=Cast<ACircuitDriver>(PlayerOwner);
        const float Motion=Driver?Driver->ImpactScale():1.f;
        const float Pulse=Motion*FMath::Clamp(1.f-Age/.25f,0.f,1.f);
        // Keep the permanent cue readable with impact shake disabled. A short
        // edge reflection helps locate an impact without tinting the whole view.
        if(Pulse>0) {
            const double Radians=FMath::DegreesToRadians(double(ScreenAngle));
            const double Side=FMath::Sin(Radians),Front=FMath::Cos(Radians);
            const auto Screen=Center*(2./S);
            auto Edge=Color,Clear=Color;
            Clear.A=0.f;
            if(FMath::Abs(Side)>.08) {
                Edge.A=Pulse*.24f*FMath::Abs(Side);
                if(Side>0) DrawScrim({Screen.X-65,0},{65,Screen.Y},S,Clear,Edge,true);
                else DrawScrim({0,0},{65,Screen.Y},S,Edge,Clear,true);
            }
            if(FMath::Abs(Front)>.08) {
                Edge.A=Pulse*.24f*FMath::Abs(Front);
                if(Front>0) DrawScrim({0,0},{Screen.X,52},S,Edge,Clear);
                else DrawScrim({0,Screen.Y-52},{Screen.X,52},S,Clear,Edge);
            }
        }
        auto Point=[Center,S,ScreenAngle,Pulse](float Offset) {
            const float Angle=FMath::DegreesToRadians(ScreenAngle+Offset);
            return Center+FVector2D(FMath::Sin(Angle),-FMath::Cos(Angle))*((54.f+6.f*Pulse)*S);
        };
        // A short arc leaves the aim point free, including when the threat is straight ahead.
        for(int32 Pass=0;Pass<2;++Pass) {
            const auto Ink=Pass?Color:FLinearColor(.008f,.012f,.014f,Alpha);
            auto Previous=Point(-23.f);
            for(int32 I=1;I<=6;++I) {
                const auto Next=Point(-23.f+I*(46.f/6.f));
                const float Weight=5.f-1.3f*FMath::Abs(I-3.5f);
                DrawLine(Previous.X,Previous.Y,Next.X,Next.Y,Ink,(Pass?Weight:Weight+2.5f)*S);
                Previous=Next;
            }
        }
    }
    DrawLabel(Label,Center/S+FVector2D(0,66),15,S,Color,TEXT("Bold"),.5f,true);

    if(Hit.At!=LastHudDamageAt) {
        LastHudDamageAt=Hit.At;
        ++DamageHudEvents;
        const uint8 Mask=1u<<uint8(Hit.Cause);
        const bool NewKind=(DamageHudKinds&Mask)==0;
        DamageHudKinds|=Mask;
        static const bool CaptureDamage=FParse::Param(FCommandLine::Get(),TEXT("CircuitDamageCheck"));
        if(NewKind && CaptureDamage) {
            auto* Game=GetWorld()->GetAuthGameMode<ACircuitRoyale>();
            if(Game && Game->IsPlaytest()) Game->TestCapture(Capture);
        }
    }
}
