#include "CircuitField.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "ProceduralMeshComponent.h"
#include "Sound/SoundBase.h"

namespace
{
constexpr int MaxClouds = 96;
constexpr float ChipLife = .68f;
// A snow wake fans out close to the road. Fine ash and hot tire smoke hang in the air longer.
struct FWakeSurface { FColor Tint; float Radius,Opacity,Life; FVector Breeze; float Rise,Spread; };
const FWakeSurface WakeSurfaces[] = {
    {FColor(153,119,84),1.f,.80f,1.10f,{38,12,0},39,1.f},
    {FColor(212,224,231),.88f,.86f,.72f,{28,-18,0},22,1.52f},
    {FColor(129,124,114),.81f,.60f,.82f,{15,27,0},29,.82f},
    {FColor(114,105,98),1.06f,.73f,1.27f,{-18,32,0},51,1.14f},
    {FColor(156,158,157),.77f,.63f,1.13f,{12,16,0},57,.72f}
};
}

bool ACircuitField::NearViewer(const FVector& P) const
{
    const auto* PC = GetWorld()->GetFirstPlayerController();
    return GetNetMode()!=NM_DedicatedServer && PC && PC->PlayerCameraManager &&
        FVector::DistSquared(P, PC->PlayerCameraManager->GetCameraLocation()) < FMath::Square(14500.);
}

void ACircuitField::AddCloud(const FVector& P, const FVector& Drift, FColor Tint, float Size, float Alpha, float Life,bool Fire)
{
    if (Clouds.Num() >= (Fire ? MaxClouds : MaxClouds-12)) return;
    Clouds.Add({P, Drift, Tint, 0.f, Life, Size, Alpha, FMath::FRandRange(-PI, PI),Fire});
}

void ACircuitField::TireWakes_Implementation(const TArray<FTireWake>& Events)
{
    for (const auto& Event : Events)
    {
        if (Event.Surface >= UE_ARRAY_COUNT(WakeSurfaces) || !NearViewer(Event.Position)) continue;
        const auto& Dust=WakeSurfaces[Event.Surface];
        const float Strength = Event.Strength / 255.f;
        const int Count = Event.Landing ? 5 : 2;
        for (int I=0; I<Count && Clouds.Num()<MaxClouds-12; ++I)
        {
            const FVector Side = FMath::VRand().GetSafeNormal2D();
            const FVector Start = Event.Position + Side*(Event.Landing ? 55.f : 12.f) + FVector(0,0,16);
            const FVector Drift=Side*(Event.Landing?122.f:40.f)*Dust.Spread+Dust.Breeze+FVector(0,0,Dust.Rise*(.7f+.88f*Strength));
            AddCloud(Start,Drift,Dust.Tint,(25+Strength*57)*Dust.Radius,
                (.18f+Strength*.42f)*Dust.Opacity,(.54f+Strength*.48f)*Dust.Life);
            ++RenderedTireClouds;
        }
    }
}

void ACircuitField::CrateImpact_Implementation(FVector_NetQuantize GroundPoint, FVector_NetQuantize Velocity)
{
    if (!NearViewer(GroundPoint)) return;
    ++RenderedCrates;
    PlayImpactSound(CrateCue,GroundPoint,.55f,FMath::FRandRange(.93f,1.06f));
    for (int I=0; I<5 && Chips.Num()<50; ++I)
    {
        const FVector Side = FVector::ForwardVector.RotateAngleAxis(I*72.f+FMath::FRandRange(-18.f,18.f), FVector::UpVector);
        const FVector Start = GroundPoint + Side*38 + FVector(0,0,48);
        Chips.Add({Start, Side*180 + Velocity*.22 + FVector(0,0,192+I*15),
            FRotator(FMath::FRandRange(-340.f,340.f), I*71.f, FMath::FRandRange(-240.f,240.f)), 0});
        Splinters->AddInstance(FTransform(Side.Rotation(),Start,FVector(.41,.095,.13)));
    }
    AddCloud(GroundPoint+FVector(0,0,58),Velocity*.09+FVector(0,0,62),FColor(148,110,69),74,.65f,.77f);
}

