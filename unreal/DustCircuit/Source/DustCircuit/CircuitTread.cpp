#include "CircuitField.h"
#include "ChaosWheeledVehicleMovementComponent.h"
#include "ChaosVehicleWheel.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "ProceduralMeshComponent.h"
#include "WheeledVehiclePawn.h"

// One non-colliding mesh for the viewed buggy. Use the suspension contacts
// instead of a plane under the car, so marks stop at a jump or rollover.
void ACircuitField::TickTread()
{
    if(Climate<0 || GetNetMode()==NM_DedicatedServer || !FApp::CanEverRender()) return;
    const double Now=GetWorld()->GetTimeSeconds();
    if(Now<NextStamp) return;
    NextStamp=Now+.030;
    const auto* PC=GetWorld()->GetFirstPlayerController();
    auto* Car=PC ? Cast<AWheeledVehiclePawn>(PC->GetViewTarget()) : nullptr;
    auto* Drive=IsValid(Car) && !Car->IsHidden() ? Cast<UChaosWheeledVehicleMovementComponent>(Car->GetVehicleMovementComponent()) : nullptr;
    if(!Drive || Drive->GetNumWheels()!=4 || Drive->Wheels.Num()!=4) {
        Tread->SetVisibility(false);
        TrailCar.Reset();
        return;
    }
    if(TrailCar.Get()!=Car) {
        for(auto& Edge:LastPrint) Edge.Time=-10.;
        Tracks.Reset();
        TrackCursor=0;
        TrailCar=Car;
        Tread->SetVisibility(true);
    }
    constexpr int Count=176,Steps=18;
    constexpr double Width[]={-1.,-.77,-.22,0.,.22,.77,1.};
    constexpr float Weight[]={0.f,.84f,1.f,.39f,1.f,.84f,0.f};
    constexpr int N=UE_ARRAY_COUNT(Width),Foot=Steps+1;
    const FVector Up=Car->GetActorUpVector();
    const FVector Right=Car->GetActorRightVector();
    const FVector Origin=Car->GetActorLocation();
    const FVector Forward=Car->GetActorForwardVector();
    const float Speed=Car->GetVelocity().Size2D();
    FVector Points[4]{};
    FVector ContactSum=FVector::ZeroVector;
    int Hits=0;
    for(int I=0;I<4;++I) {
        auto& Prev=LastPrint[I];
        const auto& Wheel=Drive->GetWheelState(I);
        if(!Wheel.bInContact || Up.Z<.68 || FVector::DistSquared(Wheel.ContactPoint,Origin)>FMath::Square(350.)) {
            Prev.Time=-10.;
            continue;
        }
        const FVector P=Wheel.ContactPoint+FVector(0,0,1.9);
        Points[I]=P;
        ContactSum+=P;
        ++Hits;
        if(FVector::DotProduct(P-Origin,Forward)>0.) continue;
        const FVector Travel=P-Prev.Center;
        const double Distance=Travel.Size();
        if(Distance<24. && Now-Prev.Time<.17) continue;
        const bool Streak=Drive->GetHandbrakeInput() || Wheel.bIsSkidding;
        const float Base=Climate==1?.31f : (Climate==2 || Climate==7) ? .048f : .205f;
        const FTrackEdge Here{P,Right*16.,Now};
        if(Speed>120.f && Distance>=10. && Distance<310. && Now-Prev.Time<.17 &&
           FMath::Abs(Travel.Z)<.65*Distance && FVector::DotProduct(Prev.Across,Right)>9.) {
            const float Ink=FMath::Min(.56f,Base+(Streak?.29f:Wheel.bIsSlipping?.11f:0.f));
            const FTrackStamp Stamp{Here,Prev,Ink};
            if(Tracks.Num()<Count) Tracks.Add(Stamp);
            else {Tracks[TrackCursor]=Stamp;TrackCursor=(TrackCursor+1)%Count;}
            ++TrailSegments;
        }
        Prev=Here;
    }
    constexpr int MaxVerts=5*Foot+Count*2*N;
    TrackVerts.SetNumUninitialized(MaxVerts);
    TrackColors.SetNumUninitialized(MaxVerts);
    int Out=0;
    auto Vertex=[&](FVector P,float Alpha){
        TrackVerts[Out]=P;
        TrackColors[Out++]=FColor(3,4,5,FMath::RoundToInt(255.f*Alpha));
    };
    for(int I=0;I<=4;++I) {
        const bool Body=I==4;
        const bool Draw=Body?Hits==4:!Points[I].IsNearlyZero();
        const FVector P=Draw?(Body?ContactSum*.25:Points[I]):Origin;
        Vertex(P,Draw?(Body?.52f:.69f):0.f);
        for(int J=0;J<Steps;++J) {
            const double A=2.*PI*J/Steps;
            Vertex(Draw?P+Forward*(FMath::Cos(A)*(Body?208.:53.))+Right*(FMath::Sin(A)*(Body?124.:34.)):P,0.f);
        }
    }
    for(const auto& Strip:Tracks) {
        const double Age=Now-Strip.Front.Time;
        if(Age>=6.) continue;
        const float Alpha=Strip.Density*(1.-FMath::SmoothStep(3.,6.,Age));
        for(const auto* Edge:{&Strip.Back,&Strip.Front})
            for(int I=0;I<N;++I) Vertex(Edge->Center+Edge->Across*Width[I],Alpha*Weight[I]);
    }
    while(Out<MaxVerts) Vertex(Origin,0.f);
    if(Tread->GetNumSections()==0) {
        TArray<int32> Tri;
        Tri.Reserve(15*Steps+6*Count*(N-1));
        for(int I=0;I<5;++I)
            for(int J=0;J<Steps;++J) Tri.Append({I*Foot,I*Foot+1+J,I*Foot+1+(J+1)%Steps});
        for(int I=0;I<Count;++I) for(int J=0;J<N-1;++J) {
            const int A=5*Foot+I*N*2+J;
            Tri.Append({A,A+1,A+N,A+N,A+1,A+N+1});
        }
        Tread->CreateMeshSection(0,TrackVerts,Tri,{}, {},TrackColors,{},false);
    } else Tread->UpdateMeshSection(0,TrackVerts,{}, {},TrackColors,{});
}
