#include "CircuitHUD.h"
#include "CircuitMountainCamera.h"
#include "CircuitInterface.h"
#include "CircuitRaceView.h"
#include "Engine/Canvas.h"
#include "WheeledVehiclePawn.h"

void ACircuitHUD::DrawWeaponSight(const FCircuitRaceView& Race,float Scale)
{
    using namespace CircuitInterface;
    const auto& Driver=Race.Rigs[Race.LocalId];
    const double Now=FPlatformTime::Seconds();
    if(ReticleDriver.Get()!=Driver.Car.Get() || ReticleShots>Driver.Shots) {
        ReticleDriver=Driver.Car.Get();
        ReticleShots=Driver.Shots;
        ShotPulseAt=-10.;
    }
    // The server's shot count also reaches remote drivers. Dry clicks and repairs never kick the sight.
    if(Driver.Shots>ReticleShots) {
        ShotPulseAt=Now;
        ReticleShots=Driver.Shots;
    }
    if(Race.ShowAtlas) return;
    const float Kick=FMath::Clamp(1.-(Now-ShotPulseAt)/.18,0.,1.);
    const float Gap=4.f+6.f*Kick*Kick;
    FVector2D Center(Canvas->SizeX*.5,Canvas->SizeY*.5);
    // Free look moves the view independently of the buggy's firing line.
    if(const auto* Camera=Cast<ACircuitMountainCamera>(PlayerOwner->PlayerCameraManager);
       Camera && !FMath::IsNearlyZero(Camera->VerticalLook())) {
        FRotator Forward=Camera->GetCameraRotation();
        Forward.Pitch-=Camera->VerticalLook();
        if(!PlayerOwner->ProjectWorldLocationToScreen(Camera->GetCameraLocation()+Forward.Vector()*10000.,Center,true)
            || Center.Y<15.*Scale || Center.Y>Canvas->SizeY-15.*Scale) return;
    }
    auto Stroke=[&](FVector2D A,FVector2D B,FLinearColor Ink,float Width){
        A=Center+A*Scale;
        B=Center+B*Scale;
        DrawLine(A.X,A.Y,B.X,B.Y,FLinearColor(0.01,0.016,0.017,.82f*Ink.A),Scale*(Width+1.5f));
        DrawLine(A.X,A.Y,B.X,B.Y,Ink,Scale*Width);
    };
    Stroke({-Gap-5,0},{-Gap,0},Paper,1.45f);
    Stroke({Gap,0},{Gap+5,0},Paper,1.45f);
    const float KillAge=Race.Clock-Driver.Strike.KillAt;
    if(KillAge>=0 && KillAge<.55f) {
        // A knockout closes a wider red cross on the aim point.
        const float Fade=FMath::Min(1.f,(.55f-KillAge)/.2f);
        const float Open=7.f+5.f*FMath::Square(FMath::Clamp(1.f-KillAge/.14f,0.f,1.f));
        const auto Mark=Danger.CopyWithNewOpacity(Fade);
        for(const auto Direction:{FVector2D(-1,-1),FVector2D(1,-1),FVector2D(-1,1),FVector2D(1,1)})
            Stroke(Direction*Open,Direction*(Open+7.f),Mark,2.6f);
        return;
    }
    const float Age=Race.Clock-Driver.LastConfirm;
    if(Age>=0 && Age<.26f) {
        const float Fade=FMath::Min(1.f,(.26f-Age)/.08f);
        const FLinearColor Hit(Amber.R,Amber.G,Amber.B,Fade);
        for(const auto Direction:{FVector2D(-1,-1),FVector2D(1,-1),FVector2D(-1,1),FVector2D(1,1)})
            Stroke(Direction*5.f,Direction*9.f,Hit,1.7f);
    }
}
