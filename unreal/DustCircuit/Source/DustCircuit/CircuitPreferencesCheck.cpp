#include "CircuitHUD.h"
#include "CircuitRoyale.h"
#include "CircuitOnline.h"
#include "UnrealClient.h"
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
            for(const FName Name : {FName(TEXT("Next_Quality")),FName(TEXT("Previous_Brightness")),FName(TEXT("OptionPage_2")),FName(TEXT("Quit"))})
                UI &= GetHUD()->GetHitBoxWithName(Name)!=nullptr;
            if(!Reload){
                Tap(EKeys::Gamepad_DPad_Down); // Quality
                Tap(EKeys::Gamepad_DPad_Down); // Frame limit
                Tap(EKeys::Gamepad_DPad_Right);
                Tap(EKeys::Gamepad_RightShoulder); // Audio page, master volume
                Tap(EKeys::Gamepad_DPad_Left);
                Tap(EKeys::Gamepad_DPad_Down); // Music
                Tap(EKeys::Gamepad_DPad_Left);
                Tap(EKeys::Gamepad_RightShoulder); // Driving page, field of view
                Tap(EKeys::Gamepad_DPad_Right);
                Tap(EKeys::Gamepad_DPad_Down); // Look sensitivity
                Tap(EKeys::Gamepad_DPad_Right);
                Tap(EKeys::Gamepad_DPad_Down); // Invert look
                Tap(EKeys::Gamepad_FaceButton_Bottom);
                Tap(EKeys::Gamepad_DPad_Down); // Speedometer
                Tap(EKeys::Gamepad_DPad_Right);
                Tap(EKeys::Gamepad_DPad_Down); // Camera motion
                Tap(EKeys::Gamepad_DPad_Left);
                Tap(EKeys::Gamepad_DPad_Down); // Damage numbers
                Tap(EKeys::Gamepad_DPad_Down); // HUD text
                Tap(EKeys::Gamepad_FaceButton_Bottom);
                UI &= FocusedOption()==TEXT("Contrast");
            } else ShowOptionPage(2);
            Mode->TestCapture(TEXT("preferences"));break;
        case 4:
            for(const FName Name : {FName(TEXT("Previous_LookSensitivity")),FName(TEXT("Next_Shake")),FName(TEXT("Contrast"))})
                UI &= GetHUD()->GetHitBoxWithName(Name)!=nullptr;
            ShowOptionPage(3);break;
        case 5: Mode->TestCapture(TEXT("controls"));break;
        case 6: Tap(EKeys::Gamepad_FaceButton_Right);break;
        case 7: Key(EKeys::Gamepad_Special_Left,true);break; // Draw a random district.
        case 8: Key(EKeys::Gamepad_Special_Left,false);UI &= Mode->Rolling();break;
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
            Report->SetStringField(TEXT("fieldOfView"),OptionValue(TEXT("FieldOfView")));
            Report->SetStringField(TEXT("lookSensitivity"),OptionValue(TEXT("LookSensitivity")));
            Report->SetBoolField(TEXT("invertLook"),InvertLook());
            Report->SetStringField(TEXT("speedometer"),OptionValue(TEXT("SpeedUnits")));
            Report->SetStringField(TEXT("damageNumbers"),OptionValue(TEXT("DamageNumbers")));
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