void ACircuitField::TickParticles(float Dt)
{
    for (int I=Chips.Num()-1; I>=0; --I)
    {
        auto& Chip = Chips[I];
        Chip.Age += Dt;
        if (Chip.Age>=ChipLife)
        {
            Splinters->RemoveInstance(I);
            Chips.RemoveAtSwap(I,EAllowShrinking::No);
            continue;
        }
        const float T = Chip.Age;
        const FVector P = Chip.Start + Chip.Velocity*T - FVector(0,0,490*T*T);
        // UE's instance data manager uploads changed transforms without rebuilding the mesh proxy.
        Splinters->UpdateInstanceTransform(I,FTransform(Chip.Spin*T,P,FVector(.41,.095,.13)),false,false);
    }
    if (Clouds.IsEmpty()) return;
    for (auto& C : Clouds) C.Age+=Dt;
    Clouds.RemoveAllSwap([](const FCloud& C){ return C.Age>=C.Life; },EAllowShrinking::No);
    if (Clouds.IsEmpty()) { Vapor->SetVisibility(false); return; }
    const auto* PC = GetWorld()->GetFirstPlayerController();
    if (!PC || !PC->PlayerCameraManager) return;
    const auto* Camera = PC->PlayerCameraManager.Get();
    const FRotationMatrix Axes(Camera->GetCameraRotation());
    const FVector Right=Axes.GetScaledAxis(EAxis::Y), Up=Axes.GetScaledAxis(EAxis::Z);
    const FVector Forward=Axes.GetScaledAxis(EAxis::X);
    Clouds.Sort([Forward](const FCloud& A,const FCloud& B){
        return FVector::DotProduct(A.Origin-B.Origin,Forward)>0;
    });
    const bool First = CloudVertices.IsEmpty();
    if (First)
    {
        CloudVertices.SetNumUninitialized(MaxClouds*4);
        CloudColors.SetNumZeroed(MaxClouds*4);
        for (int I=0; I<MaxClouds; ++I)
            CloudUV.Append({FVector2D(0,0),FVector2D(1,0),FVector2D(1,1),FVector2D(0,1)});
    }
    int V=0;
    for (const auto& C : Clouds)
    {
        const float T = C.Age/C.Life;
        const FVector Center = C.Origin+C.Drift*C.Age*(1.f-.32f*T);
        const float Radius = C.Radius*(.48f+1.22f*T);
        float S,Cos;
        FMath::SinCos(&S,&Cos,C.Angle+.23f*T);
        const FVector X=(Cos*Right+S*Up)*Radius, Y=(Cos*Up-S*Right)*Radius;
        FColor Color=C.Tint;
        if(C.Fire)
        {
            const float Cooling=FMath::SmoothStep(.26f,.84f,T);
            Color.R=FMath::Lerp(float(C.Tint.R),43.f,Cooling);
            Color.G=FMath::Lerp(float(C.Tint.G),37.f,Cooling);
            Color.B=FMath::Lerp(float(C.Tint.B),34.f,Cooling);
        }
        Color.A=FMath::RoundToInt(255*C.Opacity*FMath::Min(1.f,T/.11f)*(1.f-T)*(1.f-T));
        CloudVertices[V]=Center-X+Y; CloudVertices[V+1]=Center+X+Y;
        CloudVertices[V+2]=Center+X-Y; CloudVertices[V+3]=Center-X-Y;
        for(int J=0;J<4;++J) CloudColors[V++]=Color;
    }
    // Collapse unused quads at an active particle to keep local bounds tight and skip rasterization.
    for (; V<CloudVertices.Num(); ++V) CloudVertices[V]=CloudVertices[0];
    if (First)
    {
        TArray<int32> Indices;
        for (int I=0; I<MaxClouds*4; I+=4) Indices.Append({I,I+1,I+2,I,I+2,I+3});
        Vapor->CreateMeshSection(0,CloudVertices,Indices,{},CloudUV,CloudColors,{},false);
    }
    else Vapor->UpdateMeshSection(0,CloudVertices,{},CloudUV,CloudColors,{});
    Vapor->SetVisibility(true);
}
