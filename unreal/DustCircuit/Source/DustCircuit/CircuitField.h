#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CircuitField.generated.h"

class UProceduralMeshComponent;
class UInstancedStaticMeshComponent;
class AWheeledVehiclePawn;
class UCircuitDriveAudio;
class UCircuitBodyDamage;
struct FCircuitZone;

UENUM()
enum class ECircuitImpact : uint8 { Miss, Ground, Scenery, Metal };

UENUM()
enum class ECircuitDischarge : uint8 { Standard, Repeater, Scatter, Missile };

USTRUCT()
struct FCircuitShotHit
{
    GENERATED_BODY()
    UPROPERTY() FVector_NetQuantize End;
    UPROPERTY() FVector_NetQuantizeNormal Normal;
    UPROPERTY() ECircuitImpact Surface=ECircuitImpact::Miss;
};

USTRUCT()
struct FTireWake
{
    GENERATED_BODY()
    UPROPERTY() FVector_NetQuantize Position;
    UPROPERTY() uint8 Surface = 0;
    UPROPERTY() uint8 Strength = 0;
    UPROPERTY() bool Landing = false;
};

UCLASS()
class DUSTCIRCUIT_API ACircuitField : public AActor
{
    GENERATED_BODY()
public:
    ACircuitField();
    UPROPERTY() TObjectPtr<class UStaticMeshComponent> Ground;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Surfaces;
    void SetClimate(int32 District);
    void SetBoundary(const FCircuitZone& Zone, bool Outside);
    UFUNCTION(NetMulticast,Unreliable) void Discharge(FVector_NetQuantize Start,FVector_NetQuantizeNormal Forward,ECircuitDischarge Kind,const TArray<FCircuitShotHit>& Hits,uint8 Venue,UStaticMeshComponent* Weapon,class UStaticMesh* ShotMesh);
    UFUNCTION(NetMulticast,Unreliable) void Burst(FVector_NetQuantize Point,bool Wreck);
    UFUNCTION(NetMulticast,Unreliable) void CrashImpact(FVector_NetQuantize Point,FVector_NetQuantizeNormal Normal,float Strength,AActor* First,AActor* Second,bool Tree,bool Rock);
    void TreeImpact(FVector Point,FVector Direction,float Severity,float Height,bool Broken,const UStaticMesh* SourceTreeMesh);
    int32 RenderedLeaves=0, RenderedWood=0, RenderedStones=0, RenderedImpactClouds=0;
    void EngineSmoke(FVector Source,FVector Velocity,bool Critical);
    void Smoulder(FVector Point,float Strength);
    // Licking flames on one wreck, redrawn every frame of its shot. Local and cosmetic.
    void BurnWreck(const FTransform& Chassis,float Age);
    void QuenchWreck();
    int32 SeenCrashes=0, SeenWrecks=0;
    UFUNCTION(NetMulticast,Unreliable) void TireWakes(const TArray<FTireWake>& Events);
    UFUNCTION(NetMulticast,Unreliable) void CrateImpact(FVector_NetQuantize GroundPoint, FVector_NetQuantize Velocity);
    int32 RenderedTireClouds = 0, RenderedCrates = 0;
    int32 TrailSegments = 0;
    void BoostWake(AWheeledVehiclePawn* Car,float Strength);
    int32 RenderedBoostFrames=0;
    UFUNCTION(NetMulticast,Unreliable) void RocketTrail(FVector_NetQuantize Tail,FVector_NetQuantize Nose);
    int32 VisibleWeaponKicks=0, RestoredWeaponKicks=0, UnresolvedWeaponKicks=0;
    uint8 VisibleWeaponKinds=0;
    int32 SeenDischarges=0, SeenMetalHits=0, SeenGroundHits=0;
    virtual void Tick(float Dt) override;
private:
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Boundary;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Tread;
    struct FTrackEdge {
        FVector Center=FVector::ZeroVector,Across=FVector::ZeroVector;
        double Time=-10.;
    };
    struct FTrackStamp {
        FTrackEdge Front,Back;
        float Density=0;
    };
    FTrackEdge LastPrint[4];
    TWeakObjectPtr<AWheeledVehiclePawn> TrailCar;
    TArray<FTrackStamp> Tracks;
    TArray<FVector> TrackVerts;
    TArray<FColor> TrackColors;
    int32 TrackCursor=0;
    double NextStamp=0.;
    void TickTread();
    UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Tracers;
    UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Sparks;
    UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Splinters;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Vapor;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Airborne;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Debris;
    UFUNCTION(NetMulticast,Unreliable) void Rustle(FVector_NetQuantize Point,FVector_NetQuantizeNormal Direction,float Severity,float Height,uint8 Species);
    void ScatterTree(FVector Point,FVector Direction,float Severity,float Height,bool Broken,uint8 Species);
    void ScatterStone(FVector Point,FVector Normal,float Severity);
    void ImpactDust(FVector Point,FVector Direction,float Severity,bool Broken);
    struct FFragment
    {
        FVector Start,Velocity,Size;
        FRotator Spin;
        FColor Color;
        float Phase,Age,Life;
        bool Flutters;
        uint8 Tile;
    };
    struct FFragmentBatch
    {
        TArray<FFragment> Pieces;
        TArray<FVector> Positions,Normals;
        TArray<FVector2D> UV;
        TArray<FColor> Colors;
    };
    FFragmentBatch Loose, Broadleaf, Evergreen;
    void TickFragments(float Dt);
    struct FWindParticle { FVector Seed,Velocity; float Size; FColor Tint; float Streak=0.f; };
    int32 Climate=INDEX_NONE, ClimateQuality=INDEX_NONE;
    TArray<FWindParticle> Wind;
    TArray<FVector> AirVertices;
    TArray<FVector2D> AirUV;
    TArray<FColor> AirColors;
    void TickClimate();
    UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Embers;
    UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> WreckTires;
    UPROPERTY() TArray<TObjectPtr<class UPointLightComponent>> BlastLights;
    UPROPERTY() TObjectPtr<class USoundBase> TapCue;
    UPROPERTY() TObjectPtr<class USoundBase> CrateCue;
    UPROPERTY() TObjectPtr<class USoundBase> WallCue;
    UPROPERTY() TObjectPtr<class USoundBase> RamCue;
    UPROPERTY() TObjectPtr<class USoundBase> WreckCue;
    float LightLife[3]{};
    UPROPERTY() TObjectPtr<class UPointLightComponent> MuzzleLight;
    float MuzzleLightLife=0;
    struct FEmber { FVector Start,Velocity; float Age,Life,Width; };
    TArray<FEmber> Flying;
    struct FTornWheel { FVector Position, Velocity; FRotator Rotation; float Spin, Age; };
    TArray<FTornWheel> TornWheels;
    void ThrowEmbers(FVector P,FVector N,int32 Count,float Speed);
    void TickBlast(float Dt);
    struct FBoostJet
    {
        TWeakObjectPtr<AWheeledVehiclePawn> Car;
        TWeakObjectPtr<UProceduralMeshComponent> Mesh;
        TWeakObjectPtr<UCircuitDriveAudio> Audio;
        TWeakObjectPtr<UCircuitBodyDamage> Body;
        float Power=0, Target=0, NextWake=0;
        uint64 LastDriven=0;
    };
    TArray<FBoostJet> Jets;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> WreckFire;
    TArray<FVector> JetVertices;
    TArray<FColor> JetColors;
    TArray<int32> JetTriangles;
    void TickJets(float Dt);
    void DrawJets(FBoostJet& Jet,float Time);
    void PlayImpactSound(USoundBase* Cue,FVector P,float Gain,float Pitch);
    struct FCloud { FVector Origin, Drift; FColor Tint; float Age, Life, Radius, Opacity, Angle; bool Fire=false; };
    struct FChip { FVector Start, Velocity; FRotator Spin; float Age; };
    TArray<FCloud> Clouds;
    TArray<FChip> Chips;
    TArray<FVector> CloudVertices;
    TArray<FVector2D> CloudUV;
    TArray<FColor> CloudColors;
    bool NearViewer(const FVector& P) const;
    void AddCloud(const FVector& P, const FVector& Drift, FColor Tint, float Size, float Alpha, float Life,bool Fire=false);
    void TickParticles(float Dt);
    UPROPERTY() TArray<TObjectPtr<class USoundBase>> ShotSounds;
    UPROPERTY() TObjectPtr<class USoundAttenuation> ShotAttenuation;
    struct FTracer { FVector Origin; FCircuitShotHit Hit; float Age, Travel, Length, Width; uint8 Venue; };
    TArray<FTracer> Rounds;
    struct FFlash { float Remaining; uint64 CreatedFrame; };
    TArray<FFlash> FlashLifetimes;
    void TickTracers(float Dt);
    void BulletImpact(const FCircuitShotHit& Hit,uint8 Venue);
    bool MeshBuilt = false;
    struct FGroundSample { FVector2D XY; double Z=0.; bool Valid=false; };
    TArray<FGroundSample> RingGround;
    FVector2D LastBoundaryCenter = FVector2D::ZeroVector;
    float LastBoundaryRadius = 0;
    bool LastBoundaryExposed = false;
    void Streak(FVector A, FVector B, float Width, float Time);
};
