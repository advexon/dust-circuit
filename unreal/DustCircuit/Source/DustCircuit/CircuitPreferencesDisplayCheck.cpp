#include "CircuitHUD.h"
#include "CircuitRoyale.h"
#include "Containers/Ticker.h"
#include "Dom/JsonObject.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerInput.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonSerializer.h"
#include "UnrealClient.h"
#include "Widgets/SWindow.h"

void ACircuitDriver::RunDisplayCheck()
{
    const bool Reload=FParse::Param(FCommandLine::Get(),TEXT("CircuitDisplayReload"));
    const bool Recover=FParse::Param(FCommandLine::Get(),TEXT("CircuitDisplayRecovery"));
    const bool Interrupt=FParse::Param(FCommandLine::Get(),TEXT("CircuitDisplayInterrupt"));
    auto Report=MakeShared<FJsonObject>();
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this,
        [this,Report,Reload,Recover,Interrupt,Step=0,Wait=0.,Baseline=FIntPoint::ZeroValue,Wanted=FIntPoint::ZeroValue](float) mutable {
        auto* Game=GetWorld()->GetAuthGameMode<ACircuitRoyale>();
        if(!Game || Game->Stage!=ECircuitStage::Selection || !GetHUD() || !DisplayAvailable())return true;
        auto& Client=*GetWorld()->GetGameViewport();
        auto Size=[&](){return Client.Viewport->GetSizeXY();};
        auto IsWindowed=[&](){return Client.GetWindow()->GetWindowMode()==EWindowMode::Windowed;};
        auto Hit=[&](FName Id){
            if(!GetHUD()->GetHitBoxWithName(Id))return false;
            GetHUD()->NotifyHitBoxClick(Id);return true;
        };
        auto Tap=[this](FKey Key){
            InputKey(FInputKeyParams(Key,IE_Pressed,1.,Key.IsGamepadKey()));
            InputKey(FInputKeyParams(Key,IE_Released,0.,Key.IsGamepadKey()));
        };
        auto Write=[&](const TCHAR* Name,bool Exit=true) {
            Report->SetNumberField(TEXT("width"),Size().X);
            Report->SetNumberField(TEXT("height"),Size().Y);
            Report->SetBoolField(TEXT("windowed"),IsWindowed());
            Report->SetBoolField(TEXT("vsync"),OptionValue(TEXT("VSync"))==TEXT("On"));
            Report->SetBoolField(TEXT("paused"),IsPaused());
            const FString Folder=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Playtests/Display"));
            IFileManager::Get().MakeDirectory(*Folder,true);
            FString Json;auto Writer=TJsonWriterFactory<>::Create(&Json);FJsonSerializer::Serialize(Report,Writer);
            FFileHelper::SaveStringToFile(Json,*FPaths::Combine(Folder,Name),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
            if(Exit)FPlatformMisc::RequestExit(false);
        };
        if(Step==0){TogglePauseMenu();Baseline=Size();++Step;return true;}
        if(Reload || Recover){Write(Recover?TEXT("recovery.json"):TEXT("reload.json"));return false;}
        if(Interrupt){
            if(Step==1)Hit(TEXT("Next_WindowMode"));
            if(Step==2)Hit(TEXT("ApplyDisplay"));
            if(Step==3){
                Report->SetBoolField(TEXT("previewActive"),DisplayPreviewing() && !IsWindowed());
                Write(TEXT("interrupt.json"),false);return false;
            }
            ++Step;return true;
        }
        switch(Step){
            case 1: {
                const bool Selected=Hit(TEXT("Next_Resolution"));
                Wanted=DisplaySize;
                Report->SetBoolField(TEXT("staged"),Selected && DisplayChanged() && Wanted!=Baseline && Size()==Baseline);
                break;
            }
            case 2: Report->SetBoolField(TEXT("applyButton"),Hit(TEXT("ApplyDisplay")));break;
            case 3:
                Report->SetBoolField(TEXT("previewSize"),DisplayPreviewing() && IsWindowed() && Size()==Wanted);
                Game->TestCapture(TEXT("confirm"),TEXT("Display"));break;
            case 4: Tap(EKeys::Gamepad_FaceButton_Right);break;
            case 5:
                Report->SetBoolField(TEXT("manualRevert"),!DisplayPreviewing() && Size()==Baseline && IsWindowed());
                Hit(TEXT("Next_WindowMode"));break;
            case 6: Hit(TEXT("ApplyDisplay"));Wait=FPlatformTime::Seconds();break;
            case 7:
                Report->SetBoolField(TEXT("borderlessPreview"),DisplayPreviewing() &&
                    Client.GetWindow()->GetWindowMode()==EWindowMode::WindowedFullscreen && Size()==MonitorSize);
                break;
            case 8:
                if(DisplayPreviewing() || FPlatformTime::Seconds()-Wait<16.)return true;
                Report->SetBoolField(TEXT("timeoutRevert"),IsPaused() && IsWindowed() && Size()==Baseline);
                Hit(TEXT("Next_WindowMode"));break;
            case 9: Hit(TEXT("ApplyDisplay"));break;
            case 10: Tap(EKeys::Enter);break;
            case 11:
                Report->SetBoolField(TEXT("keptBorderless"),!DisplayPreviewing() && !IsWindowed() && Size()==MonitorSize);
                Hit(TEXT("Next_WindowMode"));break;
            case 12: Hit(TEXT("Next_Resolution"));Wanted=DisplaySize;break;
            case 13: Hit(TEXT("ApplyDisplay"));break;
            case 14: Report->SetBoolField(TEXT("keepButton"),Hit(TEXT("KeepDisplay")));break;
            case 15:
                Report->SetBoolField(TEXT("keptWindow"),!DisplayPreviewing() && IsWindowed() && Size()==Wanted && Wanted!=Baseline);
                if(OptionValue(TEXT("VSync"))!=TEXT("On"))Hit(TEXT("Next_VSync"));
                Game->TestCapture(TEXT("options"),TEXT("Display"));break;
            default: Write(TEXT("apply.json"));return false;
        }
        ++Step;return true;
    }),.55f);
}
