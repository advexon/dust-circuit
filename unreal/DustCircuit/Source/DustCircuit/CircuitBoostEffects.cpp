#include "CircuitField.h"
#include "CircuitBodyDamage.h"
#include "CircuitDriveAudio.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/World.h"
#include "ProceduralMeshComponent.h"
#include "WheeledVehiclePawn.h"

namespace
{
    constexpr int32 Ports=4, Sides=7, Rings=5;

    FVector ExhaustPort(int32 Port,bool Folded)
    {
        // Match rear_assembly and warp in Tools/Production/author_vehicle_trim.py.
        const double X=-178.3, Y=(Port>=2 ? 1. : -1.)*(Port%2 ? 48.7 : 37.3);
        FVector P(X,Y,67.);
        if(Folded)
        {
            P.X+=25.+8.*FMath::Cos(Y*.055);
            P.Y+=6.*FMath::Sin(X*.082);
            P.Z+=8.+9.*FMath::Sin(X*.084+Y*.045);
        }
        return P;
    }
}

void ACircuitField::BoostWake(AWheeledVehiclePawn* Car,float Strength)
{
    if(!IsValid(Car) || Strength<=0.f || !NearViewer(Car->GetActorLocation())) return;
    auto* Jet=Jets.FindByPredicate([Car](const FBoostJet& J){ return J.Car.Get()==Car; });
    if(!Jet)
    {
        Jet=&Jets.AddDefaulted_GetRef();
        Jet->Car=Car;
    }
    Jet->LastDriven=GFrameCounter;
    Jet->Target=FMath::Clamp(Strength,0.f,1.f);
}

void ACircuitField::TickJets(float Dt)
{
    // One shared update. A burst reuses the previous mesh on this car. The
    // nozzles follow its actual physics pose even between network snapshots.
    const float Now=GetWorld()->GetTimeSeconds();
    for(int32 I=Jets.Num()-1;I>=0;--I)
    {
        auto& Jet=Jets[I];
        auto* Car=Jet.Car.Get();
        if(!Car){ Jets.RemoveAtSwap(I,EAllowShrinking::No); continue; }
        if(Jet.LastDriven+1<GFrameCounter || Car->IsHidden()) Jet.Target=0;
        if(Jet.Target==0 && Jet.Power==0) continue;
        if(!Jet.Audio.IsValid()) Jet.Audio=Car->FindComponentByClass<UCircuitDriveAudio>();
        if(!Jet.Body.IsValid()) Jet.Body=Car->FindComponentByClass<UCircuitBodyDamage>();
        if(Jet.Audio.IsValid()) Jet.Audio->SetBoost(Jet.Target);
        Jet.Power=FMath::Lerp(Jet.Power,Jet.Target,1.f-FMath::Exp(-Dt*26.f));
        if(Car->IsHidden() || (Jet.Target==0 && Jet.Power<.035f))
        {
            Jet.Power=0.f;
            Jet.NextWake=0.f;
            if(Jet.Mesh.IsValid()) Jet.Mesh->SetVisibility(false);
            continue;
        }
        DrawJets(Jet,Now);
        ++RenderedBoostFrames;

        // A little extra kick from the rear tires. Use the tire sampler's
        // ground contact and surface mix to avoid a dust trail in midair.
        Jet.NextWake-=Dt;
        if(Jet.NextWake>0.f || !Jet.Audio.IsValid() || Jet.Target==0.f) continue;
        Jet.NextWake=.10f;
        const float TireDust=Jet.Audio->LooseContact()*Jet.Power;
        if(TireDust<.13f || Car->GetVelocity().SizeSquared2D()<FMath::Square(650.)) continue;
        const FColor Soil=Climate==1?FColor(205,220,234):Climate==0?FColor(162,112,64):
            Climate==3?FColor(99,86,81):FColor(141,123,94);
        for(int32 Side:{-1,1})
        {
            const auto& Pose=Car->GetActorTransform();
            const FVector Point=Pose.TransformPositionNoScale(FVector(-184,89*Side,19));
            const FVector Drift=Pose.TransformVectorNoScale(FVector(-146,97*Side,76));
            AddCloud(Point,Drift,Soil,55.f+34.f*TireDust,.42f*TireDust,.54f);
        }
    }
}

