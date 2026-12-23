#include "CircuitField.h"
#include "ProceduralMeshComponent.h"
#include "CircuitImpactCamera.h"
#include "CircuitHUD.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundAttenuation.h"

void UCircuitImpactCamera::Kick(float Strength,float Side)
{
    const auto* Driver=CameraOwner?Cast<ACircuitDriver>(CameraOwner->GetOwningPlayerController()):nullptr;
    const float Scale=Driver?Driver->ImpactScale():1.f;
    if(Scale==0){Power=0;return;}
    Power=FMath::Max(Strength*Scale,Power*FMath::Exp(-11.f*Age));
    Age=0; Direction=Side;
}
bool UCircuitImpactCamera::ModifyCamera(float Dt,FMinimalViewInfo& View)
{
    if(Power<=0) return false;
    Age+=Dt;
    const float Amp=Power*FMath::Exp(-11.f*Age);
    if(Amp<.009f){Power=0;return false;}
    View.Rotation.Pitch+=Amp*FMath::Sin(Age*49)*2.2f;
    View.Rotation.Roll+=Direction*Amp*FMath::Sin(Age*39)*2.8f;
    View.Location+=View.Rotation.Vector()*(-7.f*Amp);
    return false;
}

void ACircuitField::PlayImpactSound(USoundBase* Cue,FVector P,float Gain,float Pitch)
{
    if(!Cue || GetNetMode()==NM_DedicatedServer) return;
    UGameplayStatics::PlaySoundAtLocation(this,Cue,P,FRotator::ZeroRotator,Gain,Pitch,0.f,ShotAttenuation);
}
void ACircuitField::EngineSmoke(FVector Source,FVector Velocity,bool Critical)
{
    if(!NearViewer(Source)) return;
    const FVector Drift=Velocity*.22+FVector(18,8,Critical?155:102);
    AddCloud(Source,Drift,Critical?FColor(37,35,35):FColor(110,109,106),
        Critical?68:48,Critical?.84f:.52f,Critical?1.15f:.82f);
}
void ACircuitField::Smoulder(FVector Point,float Strength)
{
    // Cosmetic and local. Keeps a wreck burning for as long as its shot is on screen.
    const FVector Base=Point+FVector(FMath::FRandRange(-62.,62.),FMath::FRandRange(-46.,46.),96.);
    AddCloud(Base+FMath::VRand()*34.,FVector(16,9,265),FColor(255,84,10),FMath::FRandRange(66.f,104.f)*Strength,1.f,FMath::FRandRange(.55f,.85f),true);
    // Firelight on the ground and the frame, flickering with the flames.
    if(BlastLights.Num() && LightLife[0]<=.12f) {
        LightLife[0]=.12f;
        BlastLights[0]->SetWorldLocation(Base+FVector(0,0,70));
        BlastLights[0]->SetVisibility(true);
        BlastLights[0]->SetIntensity(FMath::FRandRange(15000.f,24000.f)*Strength);
    }
    if(FMath::RandBool())
        AddCloud(Base+FVector(0,0,150),FVector(46,22,265),FColor(38,34,33),FMath::FRandRange(96.f,142.f)*Strength,.72f,1.5f);
    if(FMath::RandRange(0,5)==0) ThrowEmbers(Base,FVector::UpVector,2,390);
}
void ACircuitField::BurnWreck(const FTransform& Chassis,float Age)
{
    constexpr int32 Tongues=17,Rings=7,Sides=7;
    // Height profile and colour of one tongue, from a pale root to a dark red tip.
    static constexpr float Profile[Rings]={.62f,1.f,.93f,.72f,.46f,.22f,0.f};
    static const FColor Band[Rings]={{255,206,104,120},{255,182,66,185},{255,140,34,170},{255,98,18,132},{246,62,10,88},{205,38,6,40},{120,20,4,0}};
    const bool Create=WreckFire==nullptr;
    if(Create) {
        WreckFire=NewObject<UProceduralMeshComponent>(this);
        WreckFire->SetupAttachment(GetRootComponent());
        WreckFire->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        WreckFire->SetGenerateOverlapEvents(false);
        WreckFire->SetCastShadow(false);
        WreckFire->SetCanEverAffectNavigation(false);
        WreckFire->SetUsingAbsoluteLocation(true);
        WreckFire->SetUsingAbsoluteRotation(true);
        WreckFire->SetMaterial(0,Boundary->GetMaterial(0));
        WreckFire->RegisterComponent();
    }
    TArray<FVector> Points;
    TArray<FColor> Colors;
    Points.Reserve(Tongues*Rings*Sides);
    Colors.Reserve(Tongues*Rings*Sides);
    const float Growth=FMath::SmoothStep(0.f,.45f,Age);
    for(int32 I=0;I<Tongues;++I) {
        // A fixed scatter, densest over the engine bay behind the seats.
        const float A=FMath::Frac(I*.6180f+.13f),B=FMath::Frac(I*.7549f+.37f),C=FMath::Frac(I*.5698f+.71f);
        const FVector Root=Chassis.TransformPositionNoScale(FVector(FMath::Lerp(-150.f,45.f,A*A*.55f+A*.45f),FMath::Lerp(-46.f,46.f,B),FMath::Lerp(38.f,92.f,C)));
        const float Beat=Age*(5.4f+3.1f*C)+I*2.39f;
        const float Height=Growth*FMath::Lerp(74.f,168.f,B)*(.72f+.28f*FMath::Sin(Beat)+.12f*FMath::Sin(Beat*2.7f));
        const float Width=Growth*FMath::Lerp(13.f,25.f,A);
        for(int32 Row=0;Row<Rings;++Row) {
            const float T=float(Row)/(Rings-1);
            const FVector Center=Root+FVector(T*T*(22.f+15.f*FMath::Sin(Beat*1.3f-T*4.f)),T*T*(9.f+17.f*FMath::Sin(Beat*.9f-T*3.6f)),T*Height);
            for(int32 S=0;S<Sides;++S) {
                const float Angle=(2.f*PI/Sides)*S;
                const float R=Width*Profile[Row]*(1.f+.24f*FMath::Sin(Beat*1.7f+Angle*2.f-T*5.f));
                Points.Add(Center+FVector(R*FMath::Cos(Angle),R*FMath::Sin(Angle),0));
                Colors.Add(Band[Row]);
            }
        }
    }
    if(Create) {
        TArray<int32> Triangles;
        for(int32 I=0;I<Tongues;++I) for(int32 Row=0;Row<Rings-1;++Row) for(int32 S=0;S<Sides;++S) {
            const int32 Base=(I*Rings+Row)*Sides,P=Base+S,Q=Base+(S+1)%Sides;
            Triangles.Append({P,Q,P+Sides,Q,Q+Sides,P+Sides});
        }
        WreckFire->CreateMeshSection(0,Points,Triangles,{},{},Colors,{},false);
    } else WreckFire->UpdateMeshSection(0,Points,{},{},Colors,{});
    WreckFire->SetVisibility(true);
}
void ACircuitField::QuenchWreck()
{
    if(WreckFire) WreckFire->SetVisibility(false);
}
void ACircuitField::ThrowEmbers(FVector P,FVector N,int32 Count,float Speed)
{
    for(int I=0;I<Count && Flying.Num()<100;++I)
    {
        FVector V=FMath::VRandCone(N,1.4f)*Speed*FMath::FRandRange(.45f,1.05f);
        V.Z+=Speed*.25;
        Flying.Add({P,V,0,FMath::FRandRange(.25f,.68f),FMath::FRandRange(1.5f,3.5f)});
        Embers->AddInstance(FTransform(V.Rotation(),P,FVector(.12,.02,.02)));
    }
}
void ACircuitField::CrashImpact_Implementation(FVector_NetQuantize Point,FVector_NetQuantizeNormal Normal,float Strength,AActor* First,AActor* Second,bool Tree,bool Rock)
{
    if(!NearViewer(Point)) return;
    ++SeenCrashes;
    const bool Ram=Second!=nullptr;
    USoundBase* Impact=Strength<.23f && !Tree && !Rock ? TapCue.Get() : Ram ? RamCue.Get() : WallCue.Get();
    PlayImpactSound(Impact,Point,.18f+.67f*Strength,(Tree?.93f:1.12f)-.28f*Strength);
    if(Rock) ScatterStone(Point,Normal,Strength);
    else if(!Tree && Strength>.23f)
    {
        ThrowEmbers(Point,Normal,Ram?3+int(Strength*10):2+int(Strength*6),210+Strength*470);
        AddCloud(Point,Normal*85.+FVector(0,0,75),Ram?FColor(100,91,79):FColor(144,131,112),40+62*Strength,.63f,.64f);
    }
    auto* PC=GetWorld()->GetFirstPlayerController();
    if(PC && PC->PlayerCameraManager && (PC->GetViewTarget()==First || (Second && PC->GetViewTarget()==Second)))
    {
        auto* Manager=PC->PlayerCameraManager.Get();
        auto* Mod=Cast<UCircuitImpactCamera>(Manager->FindCameraModifierByClass(UCircuitImpactCamera::StaticClass()));
        if(!Mod) Mod=Cast<UCircuitImpactCamera>(Manager->AddNewCameraModifier(UCircuitImpactCamera::StaticClass()));
        const FVector Right=FRotationMatrix(Manager->GetCameraRotation()).GetScaledAxis(EAxis::Y);
        const float Side=FVector::DotProduct(Right,PC->GetViewTarget()==First?FVector(Normal):-FVector(Normal));
        if(Mod) Mod->Kick(Strength,Side);
    }
}
void ACircuitField::Burst_Implementation(FVector_NetQuantize Point,bool Wreck)
{
    if(!NearViewer(Point)) return;
    if(Wreck) ++SeenWrecks;
    UGameplayStatics::PlaySoundAtLocation(this,WreckCue,Point,FRotator::ZeroRotator,
        Wreck?1.f:.78f,FMath::FRandRange(.94f,1.04f)*(Wreck?1.f:1.20f),0,ShotAttenuation);
    if(Wreck && WreckTires->GetStaticMesh() && TornWheels.Num()<8)
    {
        const FVector Side=FMath::VRand().GetSafeNormal2D();
        const FVector Start=Point+Side*65.+FVector(0,0,45);
        TornWheels.Add({Start,Side*520.+FVector(0,0,485),Side.Rotation(),FMath::FRandRange(380.f,610.f),0});
        WreckTires->AddInstance(FTransform(Side.Rotation(),Start));
    }
    const float Scale=Wreck?1.0f:.64f;
    int Slot=0;
    for(int I=1;I<BlastLights.Num();++I) if(LightLife[I]<LightLife[Slot]) Slot=I;
    LightLife[Slot]=Scale*.25f;
    BlastLights[Slot]->SetWorldLocation(Point+FVector(0,0,48));
    BlastLights[Slot]->SetVisibility(true);
    BlastLights[Slot]->SetIntensity(68000.f*Scale);
    ThrowEmbers(Point,FVector::UpVector,Wreck?27:13,Scale*940);
    for(int I=0;I<(Wreck?10:6);++I)
    {
        FVector Out=FMath::VRand(); Out.Z=FMath::Abs(Out.Z);
        AddCloud(Point+Out*(54*Scale),Out*(210*Scale)+FVector(0,0,116),
            I%3?FColor(255,73,6):FColor(255,187,63),Scale*FMath::FRandRange(125.f,189.f),1.f,.7f+I*.048f,true);
    }
    for(int I=0;I<(Wreck?7:3);++I)
        AddCloud(Point+FMath::VRand()*50.,FMath::VRand()*69.+FVector(0,0,206),
            FColor(55,51,47),Scale*(139+I*8),.89f,1.55f+I*.11f);
}
void ACircuitField::TickBlast(float Dt)
{
    for(int I=TornWheels.Num()-1;I>=0;--I)
    {
        auto& Wheel=TornWheels[I]; Wheel.Age+=Dt;
        if(Wheel.Age>=2.6f){WreckTires->RemoveInstance(I);TornWheels.RemoveAtSwap(I,EAllowShrinking::No);continue;}
        Wheel.Velocity.Z-=980*Dt;
        const FVector Next=Wheel.Position+Wheel.Velocity*Dt;
        FHitResult GroundHit;
        if(GetWorld()->SweepSingleByObjectType(GroundHit,Wheel.Position,Next,FQuat::Identity,
            FCollisionObjectQueryParams(ECC_WorldStatic),FCollisionShape::MakeSphere(34)))
        {
            Wheel.Position=GroundHit.Location+GroundHit.Normal*1.5;
            const double IntoSurface=FVector::DotProduct(Wheel.Velocity,GroundHit.Normal);
            if(IntoSurface<0) Wheel.Velocity=(Wheel.Velocity-1.36*IntoSurface*GroundHit.Normal)*.77;
            Wheel.Spin*=.94f;
        }
        else Wheel.Position=Next;
        Wheel.Rotation.Pitch+=Wheel.Spin*Dt;
        Wheel.Rotation.Roll+=Wheel.Spin*.32f*Dt;
        const float Size=FMath::Min(1.f,(2.6f-Wheel.Age)/.35f);
        const FVector Pivot=WreckTires->GetStaticMesh()->GetBounds().Origin;
        WreckTires->UpdateInstanceTransform(I,FTransform(Wheel.Rotation,Wheel.Position-Wheel.Rotation.RotateVector(Pivot*Size),FVector(Size)),false,false);
    }
    for(int I=0;I<BlastLights.Num();++I)
    {
        if(LightLife[I]<=0) continue;
        LightLife[I]=FMath::Max(0.f,LightLife[I]-Dt);
        BlastLights[I]->SetIntensity(68000.f*FMath::Square(4.f*LightLife[I]));
        if(LightLife[I]<=0) BlastLights[I]->SetVisibility(false);
    }
    for(int I=Flying.Num()-1;I>=0;--I)
    {
        auto& F=Flying[I]; F.Age+=Dt;
        if(F.Age>=F.Life){Embers->RemoveInstance(I);Flying.RemoveAtSwap(I,EAllowShrinking::No);continue;}
        const FVector V=F.Velocity-FVector(0,0,980*F.Age);
        const FVector P=F.Start+F.Velocity*F.Age-FVector(0,0,490*F.Age*F.Age);
        const float Width=F.Width*(1.f-.65f*F.Age/F.Life);
        Embers->UpdateInstanceTransform(I,FTransform(V.Rotation(),P,FVector(V.Size()*.0004,Width*.01,Width*.01)),false,false);
    }
}
