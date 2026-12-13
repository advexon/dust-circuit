#include "CircuitTimber.h"
#include "CircuitField.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "Net/UnrealNetwork.h"
#include "PhysicsEngine/BodySetup.h"
#include "ProceduralMeshComponent.h"
#include "WheeledVehiclePawn.h"

namespace CircuitWood
{
    constexpr float SnapSpeed=1450.f; // Normal impact speed, cm/s.

    bool Standing(UStaticMeshComponent* Part,int32 Index,FTransform& Pose)
    {
        if(!IsValid(Part) || !Part->GetStaticMesh() || !Part->IsCollisionEnabled()) return false;
        if(auto* Plants=Cast<UInstancedStaticMeshComponent>(Part))
            return Plants->GetInstanceTransform(Index,Pose,true) && !Pose.GetScale3D().IsNearlyZero();
        Pose=Part->GetComponentTransform();
        return Index==INDEX_NONE && Part->IsVisible();
    }

    float Radius(UStaticMeshComponent* Part,const FTransform& Pose)
    {
        const auto* Body=Part->GetStaticMesh()->GetBodySetup();
        // Only fitted trunks have a known wood diameter. Keep legacy scenery solid.
        if(!Body || Body->AggGeom.SphylElems.Num()!=1) return MAX_flt;
        const FVector S=Pose.GetScale3D().GetAbs();
        return Body->AggGeom.SphylElems[0].Radius*FMath::Max(S.X,S.Y);
    }

    float Height(UStaticMeshComponent* Part,const FTransform& Pose)
    {
        return Part->GetStaticMesh()->GetBoundingBox().GetSize().Z*FMath::Abs(Pose.GetScale3D().Z);
    }

    double Time(UWorld* World)
    {
        const auto* State=World->GetGameState();
        return State?State->GetServerWorldTimeSeconds():World->GetTimeSeconds();
    }
}

ACircuitTimber::ACircuitTimber()
{
    bReplicates=true;
    bAlwaysRelevant=true;
    SetNetUpdateFrequency(2.f);
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.bStartWithTickEnabled=false;
    Stump=CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("SplitBase"));
    SetRootComponent(Stump);
    Stump->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Stump->SetCanEverAffectNavigation(false);
    Stump->SetGenerateOverlapEvents(false);
    Stump->SetCullDistance(6000.f);
}

void ACircuitTimber::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME_CONDITION(ACircuitTimber,Fall,COND_InitialOnly);
}

int32 ACircuitTimber::ResolveTree(UPrimitiveComponent* Part,int32 Index,FVector Point)
{
    auto* Plants=Cast<UInstancedStaticMeshComponent>(Part);
    if(!Plants) return INDEX_NONE;
    FTransform Pose;
    if(Plants->GetInstanceTransform(Index,Pose,true) && FVector::DistSquared2D(Point,Pose.GetLocation())<FMath::Square(155.))
        return Index;
    // Some Chaos contacts have no item ID. Never clear a whole cluster.
    double Best=FMath::Square(155.);
    int32 Found=INDEX_NONE;
    for(int32 Candidate:Plants->GetInstancesOverlappingSphere(Point,170,true))
    {
        if(!CircuitWood::Standing(Plants,Candidate,Pose)) continue;
        const double D=FVector::DistSquared2D(Point,Pose.GetLocation());
        if(D<Best) { Best=D; Found=Candidate; }
    }
    return Found;
}

bool ACircuitTimber::IsSmall(UPrimitiveComponent* Part,int32 Index)
{
    FTransform Pose;
    auto* Mesh=Cast<UStaticMeshComponent>(Part);
    return CircuitWood::Standing(Mesh,Index,Pose) && CircuitWood::Radius(Mesh,Pose)<=17.5f &&
        CircuitWood::Height(Mesh,Pose)<=810.f;
}

