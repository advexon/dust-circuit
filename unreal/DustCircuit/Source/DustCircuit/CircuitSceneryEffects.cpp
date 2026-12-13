#include "CircuitField.h"
#include "Engine/StaticMesh.h"
#include "ProceduralMeshComponent.h"
#include "Sound/SoundBase.h"

namespace
{
constexpr int32 MaxLoose=100, MaxSprays=16;
enum ECanopy : uint8 { AspenTree, AcaciaTree, FirTree, SnowTree };

FRotator Tumble(FRandomStream& R,float Speed)
{
    return FRotator(R.FRandRange(-Speed,Speed),R.FRandRange(-Speed,Speed),R.FRandRange(-Speed,Speed));
}
}

void ACircuitField::TreeImpact(FVector Point,FVector Direction,float Severity,float Height,bool Broken,const UStaticMesh* SourceTreeMesh)
{
    const FString Name=SourceTreeMesh?SourceTreeMesh->GetName():FString();
    const uint8 Species=Name.Contains(TEXT("Acacia"))?AcaciaTree:Name.Contains(TEXT("Aspen"))?AspenTree:
        Name.Contains(TEXT("Snow"))?SnowTree:FirTree;
    // Broken trees already carry the event to every viewer. Only an ordinary
    // impact needs a separate, transient notification for the other drivers.
    if(Broken) ScatterTree(Point,Direction,Severity,Height,true,Species);
    else Rustle(Point,Direction,Severity,Height,Species);
}

void ACircuitField::Rustle_Implementation(FVector_NetQuantize Point,FVector_NetQuantizeNormal Direction,float Severity,float Height,uint8 Species)
{
    ScatterTree(Point,Direction,Severity,Height,false,Species);
}

void ACircuitField::ImpactDust(FVector Point,FVector Direction,float Severity,bool Broken)
{
    const FColor Soil=Climate==1?FColor(210,224,235):Climate==0?FColor(172,119,68):
        Climate==3?FColor(93,81,76):FColor(146,129,102);
    const int32 Before=Clouds.Num();
    const int32 Count=Broken?11:2+int(Severity*4);
    for(int32 I=0;I<Count;++I)
    {
        const FVector Out=Direction.RotateAngleAxis((I-Count*.5f)*226.f/Count,FVector::UpVector);
        const FVector Drift=Out*(75+130*Severity)+Direction*65+FVector(0,0,64+(I%3)*43);
        AddCloud(Point+Out*(12+I*6)-FVector(0,0,24),Drift,Soil,56+Severity*(I%2?112:72),
            .25f+.57f*Severity,.65f+.42f*Severity+.044f*I);
    }
    RenderedImpactClouds+=Clouds.Num()-Before;
}

