#include "CircuitHUD.h"
#include "CircuitOptions.h"
#include "CircuitSoundscape.h"
#include "CircuitRoyale.h"
#include "AudioDevice.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/PlayerInput.h"

namespace
{
constexpr TCHAR Section[]=TEXT("DustCircuit.Player");
constexpr int32 Caps[]={0,30,60,90,120,144};

bool InBriefing(const ACircuitDriver& Driver)
{
    const auto* Game=Driver.GetWorld()->GetAuthGameMode<ACircuitRoyale>();
    return Game && Game->Stage==ECircuitStage::Selection;
}
}

const TCHAR* CircuitOptions::PageName(int32 Page)
{
    const TCHAR* Names[]={TEXT("Video"),TEXT("Audio"),TEXT("Driving"),TEXT("Controls")};
    return Names[FMath::Clamp(Page,0,PageCount-1)];
}

const TArray<FCircuitOption>& CircuitOptions::Rows()
{
    static const TArray<FCircuitOption> Table={
        {TEXT("Quality"),TEXT("Graphics quality"),TEXT("Lighting, shadows, foliage and effects. Applies immediately."),Video},
        {TEXT("FrameLimit"),TEXT("Frame limit"),TEXT("Caps the frame rate to reduce heat, noise and power use."),Video},
        {TEXT("WindowMode"),TEXT("Window mode"),TEXT("Borderless fills the desktop and switches between programs quickly."),Video},
        {TEXT("Resolution"),TEXT("Resolution"),TEXT("Window size. Fullscreen modes use the desktop resolution."),Video},
        {TEXT("VSync"),TEXT("Vertical sync"),TEXT("Removes screen tearing at the cost of slightly later input."),Video},
        {TEXT("Brightness"),TEXT("Brightness"),TEXT("Raise this if shaded roads are hard to read on your display."),Video},
        {TEXT("Volume"),TEXT("Master volume"),TEXT("Every sound in the game, including music."),Audio},
        {TEXT("Music"),TEXT("Music volume"),TEXT("The garage theme and the race track."),Audio},
        {TEXT("FieldOfView"),TEXT("Field of view"),TEXT("A wider view shows more of the road and makes distant rivals smaller."),Driving},
        {TEXT("LookSensitivity"),TEXT("Look sensitivity"),TEXT("How far the camera turns with the mouse or right stick."),Driving},
        {TEXT("InvertLook"),TEXT("Invert vertical look"),TEXT("Push forward to look down, as in an aircraft."),Driving},
        {TEXT("SpeedUnits"),TEXT("Speedometer"),TEXT("Units shown on the dashboard."),Driving},
        {TEXT("Shake"),TEXT("Camera motion"),TEXT("Impact shake, boost and speed lens, and moving interface effects."),Driving},
        {TEXT("DamageNumbers"),TEXT("Damage numbers"),TEXT("Shows the hull damage you deal above a rival."),Driving},
        {TEXT("Contrast"),TEXT("HUD text"),TEXT("High contrast adds outlines and solid panels behind race text."),Driving}
    };
    return Table;
}

void ACircuitDriver::SetBrightness()
{
    // Five is Unreal's standard 2.2 display curve.
    GEngine->DisplayGamma=2.2f+(BrightnessLevel-5)*.12f;
}

void ACircuitDriver::ShowOptionPage(int32 Index)
{
    Page=(Index%CircuitOptions::PageCount+CircuitOptions::PageCount)%CircuitOptions::PageCount;
    const auto* First=CircuitOptions::Rows().FindByPredicate([this](const FCircuitOption& Row){return Row.Page==Page;});
    Focus=First?First->Id:FName(TEXT("Resume"));
}

TArray<FName> ACircuitDriver::FocusOrder() const
{
    TArray<FName> Order{TEXT("Resume")};
    for(const auto& Row:CircuitOptions::Rows()) {
        if(Row.Page!=Page || (Row.Id==TEXT("Resolution") && !WindowSizeEditable()) ||
           (Row.Id==TEXT("WindowMode") && !DisplayAvailable())) continue;
        Order.Add(Row.Id);
    }
    if(Page==CircuitOptions::Video && DisplayChanged()) Order.Add(TEXT("ApplyDisplay"));
    if(!InBriefing(*this)) Order.Add(TEXT("Districts"));
    Order.Add(TEXT("Quit"));
    return Order;
}

