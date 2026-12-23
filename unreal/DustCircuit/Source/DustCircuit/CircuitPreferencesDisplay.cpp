#include "CircuitHUD.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/GameUserSettings.h"
#include "UnrealClient.h"
#include "Widgets/SWindow.h"

namespace
{
constexpr TCHAR DisplaySection[]=TEXT("DustCircuit.Display");
constexpr TCHAR RollbackMode[]=TEXT("RollbackMode");
constexpr double ConfirmSeconds=15.;

FIntPoint CurrentSize(const UGameViewportClient& Client)
{
    return Client.Viewport->GetSizeXY();
}

void PersistMode(EWindowMode::Type Mode,FIntPoint Size)
{
    auto* Settings=GEngine->GetGameUserSettings();
    // Setters recalculate scene scale. Keep the independently selected quality preset.
    const float SceneScale=Settings->ScalabilityQuality.ResolutionQuality;
    Settings->SetFullscreenMode(Mode);
    Settings->SetScreenResolution(Size);
    Settings->ScalabilityQuality.ResolutionQuality=SceneScale;
    Settings->ConfirmVideoMode();
    Settings->SaveSettings();
}

void EndJournal()
{
    GConfig->RemoveKey(DisplaySection,RollbackMode,GGameUserSettingsIni);
    GConfig->Flush(false,GGameUserSettingsIni);
}
}

bool ACircuitDriver::DisplayAvailable() const
{
    auto* Client=GetWorld()->GetGameViewport();
    return Client && Client->Viewport && Client->GetWindow().IsValid() && !GIsEditor;
}

void ACircuitDriver::ReadDisplay()
{
    if(!DisplayAvailable())return;
    auto& Client=*GetWorld()->GetGameViewport();
    const auto Window=Client.GetWindow();
    OriginalMode=DisplayMode=Window->GetWindowMode();
    OriginalSize=CurrentSize(Client);
    const auto Rect=Window->GetFullScreenInfo();
    MonitorSize=FIntPoint(FMath::RoundToInt(Rect.Right-Rect.Left),FMath::RoundToInt(Rect.Bottom-Rect.Top));
    if(MonitorSize.X<=0 || MonitorSize.Y<=0)MonitorSize=GEngine->GetGameUserSettings()->GetDesktopResolution();
    WindowSizes.Reset();
    const FIntPoint Choices[]={{1280,720},{1366,768},{1600,900},{1920,1080},{1920,1200},{2560,1080},
        {2560,1440},{2560,1600},{3440,1440},{3840,1600},{3840,2160},{5120,1440},{5120,2160}};
    for(auto Size:Choices)if(Size.X<=MonitorSize.X && Size.Y<=MonitorSize.Y)WindowSizes.Add(Size);
    if(OriginalMode==EWindowMode::Windowed && OriginalSize.X>0 && OriginalSize.Y>0)WindowSizes.AddUnique(OriginalSize);
    WindowSizes.AddUnique(MonitorSize);
    WindowSizes.Sort([](const FIntPoint& A,const FIntPoint& B) {
        return A.X==B.X ? A.Y<B.Y : A.X<B.X;
    });
    DisplaySize=OriginalSize;
    if(OriginalMode!=EWindowMode::Windowed) {
        int32 X=0,Y=0;
        GConfig->GetInt(DisplaySection,TEXT("WindowWidth"),X,GGameUserSettingsIni);
        GConfig->GetInt(DisplaySection,TEXT("WindowHeight"),Y,GGameUserSettingsIni);
        DisplaySize=WindowSizes.Contains(FIntPoint(X,Y)) ? FIntPoint(X,Y) : WindowSizes[0];
    }
}

bool ACircuitDriver::WindowSizeEditable() const
{
    return DisplayAvailable() && DisplayMode==EWindowMode::Windowed && WindowSizes.Num()>1;
}

bool ACircuitDriver::DisplayChanged() const
{
    return DisplayAvailable() && (OriginalMode!=DisplayMode ||
        (DisplayMode==EWindowMode::Windowed && OriginalSize!=DisplaySize));
}

void ACircuitDriver::AdjustDisplay(FName Name,int32 Direction)
{
    if(!DisplayAvailable())return;
    if(Name==TEXT("WindowMode")) {
        DisplayMode=DisplayMode==EWindowMode::Windowed ? EWindowMode::WindowedFullscreen : EWindowMode::Windowed;
    } else if(Name==TEXT("Resolution") && WindowSizeEditable()) {
        const int32 Index=WindowSizes.IndexOfByKey(DisplaySize);
        DisplaySize=WindowSizes[(FMath::Max(0,Index)+Direction+WindowSizes.Num())%WindowSizes.Num()];
    }
}