bool ACircuitTimber::TryBreak(UPrimitiveComponent* Part,int32 Index,FVector Point,FVector Approach,float Closing,
    AWheeledVehiclePawn* Car,ACircuitField* Field)
{
    FTransform Pose;
    auto* Mesh=Cast<UStaticMeshComponent>(Part);
    if(!Field || !Field->HasAuthority() || !Car || !CircuitWood::Standing(Mesh,Index,Pose)) return false;
    const FVector Direction=Approach.GetSafeNormal2D();
    const float Strength=FMath::Clamp(Closing/2400.f,.05f,1.f);
    if(Closing<CircuitWood::SnapSpeed || Direction.IsNearlyZero() || !IsSmall(Mesh,Index))
    {
        Field->TreeImpact(Point,Direction,Strength,CircuitWood::Height(Mesh,Pose),false,Mesh->GetStaticMesh());
        return false;
    }
    FActorSpawnParameters Spawn;
    Spawn.Owner=Field;
    Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Tree=Field->GetWorld()->SpawnActor<ACircuitTimber>(Pose.GetLocation(),FRotator::ZeroRotator,Spawn);
    if(!Tree) return false;
    Tree->Fall.Source=Mesh;
    Tree->Fall.Index=Index;
    Tree->Fall.Point=Point;
    Tree->Fall.Travel=Direction;
    const FVector Right=FVector::CrossProduct(FVector::UpVector,Direction);
    const double Offset=FVector::DotProduct(Pose.GetLocation()-Car->GetActorLocation(),Right);
    Tree->Fall.Side=FMath::Abs(Offset)<4. ? (Index%2 ? 1 : -1) : (Offset>0. ? 1 : -1);
    Tree->Fall.Strength=Strength;
    Tree->Fall.Time=CircuitWood::Time(Field->GetWorld());
    if(!Tree->Fell(Field)) { Tree->Destroy(); return false; }
    Tree->ForceNetUpdate();

    // Chaos resolved a rigid obstacle. Restore only a fraction of the lost
    // forward momentum, retaining a little deflection without adding lift.
    const float Carry=FMath::Lerp(.83f,.67f,FMath::Square(CircuitWood::Radius(Mesh,Pose)/17.5f));
    auto* Body=Car->GetMesh();
    const FVector After=Body->GetPhysicsLinearVelocity();
    const float Forward=FVector::DotProduct(After,Direction);
    const float Target=Approach.Size2D()*Carry;
    if(Forward<Target)
    {
        FVector Residual=(After-Direction*Forward)*.32;
        Residual.Z=FMath::Clamp(After.Z,-240.,160.);
        Body->SetPhysicsLinearVelocity(Direction*Target+Residual);
        Body->SetPhysicsAngularVelocityInRadians(Body->GetPhysicsAngularVelocityInRadians()*.36);
    }
    return true;
}

void ACircuitTimber::OnRep_Fall()
{
    if(!Applied && Fall.Source)
        Fell(Cast<ACircuitField>(GetOwner()));
}

bool ACircuitTimber::Fell(ACircuitField* Field)
{
    auto* Part=Fall.Source.Get();
    if(!CircuitWood::Standing(Part,Fall.Index,Upright)) return false;
    if(auto* Plants=Cast<UInstancedStaticMeshComponent>(Part))
    {
        // Scale in place: UE removes this body's physics shape, retains all
        // other instance IDs and can reuse the existing HISM cluster tree.
        FTransform Gone=Upright;
        Gone.SetScale3D(FVector::ZeroVector);
        if(!Plants->UpdateInstanceTransform(Fall.Index,Gone,true,true,true)) return false;
    }
    else
    {
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetVisibility(false);
    }
    Applied=true;
    if(GetNetMode()==NM_DedicatedServer) return true;

    SetActorLocation(Upright.GetLocation());
    MakeStump(CircuitWood::Radius(Part,Upright));
    Age=FMath::Max(0.,CircuitWood::Time(GetWorld())-Fall.Time);
    if(Age>=8.f) return true; // Join in progress, no replay of old hits.
    const float H=CircuitWood::Height(Part,Upright);
    if(Field && Age<.65f) Field->TreeImpact(Fall.Point,Fall.Travel,Fall.Strength,H,true,Part->GetStaticMesh());
    Crown=NewObject<UStaticMeshComponent>(this);
    Crown->SetMobility(EComponentMobility::Movable);
    Crown->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Crown->SetCanEverAffectNavigation(false);
    Crown->SetGenerateOverlapEvents(false);
    Crown->SetStaticMesh(Part->GetStaticMesh());
    for(int32 I=0;I<Part->GetNumMaterials();++I) Crown->SetMaterial(I,Part->GetMaterial(I));
    Crown->SetupAttachment(Stump);
    Crown->SetWorldTransform(Upright);
    Crown->SetCullDistance(15500.f);
    Crown->RegisterComponent();
    // A severed trunk slides off the struck side of the guard. A centred
    // impact uses a stable side so remote cars see the same fall.
    const FVector Out=FVector::CrossProduct(FVector::UpVector,Fall.Travel).GetSafeNormal()*Fall.Side;
    const FVector Toward=(Fall.Travel+Out*.63).GetSafeNormal();
    Axis=FVector::CrossProduct(FVector::UpVector,Toward).GetSafeNormal();
    Throw=Fall.Travel*(176.+95.*Fall.Strength)+Out*(155.+55.*Fall.Strength);
    Duration=FMath::Clamp(.031f*FMath::Sqrt(H)-.18f*Fall.Strength,.44f,.8f);
    // Sample both ends of the fallen trunk on the local grade.
    const auto Ground=[this,Part](FVector XY,double Fallback) {
        const FVector Up(0,0,480);
        FHitResult Floor;
        if(GetWorld()->LineTraceSingleByObjectType(Floor,XY+Up,XY-Up,FCollisionObjectQueryParams(ECC_WorldStatic),
            FCollisionQueryParams(SCENE_QUERY_STAT(TimberGround),true,Part->GetOwner())))
            return Floor.ImpactPoint.Z;
        return Fallback;
    };
    const FVector Base=GetActorLocation()+Throw;
    const double Soil=Ground(Base,Base.Z+18.);
    Throw.Z=Soil-Base.Z-5.;
    const float Grade=FMath::Clamp(float((Ground(Base+Toward*(H*.72),Soil)-Soil)/(H*.72)),-.5f,.5f);
    RestAngle=1.48f-FMath::Atan(Grade)+Upright.GetUnitAxis(EAxis::Z).Dot(-Toward);
    SetActorTickEnabled(true);
    return true;
}

