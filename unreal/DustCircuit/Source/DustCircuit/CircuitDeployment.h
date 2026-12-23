#pragma once
#include "CoreMinimal.h"

// The few drawing operations the loading card needs. The movie player paints it
// with Slate during blocking travel and the HUD paints the same card with Canvas
// once the world is ready, so one animation runs unbroken across both.
class FCircuitPainter
{
public:
    enum class EFace : uint8 { Regular, Bold, Title };
    virtual ~FCircuitPainter()=default;
    virtual void Box(float X,float Y,float W,float H,FLinearColor Tint)=0;
    virtual void Line(FVector2f A,FVector2f B,FLinearColor Tint,float Width)=0;
    virtual void Fade(float X,float Y,float W,float H,FLinearColor From,FLinearColor To,bool Horizontal)=0;
    virtual void Text(const FString& Value,float X,float Y,float Height,FLinearColor Tint,EFace Face,float Anchor=0.f)=0;
    // Draws part of a district photograph. UV is the crop's origin and size.
    virtual void Photo(int32 Venue,float X,float Y,float W,float H,FVector2f UV,FVector2f Span,float Alpha)=0;
    FVector2f Extent=FVector2f(1280,720);
};

struct FCircuitDeployment
{
    enum class EKind : uint8 { Boot, Race, Menu, School, Join };
    struct FCard
    {
        EKind Kind=EKind::Boot;
        int32 Venue=INDEX_NONE, Format=0, Tip=0;
        double StartedAt=0.;
        float Motion=1.f;
    };
    struct FView
    {
        FCard Card;
        FString Kicker, Status;
        // Unknown while the district is still loading.
        TOptional<FVector2D> Start;
        double StartKnownAt=0.;
        // Runs from zero to one as the card gives way to the race.
        float Exit=0.f;
    };
    // How long the start marker keeps searching before it settles.
    static constexpr float LockSeconds=.80f;
    static constexpr float ExitSeconds=.62f;

    static void Begin(EKind Kind,int32 Venue=INDEX_NONE,int32 Format=0);
    // The first menu frame ends the boot card.
    static void ReachMenu();
    static void SetMotion(float Amount);
    static const FCard& Current();
    static void Paint(FCircuitPainter& Out,const FView& View,double Now);
    // A slanted wipe. Everything right of the edge is covered.
    static void Wipe(FCircuitPainter& Out,float Progress,FLinearColor Cover);
    static void Roads(FCircuitPainter& Out,int32 Venue,FVector2f Corner,float Side,float Age,double Now,FLinearColor Tint,float Width,float Motion);
    static FVector2f OnChart(int32 Venue,FVector2D World,FVector2f Corner,float Side);
};