int32 ACircuitDriver::DisplaySecondsLeft() const
{
    return FMath::Max(0,FMath::CeilToInt(DisplayDeadline-FPlatformTime::Seconds()));
}

void ACircuitDriver::PreviewDisplay()
{
    if(!DisplayChanged() || DisplayPreviewing())return;
    auto& Client=*GetWorld()->GetGameViewport();
    OriginalMode=Client.GetWindow()->GetWindowMode();
    OriginalSize=CurrentSize(Client);
    if(OriginalSize.X<=0 || OriginalSize.Y<=0)return;

    // A window drag can make Unreal save config during a preview. Journal the last
    // visible mode before touching the window so a crash cannot strand the next launch.
    GConfig->SetInt(DisplaySection,TEXT("RollbackWidth"),OriginalSize.X,GGameUserSettingsIni);
    GConfig->SetInt(DisplaySection,TEXT("RollbackHeight"),OriginalSize.Y,GGameUserSettingsIni);
    GConfig->SetInt(DisplaySection,RollbackMode,int32(OriginalMode),GGameUserSettingsIni);
    GConfig->SetInt(DisplaySection,TEXT("PreviewOwner"),FPlatformProcess::GetCurrentProcessId(),GGameUserSettingsIni);
    GConfig->Flush(false,GGameUserSettingsIni);
    const auto Size=DisplayMode==EWindowMode::Windowed ? DisplaySize : MonitorSize;
    UGameUserSettings::RequestResolutionChange(Size.X,Size.Y,DisplayMode,false);
    DisplayDeadline=FPlatformTime::Seconds()+ConfirmSeconds;
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this,[this,Deadline=DisplayDeadline](float) {
        if(DisplayDeadline!=Deadline)return false;
        if(FPlatformTime::Seconds()<Deadline)return true;
        FinishDisplay(false);return false;
    }),.15f);
}

void ACircuitDriver::FinishDisplay(bool Keep)
{
    if(!DisplayPreviewing())return;
    DisplayDeadline=0;
    auto Mode=OriginalMode;
    auto Size=OriginalSize;
    if(Keep && DisplayAvailable()) {
        auto& Client=*GetWorld()->GetGameViewport();
        Mode=Client.GetWindow()->GetWindowMode();
        Size=CurrentSize(Client);
        if(Mode!=DisplayMode || Size.X<=0 || Size.Y<=0){Mode=OriginalMode;Size=OriginalSize;Keep=false;}
    }
    if(!Keep)UGameUserSettings::RequestResolutionChange(Size.X,Size.Y,Mode,false);
    PersistMode(Mode,Size);
    if(Mode==EWindowMode::Windowed || OriginalMode==EWindowMode::Windowed) {
        const auto SavedWindow=Mode==EWindowMode::Windowed ? Size : OriginalSize;
        GConfig->SetInt(DisplaySection,TEXT("WindowWidth"),SavedWindow.X,GGameUserSettingsIni);
        GConfig->SetInt(DisplaySection,TEXT("WindowHeight"),SavedWindow.Y,GGameUserSettingsIni);
    }
    EndJournal();
    Focus=TEXT("Resume");
    OriginalMode=DisplayMode=Mode;
    OriginalSize=Size;
    if(Mode==EWindowMode::Windowed){DisplaySize=Size;WindowSizes.AddUnique(Size);}
}

void ACircuitDriver::RecoverDisplay()
{
    int32 Mode=0,X=0,Y=0,Pid=0;
    if(!FApp::IsGame() || !GConfig->GetInt(DisplaySection,RollbackMode,Mode,GGameUserSettingsIni))return;
    GConfig->GetInt(DisplaySection,TEXT("PreviewOwner"),Pid,GGameUserSettingsIni);
    if(Pid>0 && uint32(Pid)!=FPlatformProcess::GetCurrentProcessId() && FPlatformProcess::IsApplicationRunning(uint32(Pid)))return;
    GConfig->GetInt(DisplaySection,TEXT("RollbackWidth"),X,GGameUserSettingsIni);
    GConfig->GetInt(DisplaySection,TEXT("RollbackHeight"),Y,GGameUserSettingsIni);
    if(Mode>=0 && Mode<=int32(EWindowMode::Windowed) && X>0 && Y>0) {
        PersistMode(EWindowMode::Type(Mode),FIntPoint(X,Y));
        UGameUserSettings::RequestResolutionChange(X,Y,EWindowMode::Type(Mode),true);
    }
    EndJournal();
}

void ACircuitDriver::EndPlay(const EEndPlayReason::Type Reason)
{
    if(DisplayPreviewing())FinishDisplay(false);
    Super::EndPlay(Reason);
}