bool ACircuitTimber::CrownDrawn() const
{
    return Crown && Crown->GetSceneProxy() && Crown->GetLastRenderTimeOnScreen()>0.f;
}

void ACircuitTimber::Tick(float Dt)
{
    Super::Tick(Dt);
    Age+=Dt;
    if(Age>=8.f)
    {
        Crown->DestroyComponent();
        Crown=nullptr;
        SetActorTickEnabled(false);
        if(HasAuthority() && GetNetMode()!=NM_Standalone) SetNetDormancy(DORM_DormantAll);
        return;
    }
    const float T=FMath::Min(1.f,Age/Duration);
    const float Landed=FMath::Max(0.f,Age-Duration);
    const float Bounce=.115f*FMath::Abs(FMath::Sin(13.f*Landed))*FMath::Exp(-6.f*Landed);
    const float Angle=RestAngle*(.83f*T+.17f*T*T)-Bounce;
    const FQuat Tilt(Axis,Angle);
    // Rotate about the split, kick away, then sink discarded branches gradually.
    const FVector Pivot(0,0,40);
    const float Sink=FMath::SmoothStep(5.f,8.f,Age);
    const float Slide=1.f-FMath::Pow(1.f-T,3.f);
    const float Lift=490.f*Duration*Duration*T*(1.f-T);
    const FVector Shift=Pivot-Tilt.RotateVector(Pivot)+Throw*Slide+FVector(0,0,Lift-Sink*370.);
    Crown->SetWorldLocationAndRotation(Upright.GetLocation()+Shift,Tilt*Upright.GetRotation());
}

void ACircuitTimber::MakeStump(float Width)
{
    // Reuse each species' bark UV strip. Irregular inner points expose a
    // fractured rim instead of a clean, flat saw cut.
    constexpr int32 N=13;
    FRandomStream RNG(Fall.Index+371);
    TArray<FVector> V,Normals;
    TArray<int32> Tri;
    TArray<FVector2D> UV;
    TArray<FColor> Color;
    for(int32 I=0;I<N;++I)
    {
        const float U=float(I)/N;
        const FVector Side=FRotator(0,360.*U,0).Vector();
        const float R=Width*RNG.FRandRange(.85f,1.06f);
        const float Tip=RNG.FRandRange(32.f,47.f)+(I%3==0?14.f:0.f);
        V.Add(Side*(R*1.35)-FVector(0,0,15));
        V.Add(Side*R+FVector(0,0,Tip));
        V.Add(Side*(R*.62)+FVector(0,0,32));
        Normals.Append({Side,Side,FVector::UpVector});
        UV.Append({FVector2D(-5+U,.85),FVector2D(-5+U,.17),FVector2D(-2+U,.2)});
        Color.Append({FColor(110,100,96,0),FColor(238,220,204,0),FColor(250,193,146,0)});
        const int32 A=I*3,B=((I+1)%N)*3;
        Tri.Append({A,A+1,B,B,A+1,B+1,A+1,A+2,B+1,B+1,A+2,B+2});
        if(I>0 && I<N-1) Tri.Append({2,B+2,A+2});
    }
    Stump->CreateMeshSection(0,V,Tri,Normals,UV,Color,{},false);
    Stump->SetMaterial(0,Fall.Source->GetMaterial(0));
}
