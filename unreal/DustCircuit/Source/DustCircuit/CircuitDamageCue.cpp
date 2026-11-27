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
        auto Point=[Center,S,ScreenAngle](float Offset) {
            const float Angle=FMath::DegreesToRadians(ScreenAngle+Offset);
            return Center+FVector2D(FMath::Sin(Angle),-FMath::Cos(Angle))*(54.f*S);
        };
        // A short arc leaves the aim point free, including when the threat is straight ahead.
        for(int32 Pass=0;Pass<2;++Pass) {
            const auto Ink=Pass?Color:FLinearColor(.008f,.012f,.014f,Alpha);
            auto Previous=Point(-23.f);
            for(int32 I=1;I<=6;++I) {
                const auto Next=Point(-23.f+I*(46.f/6.f));
                DrawLine(Previous.X,Previous.Y,Next.X,Next.Y,Ink,(Pass?3.5f:6.5f)*S);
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