void ACircuitField::ScatterTree(FVector Point,FVector Direction,float Severity,float Height,bool Broken,uint8 Species)
{
    if(!NearViewer(Point)) return;
    if(Broken) PlayImpactSound(CrateCue,Point,.78f,.75f);
    const bool Pine=Species>=FirTree;
    const bool Snow=Species==SnowTree;
    const bool Dry=Species==AcaciaTree;
    FRandomStream R(GetTypeHash(Point));
    const FVector Up=FVector::UpVector;
    const FVector Travel=Direction.GetSafeNormal2D(UE_SMALL_NUMBER,FVector::ForwardVector);
    ImpactDust(Point,Travel,Severity,Broken);
    const float Power=Broken?.72f+.28f*Severity:.23f+.57f*Severity;
    const int32 Quality=FMath::Clamp(ClimateQuality,0,2);
    const int32 ChipsCount=Broken?16+3*Quality:int(5*Severity);
    for(int32 I=0;I<ChipsCount && Loose.Pieces.Num()<MaxLoose;++I)
    {
        const FVector Out=Travel.RotateAngleAxis(R.FRandRange(-144.f,144.f),Up);
        const FVector Speed=(Out*R.FRandRange(230.f,680.f)+Travel*260+Up*R.FRandRange(212.f,625.f))*Power;
        const float Length=R.FRandRange(5.f,17.f)*Power;
        const FColor Tint=I%3==0?FColor(43,22,10):I%3==1?FColor(164,97,43):FColor(102,50,22);
        Loose.Pieces.Add({Point+Out*18,Speed,FVector(Length,Length*.23,Length*.26),Tumble(R,910),
            Tint,float(R.FRandRange(0,6)),0,float(R.FRandRange(.52f,.96f)),false,0});
        ++RenderedWood;
    }
    // Each flexible twig uses the same masked atlas cell as the original tree.
    // Individual leaves flutter independently after the branch has passed.
    const int32 Count=Broken?30+6*Quality:4+int(11*Severity);
    auto& Canopy=Pine?Evergreen:Broadleaf;
    const float Crown=FMath::Clamp(Height*(Dry?.58f:.34f),95.f,294.f);
    for(int32 I=0;I<Count;++I)
    {
        const bool Spray=I%4==0;
        auto& Batch=Spray?Canopy:Loose;
        if(Batch.Pieces.Num()>=(Spray?MaxSprays:MaxLoose)) continue;
        const FVector Out=Travel.RotateAngleAxis(I*137.5f,Up);
        const FVector Start=Point+Out*R.FRandRange(20.f,115.f)+Up*(Crown*R.FRandRange(.32f,1.f));
        const FVector Speed=Out*R.FRandRange(160.f,660.f)*Power+Travel*(520*Power)+Up*R.FRandRange(-137.f,256.f);
        const float Length=Spray?R.FRandRange(17.f,36.f):R.FRandRange(4.f,10.f);
        const FVector Size(Length,Length*(Pine?.34f:.68f),Length*.19f);
        const FColor Tint=Spray?FColor(243,243,234,0):Snow && I%2?FColor(148,169,181):
            Pine?FColor(21,41,14):Dry?I%3?FColor(73,68,14):FColor(138,94,21):
            I%3?FColor(57,92,11):FColor(112,131,18);
        const uint8 Tile=uint8((Dry||Snow?2:0)+R.RandRange(0,1));
        Batch.Pieces.Add({Start,Speed,Size,Tumble(R,Spray?360.f:515.f),Tint,float(R.FRandRange(0,6)),
            0,float(R.FRandRange(1.14f,2.08f)),true,Tile});
        ++RenderedLeaves;
        if(Snow && Spray)
            AddCloud(Start,Out*98-Up*85,FColor(211,225,238),74,.51f,.83f);
    }
}

void ACircuitField::ScatterStone(FVector Point,FVector Normal,float Severity)
{
    ImpactDust(Point,Normal,Severity,false);
    FRandomStream R(GetTypeHash(Point));
    for(int32 I=0;I<3+int(16*Severity) && Loose.Pieces.Num()<MaxLoose;++I)
    {
        const FVector Out=Normal.RotateAngleAxis(R.FRandRange(-83.f,83.f),FVector::UpVector);
        const FVector Speed=(Out*R.FRandRange(160.f,480.f)+FVector(0,0,R.FRandRange(141.f,538.f)))*(.34f+.66f*Severity);
        const float Size=R.FRandRange(2.f,9.f)*(.43f+.57f*Severity);
        const FColor Tint=Climate==0?FColor(113,64,33):I%2?FColor(53,49,43):FColor(99,91,76);
        Loose.Pieces.Add({Point+Out*17,Speed,FVector(Size,.68*Size,.93*Size),Tumble(R,779),
            Tint,float(R.FRandRange(0,6)),0,float(R.FRandRange(.45f,.82f)),false,0});
        ++RenderedStones;
    }
}

