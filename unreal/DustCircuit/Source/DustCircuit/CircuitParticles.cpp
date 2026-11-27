#include "CircuitField.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "ProceduralMeshComponent.h"

namespace
{
constexpr int MaxClouds = 96;
constexpr float ChipLife = .68f;
// Ground powder in district order, followed by road tire smoke.
const FColor SurfaceColors[] = {
    FColor(146,101,60), FColor(203,223,239), FColor(111,112,109),
    FColor(103,90,85), FColor(148,148,146)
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
        if (Event.Surface >= UE_ARRAY_COUNT(SurfaceColors) || !NearViewer(Event.Position)) continue;
        const float Strength = Event.Strength / 255.f;
        const int Count = Event.Landing ? 5 : 2;
        for (int I=0; I<Count && Clouds.Num()<MaxClouds-12; ++I)
        {
            const FVector Side = FMath::VRand().GetSafeNormal2D();
            const FVector Start = Event.Position + Side*(Event.Landing ? 55.f : 12.f) + FVector(0,0,16);
            const FVector Drift = Side*(Event.Landing ? 122.f : 40.f) + FVector(18,8,42+Strength*54);
            AddCloud(Start, Drift, SurfaceColors[Event.Surface], 25+Strength*57, .18f+Strength*.42f, .54f+Strength*.48f);
            ++RenderedTireClouds;
        }
    }
}

void ACircuitField::CrateImpact_Implementation(FVector_NetQuantize GroundPoint, FVector_NetQuantize Velocity)
{
    if (!NearViewer(GroundPoint)) return;
    ++RenderedCrates;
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
