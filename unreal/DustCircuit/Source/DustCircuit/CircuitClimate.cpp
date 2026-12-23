#include "CircuitField.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "ProceduralMeshComponent.h"
#include "Scalability.h"

namespace
{
constexpr double Span=4200.;
constexpr double Reach=Span*.5;
}

void ACircuitField::SetClimate(int32 District)
{
    if(GetNetMode()==NM_DedicatedServer || !FApp::CanEverRender()) return;
    const int32 Quality=FMath::Clamp(Scalability::GetQualityLevels().EffectsQuality,0,2);
    if(District==Climate && Quality==ClimateQuality) return;
    Climate=District;
    ClimateQuality=Quality;
    Airborne->ClearAllMeshSections();
    Wind.Reset();
    const bool Snow=District==1, Ash=District==3, Sand=District==0, Rain=District==2;
    if(!Snow && !Ash && !Sand && !Rain) return;

    // Separate from match randomness. Every flake shares one translucent mesh section.
    FRandomStream Random(2458+District);
    const int32 Count=Snow?760+Quality*220:Ash?300+Quality*130:Rain?520+Quality*260:96+Quality*32;
    AirVertices.SetNumZeroed(4*Count);
    AirColors.SetNumZeroed(4*Count);
    AirUV.Reset(4*Count);
    Wind.Reserve(Count);
    for(int32 I=0;I<Count;++I){
        auto& Particle=Wind.AddDefaulted_GetRef();
        Particle.Seed=FVector(Random.FRand(),Random.FRand(),Random.FRand())*Span;
        const float V=Random.FRandRange(.6f,1.45f);
        if(Snow){
            Particle.Velocity=FVector(-32,102,-135)*V;
            Particle.Tint=FColor(242,249,255,246);
            Particle.Size=Random.FRandRange(2.1f,5.1f);
        }else if(Ash){
            const bool Hot=I%3==0;
            Particle.Velocity=FVector(42,-124,Hot?88:-57)*V;
            Particle.Tint=Hot?FColor(255,99,24,241):FColor(69,64,61,148);
            Particle.Size=Random.FRandRange(1.8f,4.9f);
        }else if(Rain){
            Particle.Velocity=FVector(210,120,-2350)*FMath::Lerp(.86f,1.14f,Random.FRand());
            Particle.Tint=FColor(176,196,208,82);
            Particle.Size=Random.FRandRange(.55f,1.05f);
            Particle.Streak=Random.FRandRange(34.f,62.f);
        }else{
            Particle.Velocity=FVector(68,267,-6)*V;
            Particle.Tint=FColor(207,164,95,123);
            Particle.Size=Random.FRandRange(1.5f,3.4f);
        }
        AirUV.Append({FVector2D(.12,.12),FVector2D(.88,.12),FVector2D(.88,.88),FVector2D(.12,.88)});
    }
}

void ACircuitField::TickClimate()
{
    const auto* Local=GetWorld()->GetFirstPlayerController();
    if(!Local || !Local->PlayerCameraManager) return;
    const auto* Camera=Local->PlayerCameraManager.Get();
    const auto Eye=Camera->GetCameraLocation();
    const FRotationMatrix Rotation(Camera->GetCameraRotation());
    const auto Forward=Rotation.GetScaledAxis(EAxis::X);
    const auto Right=Rotation.GetScaledAxis(EAxis::Y),Up=Rotation.GetScaledAxis(EAxis::Z);
    const double T=GetWorld()->GetTimeSeconds();
    const double Gust=24.*FMath::Sin(.83*T)+29.*FMath::Sin(.35*T);
    int32 Vertex=0;
    for(const auto& Particle:Wind){
        // World-anchored tiling keeps the flakes moving past the bonnet as the car turns.
        const FVector Offset=Particle.Seed+Particle.Velocity*T+FVector(Gust,Gust*1.8,0)-Eye;
        const FVector Delta=Offset-Offset.GridSnap(Span);
        const double Depth=FVector::DotProduct(Delta,Forward);
        const double DistanceSq=Delta.SizeSquared();
        if(Depth<155 || DistanceSq>=Reach*Reach) continue;
        const double Fade=FMath::SmoothStep(155.,510.,Depth)*(1.-FMath::SmoothStep(Reach*Reach*.56,Reach*Reach,DistanceSq));
        const auto Center=Eye+Delta;
        FVector X=Right*Particle.Size,Y=Up*Particle.Size;
        if(Particle.Streak>0.f) {
            // Raindrops stretch along their fall and always turn their face to the lens.
            const FVector Fall=Particle.Velocity.GetSafeNormal();
            Y=-Fall*Particle.Streak;
            X=FVector::CrossProduct(Fall,Delta.GetSafeNormal())*Particle.Size;
        }
        AirVertices[Vertex]=Center-X+Y;
        AirVertices[Vertex+1]=Center+X+Y;
        AirVertices[Vertex+2]=Center+X-Y;
        AirVertices[Vertex+3]=Center-X-Y;
        FColor Tint=Particle.Tint;
        Tint.A=FMath::RoundToInt(Tint.A*Fade);
        for(int32 K=0;K<4;++K) AirColors[Vertex++]=Tint;
    }
    for(;Vertex<AirVertices.Num();++Vertex) AirVertices[Vertex]=Eye;
    if(Airborne->GetNumSections()==0){
        TArray<int32> Indices;
        Indices.Reserve(Wind.Num()*6);
        for(int I=0;I<AirVertices.Num();I+=4) Indices.Append({I,I+1,I+2,I,I+2,I+3});
        Airborne->CreateMeshSection(0,AirVertices,Indices,{},AirUV,AirColors,{},false);
    }else{
        Airborne->UpdateMeshSection(0,AirVertices,{},AirUV,AirColors,{});
    }
}