void ACircuitField::TickFragments(float Dt)
{
    auto Update=[&](FFragmentBatch& Batch,int32 Section,int32 Limit)
    {
        if(Batch.Pieces.IsEmpty()) return;
        for(auto& Piece:Batch.Pieces) Piece.Age+=Dt;
        Batch.Pieces.RemoveAllSwap([](const FFragment& P){return P.Age>=P.Life;},EAllowShrinking::No);
        if(Batch.Pieces.IsEmpty()) { Debris->SetMeshSectionVisible(Section,false); return; }
        auto& V=Batch.Positions;
        const bool First=V.IsEmpty();
        if(First)
        {
            V.SetNumUninitialized(6*Limit);
            Batch.Normals.Init(FVector::UpVector,6*Limit);
            Batch.Colors.SetNumZeroed(6*Limit);
            Batch.UV.SetNumZeroed(6*Limit);
        }
        int32 Index=0;
        for(const auto& Piece:Batch.Pieces)
        {
            const float T=Piece.Age;
            FVector Center;
            FRotator Spin=Piece.Spin*T;
            Spin.Yaw+=Piece.Phase*57.f;
            if(Piece.Flutters)
            {
                // Drag rapidly bleeds off launch speed. Leaves approach a slow
                // terminal fall and rock around the central vein in the wake.
                const float Drag=(1.f-FMath::Exp(-2.6f*T))/2.6f;
                const float Wave=FMath::Sin(T*9.f+Piece.Phase);
                Center=Piece.Start+Piece.Velocity*Drag+FVector(38*T,Wave*23,(Drag-T)*172);
                Spin.Roll+=Wave*48.f;
                Spin.Pitch+=Piece.Phase*42.f;
            }
            else Center=Piece.Start+Piece.Velocity*T-FVector(0,0,490*T*T);
            const float Scale=FMath::SmoothStep(0.f,.23f,Piece.Life-T);
            const FRotationMatrix Basis(Spin);
            const FVector X=Basis.GetScaledAxis(EAxis::X)*(Piece.Size.X*Scale);
            const FVector Y=Basis.GetScaledAxis(EAxis::Y)*(Piece.Size.Y*Scale);
            const FVector Normal=Basis.GetScaledAxis(EAxis::Z);
            const FVector Z=Normal*(Piece.Size.Z*Scale);
            const FVector End=Section?X:X*.32;
            V[Index]=Center-X;
            V[Index+1]=Center+X;
            V[Index+2]=Center-End+Y-Z;
            V[Index+3]=Center+End+Y-Z;
            V[Index+4]=Center-End-Y-Z;
            V[Index+5]=Center+End-Y-Z;
            for(int32 J=0;J<6;++J)
            {
                Batch.Normals[Index+J]=J<2?Normal:
                    (Normal+Basis.GetScaledAxis(EAxis::Y)*(J<4?.46:-.46)).GetSafeNormal();
                Batch.Colors[Index+J]=Piece.Color;
                if(Section)
                {
                    const double U=J%2?.99:.01, W=J<2?.5:J<4?.01:.99;
                    const FVector2D Tile(Piece.Tile%2,Piece.Tile/2);
                    Batch.UV[Index+J]=(Tile+(Section==1?FVector2D(W,1.-U):FVector2D(U,W)))*.5;
                }
            }
            Index+=6;
        }
        // Collapse unused slots. One buffered section per material handles all
        // active collisions without spawning actors or enabling fragment physics.
        for(;Index<V.Num();++Index) V[Index]=V[0];
        if(First)
        {
            TArray<int32> Triangles;
            Triangles.Reserve(12*Limit);
            for(int32 I=0;I<V.Num();I+=6)
                Triangles.Append({I,I+3,I+1,I,I+2,I+3,I,I+1,I+5,I,I+5,I+4});
            Debris->CreateMeshSection(Section,V,Triangles,Batch.Normals,Batch.UV,Batch.Colors,{},false);
        }
        else Debris->UpdateMeshSection(Section,V,Batch.Normals,Batch.UV,Batch.Colors,{});
        if(!Debris->IsMeshSectionVisible(Section)) Debris->SetMeshSectionVisible(Section,true);
    };
    Update(Loose,0,MaxLoose);
    Update(Broadleaf,1,MaxSprays);
    Update(Evergreen,2,MaxSprays);
}
