#include "CircuitHUD.h"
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
const FName SettingsRows[]={TEXT("Resume"),TEXT("Quality"),TEXT("FrameLimit"),TEXT("Volume"),TEXT("Music"),TEXT("Shake"),
    TEXT("Contrast"),TEXT("WindowMode"),TEXT("Resolution"),TEXT("VSync"),TEXT("ApplyDisplay"),TEXT("Districts"),TEXT("Quit")};

bool InBriefing(const ACircuitDriver& Driver)
{
    const auto* Game=Driver.GetWorld()->GetAuthGameMode<ACircuitRoyale>();
    return Game && Game->Stage==ECircuitStage::Selection;
}
}

void ACircuitDriver::LoadPreferences()
{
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
    return SettingsRows[OptionCursor];
}
bool ACircuitDriver::HandleOptionClick(FName Action)
{
    if(!IsPaused())return false;
    if(DisplayPreviewing()){
        if(Action==TEXT("KeepDisplay") || Action==TEXT("RevertDisplay"))FinishDisplay(Action==TEXT("KeepDisplay"));
        return true;
    }
    FString Button=Action.ToString();
    const bool Previous=Button.RemoveFromStart(TEXT("Previous_"));
    Button.RemoveFromStart(TEXT("Next_"));
    const FName Name(*Button);
    for(int Index=0;Index<UE_ARRAY_COUNT(SettingsRows);++Index){
        if(SettingsRows[Index]!=Name)continue;
        OptionCursor=Index;
        if(Name==TEXT("Resume"))TogglePauseMenu();
        else if(Name==TEXT("ApplyDisplay"))PreviewDisplay();
        else if(Name==TEXT("Districts"))PauseDistricts();
        else if(Name==TEXT("Quit"))ExitToDesktop();
        else AdjustOption(Name,Previous?-1:1);
        return true;
    }
    return false;
}
bool ACircuitDriver::HandleSettingsNavigation(FKey Key)
{
    if(!IsPaused())return false;
    if(DisplayPreviewing()){
        if(Key==EKeys::Enter || Key==EKeys::Gamepad_FaceButton_Bottom){FinishDisplay(true);return true;}
        if(Key==EKeys::Escape || Key==EKeys::Gamepad_FaceButton_Right || Key==EKeys::Gamepad_Special_Right){FinishDisplay(false);return true;}
        return Key!=EKeys::LeftMouseButton;
    }
    if(Key==EKeys::Up || Key==EKeys::Down || Key==EKeys::Gamepad_DPad_Up || Key==EKeys::Gamepad_DPad_Down){
        const int Direction=Key==EKeys::Up||Key==EKeys::Gamepad_DPad_Up?-1:1;
        do {OptionCursor=(OptionCursor+Direction+UE_ARRAY_COUNT(SettingsRows))%UE_ARRAY_COUNT(SettingsRows);}
        while((FocusedOption()==TEXT("Districts") && InBriefing(*this)) ||
              (FocusedOption()==TEXT("ApplyDisplay") && !DisplayChanged()) ||
              (FocusedOption()==TEXT("Resolution") && !WindowSizeEditable()) ||
              (FocusedOption()==TEXT("WindowMode") && !DisplayAvailable()));
        return true;
    }
    if(Key==EKeys::Enter || Key==EKeys::Gamepad_FaceButton_Bottom) return HandleOptionClick(FocusedOption());
    if(Key==EKeys::Gamepad_FaceButton_Right){TogglePauseMenu();return true;}
    const bool Previous=Key==EKeys::Left || Key==EKeys::Gamepad_DPad_Left;
    if(Previous || Key==EKeys::Right || Key==EKeys::Gamepad_DPad_Right){
        AdjustOption(FocusedOption(),Previous?-1:1);
        return true;
    }
    return false;
}
void ACircuitDriver::MarkInputDevice(const FInputKeyParams& Params)
{
    if(Params.Event==IE_Pressed || (Params.Key.IsGamepadKey() && Params.Key.IsAxis1D() && FMath::Abs(Params.Delta.X)>.3f))
        LastDeviceWasPad=Params.Key.IsGamepadKey();
}