float ACircuitDriver::OptionFraction(FName Name) const
{
    if(Name==TEXT("Volume")) return VolumeLevel*.1f;
    if(Name==TEXT("Music")) return MusicLevel*.1f;
    if(Name==TEXT("Brightness")) return BrightnessLevel*.1f;
    if(Name==TEXT("LookSensitivity")) return (LookLevel-2)/28.f;
    if(Name==TEXT("FieldOfView")) return (FovLevel+2)/6.f;
    return -1.f;
}

void ACircuitDriver::LoadPreferences()
{
    GConfig->GetInt(Section,TEXT("Brightness"),BrightnessLevel,GGameUserSettingsIni);
    GConfig->GetInt(Section,TEXT("FieldOfView"),FovLevel,GGameUserSettingsIni);
    GConfig->GetInt(Section,TEXT("LookSensitivity"),LookLevel,GGameUserSettingsIni);
    GConfig->GetBool(Section,TEXT("InvertLook"),LookInverted,GGameUserSettingsIni);
    GConfig->GetBool(Section,TEXT("Miles"),Miles,GGameUserSettingsIni);
    GConfig->GetBool(Section,TEXT("DamageNumbers"),DamageNumbers,GGameUserSettingsIni);
    BrightnessLevel=FMath::Clamp(BrightnessLevel,0,10);
    FovLevel=FMath::Clamp(FovLevel,-2,4);
    LookLevel=FMath::Clamp(LookLevel,2,30);
    SetBrightness();
    GConfig->GetInt(Section,TEXT("MasterVolume"),VolumeLevel,GGameUserSettingsIni);
    GConfig->GetInt(Section,TEXT("MusicVolume"),MusicLevel,GGameUserSettingsIni);
    MusicLevel=FMath::Clamp(MusicLevel,0,10);
    if(auto* Audio=GetWorld()->GetSubsystem<UCircuitSoundscape>()) Audio->SetMusicVolume(MusicLevel*.1f);
    GConfig->GetInt(Section,TEXT("CameraShake"),ShakeLevel,GGameUserSettingsIni);
    GConfig->GetBool(Section,TEXT("HighContrast"),Contrast,GGameUserSettingsIni);
    VolumeLevel=FMath::Clamp(VolumeLevel,0,10);
    ShakeLevel=FMath::Clamp(ShakeLevel,0,2);
    SetMasterVolume();
}
void ACircuitDriver::SetMasterVolume()
{
    if(auto Audio=GetWorld()->GetAudioDevice()) Audio->SetTransientPrimaryVolume(VolumeLevel*.1f);
}
FString ACircuitDriver::OptionValue(FName Name) const
{
    if(Name==TEXT("WindowMode")){
        if(!DisplayAvailable())return TEXT("Editor viewport");
        if(DisplayMode==EWindowMode::WindowedFullscreen)return TEXT("Borderless");
        return DisplayMode==EWindowMode::Windowed?TEXT("Windowed"):TEXT("Fullscreen");
    }
    if(Name==TEXT("Resolution")){
        if(!DisplayAvailable())return TEXT("Editor viewport");
        const auto Size=DisplayMode==EWindowMode::Windowed ? DisplaySize : MonitorSize;
        return FString::Printf(TEXT("%d × %d"),Size.X,Size.Y);
    }
    if(Name==TEXT("VSync")) return GEngine->GetGameUserSettings()->IsVSyncEnabled()?TEXT("On"):TEXT("Off");
    if(Name==TEXT("Volume")) return FString::Printf(TEXT("%d%%"),VolumeLevel*10);
    if(Name==TEXT("Music")) return FString::Printf(TEXT("%d%%"),MusicLevel*10);
    if(Name==TEXT("Brightness")) return BrightnessLevel==5?FString(TEXT("Standard")):FString::Printf(TEXT("%+d"),BrightnessLevel-5);
    if(Name==TEXT("FieldOfView")) return FovLevel==0?FString(TEXT("Standard")):FString::Printf(TEXT("%+d°"),FovLevel*5);
    if(Name==TEXT("LookSensitivity")) return FString::Printf(TEXT("%.1f×"),LookLevel*.1f);
    if(Name==TEXT("InvertLook")) return LookInverted?TEXT("On"):TEXT("Off");
    if(Name==TEXT("SpeedUnits")) return Miles?TEXT("mph"):TEXT("km/h");
    if(Name==TEXT("DamageNumbers")) return DamageNumbers?TEXT("On"):TEXT("Off");
    if(Name==TEXT("Shake")) return ShakeLevel==0?TEXT("Off"):ShakeLevel==1?TEXT("Reduced"):TEXT("Full");
    if(Name==TEXT("Contrast")) return Contrast?TEXT("High contrast"):TEXT("Standard");
    if(Name==TEXT("Quality")) return QualityLabel();
    if(Name==TEXT("FrameLimit")){
        const float Rate=GEngine->GetGameUserSettings()->GetFrameRateLimit();
        return Rate>0?FString::Printf(TEXT("%.0f FPS"),Rate):TEXT("Uncapped");
    }
    return {};
}
void ACircuitDriver::AdjustOption(FName Name,int32 Direction)
{
    auto* Settings=GEngine->GetGameUserSettings();
    if(Name==TEXT("WindowMode") || Name==TEXT("Resolution")){AdjustDisplay(Name,Direction);return;}
    if(Name==TEXT("VSync")){
        Settings->SetVSyncEnabled(!Settings->IsVSyncEnabled());
        Settings->ApplyNonResolutionSettings();Settings->SaveSettings();return;
    }
    if(Name==TEXT("Quality")){
        constexpr int32 Count=PLATFORM_DESKTOP ? 5 : 4;
        const int32 Tier=Settings->GetOverallScalabilityLevel();
        const int32 Next=Tier==INDEX_NONE ? (Direction>0 ? 0 : Count-1) : (Tier+Direction+Count)%Count;
        Settings->SetOverallScalabilityLevel(Next);
        Settings->ApplyNonResolutionSettings();Settings->SaveSettings();return;
    }
    if(Name==TEXT("FrameLimit")){
        const int Current=FMath::RoundToInt(Settings->GetFrameRateLimit());
        int Index=0;
        for(int I=0;I<UE_ARRAY_COUNT(Caps);++I) if(Caps[I]==Current) Index=I;
        Index=(Index+Direction+UE_ARRAY_COUNT(Caps))%UE_ARRAY_COUNT(Caps);
        Settings->SetFrameRateLimit(Caps[Index]);Settings->ApplyNonResolutionSettings();Settings->SaveSettings();return;
    }
    if(Name==TEXT("Volume")){
        VolumeLevel=FMath::Clamp(VolumeLevel+Direction,0,10);
        SetMasterVolume();
        GConfig->SetInt(Section,TEXT("MasterVolume"),VolumeLevel,GGameUserSettingsIni);
    } else if(Name==TEXT("Music")){
        MusicLevel=FMath::Clamp(MusicLevel+Direction,0,10);
        if(auto* Audio=GetWorld()->GetSubsystem<UCircuitSoundscape>()) Audio->SetMusicVolume(MusicLevel*.1f);
        GConfig->SetInt(Section,TEXT("MusicVolume"),MusicLevel,GGameUserSettingsIni);
    } else if(Name==TEXT("Brightness")){
        BrightnessLevel=FMath::Clamp(BrightnessLevel+Direction,0,10);
        SetBrightness();
        GConfig->SetInt(Section,TEXT("Brightness"),BrightnessLevel,GGameUserSettingsIni);
    } else if(Name==TEXT("FieldOfView")){
        FovLevel=FMath::Clamp(FovLevel+Direction,-2,4);
        GConfig->SetInt(Section,TEXT("FieldOfView"),FovLevel,GGameUserSettingsIni);
    } else if(Name==TEXT("LookSensitivity")){
        LookLevel=FMath::Clamp(LookLevel+Direction*2,2,30);
        GConfig->SetInt(Section,TEXT("LookSensitivity"),LookLevel,GGameUserSettingsIni);
    } else if(Name==TEXT("InvertLook")){
        LookInverted=!LookInverted;
        GConfig->SetBool(Section,TEXT("InvertLook"),LookInverted,GGameUserSettingsIni);
    } else if(Name==TEXT("SpeedUnits")){
        Miles=!Miles;
        GConfig->SetBool(Section,TEXT("Miles"),Miles,GGameUserSettingsIni);
    } else if(Name==TEXT("DamageNumbers")){
        DamageNumbers=!DamageNumbers;
        GConfig->SetBool(Section,TEXT("DamageNumbers"),DamageNumbers,GGameUserSettingsIni);
    } else if(Name==TEXT("Shake")){
        ShakeLevel=(ShakeLevel+Direction+3)%3;
        GConfig->SetInt(Section,TEXT("CameraShake"),ShakeLevel,GGameUserSettingsIni);
    } else if(Name==TEXT("Contrast")){
        Contrast=!Contrast;
        GConfig->SetBool(Section,TEXT("HighContrast"),Contrast,GGameUserSettingsIni);
    } else return;
    GConfig->Flush(false,GGameUserSettingsIni);
}
FName ACircuitDriver::FocusedOption() const
{
    return Focus;
}
bool ACircuitDriver::HandleOptionClick(FName Action)
{
    if(!MenuOpen())return false;
    if(Prompt!=ECircuitPrompt::None){
        if(Action==TEXT("PromptAccept") || Action==TEXT("PromptCancel"))ResolvePrompt(Action==TEXT("PromptAccept"));
        return true;
    }
    if(DisplayPreviewing()){
        if(Action==TEXT("KeepDisplay") || Action==TEXT("RevertDisplay"))FinishDisplay(Action==TEXT("KeepDisplay"));
        return true;
    }
    FString Button=Action.ToString();
    if(Button.RemoveFromStart(TEXT("OptionPage_"))){ShowOptionPage(FCString::Atoi(*Button));return true;}
    const bool Previous=Button.RemoveFromStart(TEXT("Previous_"));
    Button.RemoveFromStart(TEXT("Next_"));
    const FName Name(*Button);
    const bool Command=Name==TEXT("Resume") || Name==TEXT("ApplyDisplay") || Name==TEXT("Districts") || Name==TEXT("Quit");
    if(!Command && !CircuitOptions::Rows().ContainsByPredicate([Name](const FCircuitOption& Row){return Row.Id==Name;}))return false;
    Focus=Name;
    if(Name==TEXT("Resume"))TogglePauseMenu();
    else if(Name==TEXT("ApplyDisplay"))PreviewDisplay();
    else if(Name==TEXT("Districts"))PauseDistricts();
    else if(Name==TEXT("Quit"))ExitToDesktop();
    else AdjustOption(Name,Previous?-1:1);
    return true;
}
bool ACircuitDriver::HandleSettingsNavigation(FKey Key)
{
    if(!MenuOpen())return false;
    const bool Accept=Key==EKeys::Enter || Key==EKeys::Gamepad_FaceButton_Bottom;
    const bool Back=Key==EKeys::Escape || Key==EKeys::Gamepad_FaceButton_Right || Key==EKeys::Gamepad_Special_Right;
    // Online the race continues behind the menu, so steering still reaches the buggy.
    const bool Racing=!IsPaused() && (Key==EKeys::W || Key==EKeys::A || Key==EKeys::S || Key==EKeys::D ||
        Key==EKeys::SpaceBar || Key==EKeys::LeftShift || Key==EKeys::RightShift);
    if(Prompt!=ECircuitPrompt::None){
        if(Accept || Back){ResolvePrompt(Accept);return true;}
        return Key!=EKeys::LeftMouseButton && !Racing;
    }
    if(DisplayPreviewing()){
        if(Accept || Back){FinishDisplay(Accept);return true;}
        return Key!=EKeys::LeftMouseButton;
    }
    if(Key==EKeys::Tab || Key==EKeys::PageDown || Key==EKeys::Gamepad_RightShoulder){ShowOptionPage(Page+1);return true;}
    if(Key==EKeys::PageUp || Key==EKeys::Gamepad_LeftShoulder){ShowOptionPage(Page-1);return true;}
    if(Key==EKeys::Up || Key==EKeys::Down || Key==EKeys::Gamepad_DPad_Up || Key==EKeys::Gamepad_DPad_Down){
        const int32 Direction=Key==EKeys::Up || Key==EKeys::Gamepad_DPad_Up ? -1 : 1;
        const auto Order=FocusOrder();
        const int32 At=FMath::Max(0,Order.IndexOfByKey(Focus));
        Focus=Order[(At+Direction+Order.Num())%Order.Num()];
        return true;
    }
    if(Accept) return HandleOptionClick(Focus);
    if(Key==EKeys::Gamepad_FaceButton_Right){TogglePauseMenu();return true;}
    const bool Previous=Key==EKeys::Left || Key==EKeys::Gamepad_DPad_Left;
    if(Previous || Key==EKeys::Right || Key==EKeys::Gamepad_DPad_Right){
        AdjustOption(Focus,Previous?-1:1);
        return true;
    }
    // These keys act on the menu itself. Nothing else may reach a live race.
    return !IsPaused() && !Racing && Key!=EKeys::LeftMouseButton && Key!=EKeys::Escape &&
        Key!=EKeys::M && Key!=EKeys::Q && Key!=EKeys::G && Key!=EKeys::Gamepad_Special_Right;
}
void ACircuitDriver::MarkInputDevice(const FInputKeyParams& Params)
{
    if(Params.Event==IE_Pressed || (Params.Key.IsGamepadKey() && Params.Key.IsAxis1D() && FMath::Abs(Params.Delta.X)>.3f))
        LastDeviceWasPad=Params.Key.IsGamepadKey();
}
