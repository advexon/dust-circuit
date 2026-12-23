#pragma once
#include "CircuitDeployment.h"

class ACircuitHUD;

class FCircuitCanvasPainter final : public FCircuitPainter
{
public:
    FCircuitCanvasPainter(ACircuitHUD& Owner,float Units);
    virtual void Box(float X,float Y,float W,float H,FLinearColor Tint) override;
    virtual void Line(FVector2f A,FVector2f B,FLinearColor Tint,float Width) override;
    virtual void Fade(float X,float Y,float W,float H,FLinearColor From,FLinearColor To,bool Horizontal) override;
    virtual void Text(const FString& Value,float X,float Y,float Height,FLinearColor Tint,EFace Face,float Anchor=0.f) override;
    virtual void Photo(int32 Venue,float X,float Y,float W,float H,FVector2f UV,FVector2f Span,float Alpha) override;
private:
    ACircuitHUD& HUD;
    float S;
};