void ACircuitField::DrawJets(FBoostJet& Jet,float Time)
{
    auto* Car=Jet.Car.Get();
    auto* Mesh=Jet.Mesh.Get();
    const bool Create=Mesh==nullptr;
    if(Create)
    {
        Mesh=NewObject<UProceduralMeshComponent>(Car);
        Mesh->SetupAttachment(Car->GetRootComponent());
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetGenerateOverlapEvents(false);
        Mesh->SetCastShadow(false);
        Mesh->SetCanEverAffectNavigation(false);
        Mesh->SetCullDistance(8500.f);
        Mesh->SetMaterial(0,Embers->GetMaterial(0));
        Mesh->SetMaterial(1,Boundary->GetMaterial(0));
        Mesh->RegisterComponent();
        Jet.Mesh=Mesh;
    }
    if(!Mesh->IsVisible()) Mesh->SetVisibility(true);
    if(JetTriangles.IsEmpty())
    {
        JetVertices.SetNumUninitialized(Ports*Rings*Sides);
        JetColors.SetNumUninitialized(JetVertices.Num());
        for(int32 P=0;P<Ports;++P)
            for(int32 Row=0;Row<Rings-1;++Row)
                for(int32 S=0;S<Sides;++S)
                {
                    const int32 Base=(P*Rings+Row)*Sides;
                    const int32 A=Base+S, B=Base+(S+1)%Sides;
                    JetTriangles.Append({A,B,A+Sides,B,B+Sides,A+Sides});
                }
    }

    // Compact luminous core and a tapered translucent flame with a cool
    // root and a warm, turbulent fringe. Four pipes share both draw calls.
    static constexpr float Profile[Rings]={.8f,1.f,.81f,.53f,0.f};
    static const FColor Band[Rings]={{70,152,255,186},{105,190,255,140},{255,196,106,123},
        {255,78,18,66},{241,44,7,0}};
    const bool Folded=Jet.Body.IsValid() && Jet.Body->Wear.RearCrush>=24;
    const float Flow=FMath::Clamp(float(Car->GetVelocity().Size2D())/3200.f,0.f,1.f);
    const float Pulse=Time*31.f+float(Car->GetUniqueID()%47);
    for(int32 Section=0;Section<2;++Section)
    {
        for(int32 P=0;P<Ports;++P)
        {
            const FVector Port=ExhaustPort(P,Folded);
            const float Wave=Pulse+P*2.17f;
            const float Length=(Section?65.f:24.f)*Jet.Power*(.84f+.30f*Flow+.14f*FMath::Sin(Wave));
            const float Radius=(Section?7.2f:3.4f)*FMath::Sqrt(Jet.Power);
            for(int32 Row=0;Row<Rings;++Row)
            {
                const float T=float(Row)/(Rings-1);
                const FVector Center=Port+FVector(-T*Length,T*T*3.4f*FMath::Sin(Wave*.71f+T),
                    T*T*(2.7f*FMath::Cos(Wave)-4.f));
                FColor Tint=Band[Row];
                Tint.A=uint8(Tint.A*Jet.Power);
                for(int32 S=0;S<Sides;++S)
                {
                    const int32 Index=(P*Rings+Row)*Sides+S;
                    const float Angle=(2.f*PI/Sides)*S;
                    const float R=Radius*Profile[Row]*(1.f+.16f*T*FMath::Sin(Wave+Angle*3.f));
                    JetVertices[Index]=Center+FVector(0,R*FMath::Cos(Angle),R*FMath::Sin(Angle));
                    JetColors[Index]=Tint;
                }
            }
        }
        if(Create) Mesh->CreateMeshSection(Section,JetVertices,JetTriangles,{},{},JetColors,{},false);
        else Mesh->UpdateMeshSection(Section,JetVertices,{},{},JetColors,{});
    }
}