// A stray key must never throw away a race. Drive the prompt with real input.
void ACircuitDriver::RunLeaveCheck()
{
    auto Report=MakeShared<FJsonObject>();
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this,
        [this,Report,Step=0,Launched=false](float) mutable {
        auto* Game=GetWorld()->GetAuthGameMode<ACircuitRoyale>();
        if(!Game || !GetHUD()) return true;
        auto Tap=[this](FKey Key){
            InputKey(FInputKeyParams(Key,IE_Pressed,1.,Key.IsGamepadKey()));
            InputKey(FInputKeyParams(Key,IE_Released,0.,Key.IsGamepadKey()));
        };
        if(Game->Stage==ECircuitStage::Selection) {
            const FString Dir=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Playtests/Preferences"));
            if(FPaths::FileExists(FPaths::Combine(Dir,TEXT("leave.json")))) {
                FFileHelper::SaveStringToFile(TEXT("garage"),*FPaths::Combine(Dir,TEXT("returned.txt")));
                FPlatformMisc::RequestExit(false);
                return false;
            }
            if(!Launched) {Launched=true;Game->OpenDistrict(0,true);}
            return true;
        }
        if(Game->Stage!=ECircuitStage::Racing || Game->Clock<1.f) return true;
        const bool Asking=PendingPrompt()==ECircuitPrompt::Leave;
        switch(Step++) {
        case 0: Tap(EKeys::M);break;
        case 1:
            Report->SetBoolField(TEXT("asked"),Asking && IsPaused() && Game->Stage==ECircuitStage::Racing);
            Game->TestCapture(TEXT("leave"),TEXT("Preferences"));break;
        case 2: Tap(EKeys::Escape);break;
        case 3: Report->SetBoolField(TEXT("stayed"),!MenuOpen() && Game->Rigs[0].Alive());Tap(EKeys::Escape);break;
        case 4: Report->SetBoolField(TEXT("menuPaused"),IsPaused() && !Asking);Tap(EKeys::Q);break;
        case 5: Report->SetBoolField(TEXT("quitAsked"),PendingPrompt()==ECircuitPrompt::Quit);Tap(EKeys::Gamepad_FaceButton_Right);break;
        case 6: Report->SetBoolField(TEXT("menuKept"),IsPaused() && !DisplayPreviewing() && PendingPrompt()==ECircuitPrompt::None);Tap(EKeys::M);break;
        case 7: Report->SetBoolField(TEXT("askedFromMenu"),Asking);
            Report->SetBoolField(TEXT("acceptButton"),GetHUD()->GetHitBoxWithName(TEXT("PromptAccept"))!=nullptr);break;
        default: {
            FString Json;auto W=TJsonWriterFactory<>::Create(&Json);FJsonSerializer::Serialize(Report,W);
            const FString Dir=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Playtests/Preferences"));
            IFileManager::Get().MakeDirectory(*Dir,true);
            FFileHelper::SaveStringToFile(Json,*FPaths::Combine(Dir,TEXT("leave.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
            // Leave with the real button. The new garage closes the game and proves the trip.
            GetHUD()->NotifyHitBoxClick(TEXT("PromptAccept"));
            return false;
        }}
        return true;
    }),.4f);
}

// A guest can open the menu and the leave prompt while the host keeps racing.
void ACircuitDriver::RunLiveMenuCheck()
{
    auto Report=MakeShared<FJsonObject>();
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this,
        [this,Report,Step=0,OpenedAt=0.f](float) mutable {
        const auto* Net=GetWorld()->GetGameState<ACircuitOnlineState>();
        if(!Net || !GetHUD() || Net->Lobby || ECircuitStage(Net->Stage)!=ECircuitStage::Racing || Net->Clock<3.f) return true;
        const FString Dir=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Playtests/Network"));
        auto Tap=[this](FKey Key){
            InputKey(FInputKeyParams(Key,IE_Pressed,1.,Key.IsGamepadKey()));
            InputKey(FInputKeyParams(Key,IE_Released,0.,Key.IsGamepadKey()));
        };
        switch(Step++) {
        case 0: OpenedAt=Net->Clock;Tap(EKeys::Escape);break;
        case 1:
            Report->SetBoolField(TEXT("opened"),LiveMenuOpen() && !IsPaused() && bShowMouseCursor);
            Report->SetBoolField(TEXT("tabs"),GetHUD()->GetHitBoxWithName(TEXT("OptionPage_1"))!=nullptr);
            FScreenshotRequest::RequestScreenshot(FPaths::Combine(Dir,TEXT("live-menu.png")),true,false);break;
        case 2: Tap(EKeys::M);break;
        case 3:
            Report->SetBoolField(TEXT("asked"),PendingPrompt()==ECircuitPrompt::Leave);
            FScreenshotRequest::RequestScreenshot(FPaths::Combine(Dir,TEXT("live-leave.png")),true,false);break;
        case 4: Tap(EKeys::Escape);break;
        case 5: Report->SetBoolField(TEXT("promptClosed"),PendingPrompt()==ECircuitPrompt::None && LiveMenuOpen());Tap(EKeys::Escape);break;
        default: {
            Report->SetBoolField(TEXT("closed"),!MenuOpen() && !bShowMouseCursor);
            Report->SetBoolField(TEXT("raceContinued"),Net->Clock>OpenedAt+.5f);
            FString Json;auto W=TJsonWriterFactory<>::Create(&Json);FJsonSerializer::Serialize(Report,W);
            FFileHelper::SaveStringToFile(Json,*FPaths::Combine(Dir,TEXT("live-menu.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
            return false;
        }}
        return true;
    }),.3f);
}
