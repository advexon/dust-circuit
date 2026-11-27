#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "CircuitRouteCard.generated.h"

class STextBlock;
class SProgressBar;

UCLASS()
class UCircuitRouteCard : public UUserWidget
{
    GENERATED_BODY()
public:
    void SetRoute(const FString& StopName,const FString& Prompt,int32 StopIndex,int32 StopCount,float DistanceMetres);
    virtual void ReleaseSlateResources(bool bReleaseChildren) override;
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
private:
    TSharedPtr<STextBlock> Route, Stop, Directions, Range, Controls;
    TSharedPtr<SProgressBar> Progress;
    FString LastStop, LastPrompt;
    int32 LastIndex=-1, LastCount=-1, LastDistance=MIN_int32;
    int8 ControlMode=-1;
};