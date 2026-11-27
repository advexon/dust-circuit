#include "CircuitHUD.h"
#include "CircuitRoyale.h"
#include "Containers/Ticker.h"
#include "Engine/World.h"
#include "GameFramework/PlayerInput.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"

void ACircuitDriver::RunPreferencesCheck()
{
    // Two independently launched packaged processes share an isolated test profile.
    const bool Reload=FParse::Param(FCommandLine::Get(),TEXT("CircuitPreferencesReload"));
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this,
        [this,Reload,Step=0,InitialVenue=-1,Started=false,UI=true](float) mutable {
        auto* Mode=GetWorld()->GetAuthGameMode<ACircuitRoyale>();
        if(!Mode || Mode->Stage!=ECircuitStage::Selection || !GetHUD())return true;
        auto Key=[this](FKey K,bool Down){
            InputKey(FInputKeyParams(K,Down?IE_Pressed:IE_Released,Down?1.:0.,K.IsGamepadKey()));
        };
        auto Tap=[&](FKey K){Key(K,true);Key(K,false);};
        switch(Step++) {
        case 0: InitialVenue=Mode->SelectedVenue;Key(EKeys::Gamepad_DPad_Right,true);break;
        case 1: Key(EKeys::Gamepad_DPad_Right,false);
            UI &= Mode->SelectedVenue==(InitialVenue+1)%Mode->VenueCount();
            Key(EKeys::Gamepad_FaceButton_Top,true);break;
        case 2: Key(EKeys::Gamepad_FaceButton_Top,false);
            UI &= Mode->Format==ECircuitFormat::Duos;
            Tap(EKeys::Gamepad_Special_Right);break;
        case 3:
            Started=IsPaused() && UsingGamepad();
            for(const FName Name : {FName(TEXT("Previous_Volume")),FName(TEXT("Next_Shake")),FName(TEXT("Contrast")),FName(TEXT("Quit"))})
                UI &= GetHUD()->GetHitBoxWithName(Name)!=nullptr;
            if(!Reload){
                Tap(EKeys::Gamepad_DPad_Down); // Quality
                Tap(EKeys::Gamepad_DPad_Down); // Frame limit
                Tap(EKeys::Gamepad_DPad_Right);
                Tap(EKeys::Gamepad_DPad_Down); // Volume
                Tap(EKeys::Gamepad_DPad_Left);
                Tap(EKeys::Gamepad_DPad_Down); // Music
                Tap(EKeys::Gamepad_DPad_Left);
                Tap(EKeys::Gamepad_DPad_Down); // Shake
                Tap(EKeys::Gamepad_DPad_Left);
                Tap(EKeys::Gamepad_DPad_Down); // Contrast
                Tap(EKeys::Gamepad_FaceButton_Bottom);
                UI &= FocusedOption()==TEXT("Contrast");
            }
            Mode->TestCapture(TEXT("preferences"));break;
        case 4: Tap(EKeys::Gamepad_FaceButton_Right);break;
        case 5: break; // Let the screenshot callback finish before exiting.
        default: {
            auto Report=MakeShared<FJsonObject>();
            Report->SetBoolField(TEXT("menuControls"),UI);
            Report->SetBoolField(TEXT("openedWithController"),Started);
            Report->SetBoolField(TEXT("resumed"),!IsPaused());
            Report->SetStringField(TEXT("music"),OptionValue(TEXT("Music")));
            Report->SetStringField(TEXT("volume"),OptionValue(TEXT("Volume")));
            Report->SetStringField(TEXT("frameLimit"),OptionValue(TEXT("FrameLimit")));
            Report->SetStringField(TEXT("shake"),OptionValue(TEXT("Shake")));
            Report->SetBoolField(TEXT("contrast"),HighContrast());
            Report->SetNumberField(TEXT("impactScale"),ImpactScale());
            FString Json;auto W=TJsonWriterFactory<>::Create(&Json);FJsonSerializer::Serialize(Report,W);
            const FString Dir=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Playtests/Preferences"));
            IFileManager::Get().MakeDirectory(*Dir,true);
            FFileHelper::SaveStringToFile(Json,*FPaths::Combine(Dir,Reload?TEXT("reload.json"):TEXT("apply.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
            FPlatformMisc::RequestExit(false);return false;
        }}
        return true;
    }),.5f);
}

