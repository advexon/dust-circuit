#include "CircuitRouteCard.h"
#include "CircuitInterface.h"
#include "CircuitTransitSound.h"
#include "CircuitTransit.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Notifications/SProgressBar.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

TSharedRef<SWidget> UCircuitRouteCard::RebuildWidget()
{
    using namespace CircuitInterface;
    const auto* White=FCoreStyle::Get().GetBrush("WhiteBrush");
    LastIndex=LastCount=-1;
    LastDistance=MIN_int32;
    ControlMode=-1;
    return SNew(SOverlay).Visibility(EVisibility::HitTestInvisible)
        + SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(24)
        [
            SNew(SBorder).BorderImage(White).BorderBackgroundColor(Panel).Padding(FMargin(16,12))
            [
                SNew(SVerticalBox)
                + SVerticalBox::Slot().AutoHeight()[SAssignNew(Route,STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold",12)).ColorAndOpacity(Mint)]
                + SVerticalBox::Slot().AutoHeight().Padding(0,2)[SAssignNew(Stop,STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold",25)).ColorAndOpacity(Paper)]
                + SVerticalBox::Slot().AutoHeight()[SAssignNew(Directions,STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular",15)).WrapTextAt(352).ColorAndOpacity(Paper)]
                + SVerticalBox::Slot().AutoHeight().Padding(0,3)[SAssignNew(Range,STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold",15)).ColorAndOpacity(Amber)]
                + SVerticalBox::Slot().AutoHeight()[SAssignNew(Progress,SProgressBar).FillColorAndOpacity(Mint).Percent(0)]
            ]
        ]
        + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0,17)
        [
            SNew(SBorder).BorderImage(White).BorderBackgroundColor(Panel).Padding(FMargin(12,6))
            [SAssignNew(Controls,STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold",13)).ColorAndOpacity(Paper)]
        ];
}

void UCircuitRouteCard::ReleaseSlateResources(bool bReleaseChildren)
{
    Super::ReleaseSlateResources(bReleaseChildren);
    Route.Reset(); Stop.Reset(); Directions.Reset(); Range.Reset(); Controls.Reset(); Progress.Reset();
}

void UCircuitRouteCard::SetRoute(const FString& StopName,const FString& Prompt,int32 StopIndex,int32 StopCount,float DistanceMetres)
{
    if(!Route.IsValid()) return;
    const bool Fresh=LastIndex<0;
    if(const auto* Course=GetWorld()?GetWorld()->GetAuthGameMode<ACircuitTransit>():nullptr){
        bool Pad=ControlMode>=2;
        if(const auto* PC=GetOwningPlayer()){
            if(PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Top) || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Left)
                || FMath::Abs(PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftX))>.2f || FMath::Abs(PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftY))>.2f
                || PC->GetInputAnalogKeyState(EKeys::Gamepad_RightTriggerAxis)>.2f) Pad=true;
            if(PC->WasInputKeyJustPressed(EKeys::W) || PC->WasInputKeyJustPressed(EKeys::A) || PC->WasInputKeyJustPressed(EKeys::S)
                || PC->WasInputKeyJustPressed(EKeys::D) || PC->WasInputKeyJustPressed(EKeys::F) || PC->WasInputKeyJustPressed(EKeys::E)
                || PC->WasInputKeyJustPressed(EKeys::Tab)) Pad=false;
        }
        const int8 Mode=(Pad?2:0)+(Course->OnFoot?1:0);
        if(Mode!=ControlMode){
            ControlMode=Mode;
            static const TCHAR* Hints[]={
                TEXT("W/S  Drive     A/D  Steer     E  Door     Tab  Camera     F  Exit     M  Briefing"),
                TEXT("WASD  Walk     Mouse  Look     F  Board     E  Door     M  Briefing"),
                TEXT("RT/LT  Drive     LS  Steer     X  Door     B  Camera     Y  Exit     View  Briefing"),
                TEXT("LS  Walk     RS  Look     Y  Board     X  Door     View  Briefing")};
            Controls->SetText(FText::FromString(Hints[Mode]));
        }
    }
    if(Fresh && GetWorld())
        if(auto* Audio=GetWorld()->GetSubsystem<UCircuitSoundscape>()) Audio->SetDistrict(0);
    if(LastIndex!=StopIndex || LastCount!=StopCount) {
        LastIndex=StopIndex;LastCount=StopCount;
        Route->SetText(FText::FromString(StopIndex>StopCount?TEXT("TRANSIT  /  ROUTE COMPLETE"):
            FString::Printf(TEXT("TRANSIT  /  STOP %d OF %d"),StopIndex,StopCount)));
        Progress->SetPercent(StopCount>0?FMath::Clamp(float(StopIndex-1)/StopCount,0.f,1.f):0.f);
    }
    if(Fresh||LastStop!=StopName){LastStop=StopName;Stop->SetText(FText::FromString(StopName));}
    if(Fresh||LastPrompt!=Prompt){LastPrompt=Prompt;Directions->SetText(FText::FromString(Prompt));}
    const int32 Metres=DistanceMetres<0?-1:FMath::RoundToInt(DistanceMetres);
    if(LastDistance!=Metres){
        LastDistance=Metres;
        Range->SetVisibility(Metres<0?EVisibility::Collapsed:EVisibility::HitTestInvisible);
        if(Metres>=0) Range->SetText(FText::FromString(FString::Printf(TEXT("%d m to stop"),Metres)));
    }
}