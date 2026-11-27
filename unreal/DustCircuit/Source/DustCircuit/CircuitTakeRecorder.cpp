#include "CircuitTakeRecorder.h"
#include "CircuitRoyale.h"
#include "AudioMixerBlueprintLibrary.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "UnrealClient.h"
#if WITH_EDITOR
#include "ShaderCompiler.h"
#endif

void FCircuitTakeRecorder::Startup()
{
    if(!FParse::Value(FCommandLine::Get(),TEXT("CircuitRecord="),Mode) ||
       (!Mode.Equals(TEXT("race"),ESearchCase::IgnoreCase) && !Mode.Equals(TEXT("menu"),ESearchCase::IgnoreCase)
          && !Mode.Equals(TEXT("transit"),ESearchCase::IgnoreCase))) return;
    // Offscreen captures use a private profile and should have the same mix as a focused game.
    FApp::SetUnfocusedVolumeMultiplier(1.f);
    FParse::Value(FCommandLine::Get(),TEXT("CircuitRecordSeconds="),Duration);
    Duration=FMath::Clamp(Duration,3.f,40.f);
    Folder=FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Playtests/Take")));
    if(IFileManager::Get().FileExists(*FPaths::Combine(Folder,TEXT("frames.csv")))) return;
    if(!IFileManager::Get().MakeDirectory(*Folder,true)) return;
    TickHandle=FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this,&FCircuitTakeRecorder::Sample));
}

bool FCircuitTakeRecorder::Sample(float)
{
    const double Now=FPlatformTime::Seconds();
    if(FinishedAt>=0){
        const bool AudioReady=IFileManager::Get().FileSize(*FPaths::Combine(Folder,TEXT("master.wav")))>128;
        if((AudioReady && Now-FinishedAt>.8) || Now-FinishedAt>8){
            // Only the opt-in capture process terminates here. Both the frame index and WAV have been flushed.
            FPlatformMisc::RequestExitWithStatus(true,AudioReady && FrameCount>=8?0:2);
            return false;
        }
        return true;
    }
    if(StartedAt<0){
        auto* World=GEngine && GEngine->GameViewport?GEngine->GameViewport->GetWorld():nullptr;
        auto* Authority=World?World->GetAuthGameMode():nullptr;
        if(!Authority) return true;
        const bool Transit=Authority->GetClass()->GetName().Contains(TEXT("CircuitTransit"));
        const auto* Game=Cast<ACircuitRoyale>(Authority);
        const bool Ready=Mode.Equals(TEXT("menu"),ESearchCase::IgnoreCase)?Game && Game->Stage==ECircuitStage::Selection:
            Mode.Equals(TEXT("transit"),ESearchCase::IgnoreCase)?Transit:
            !Transit && Game && Game->Stage==ECircuitStage::Racing && Game->Clock>=.25f;
        if(!Ready) return true;
        if(ReadyAt<0) ReadyAt=Now;
        if(Mode.Equals(TEXT("menu"),ESearchCase::IgnoreCase)){
            if(Now-ReadyAt<1.0) return true;
#if WITH_EDITOR
            if(GShaderCompilingManager && GShaderCompilingManager->IsCompiling()) return true;
#endif
        }
        RecordingWorld=World;
        StartedAt=Now; NextAt=Now;
        Frames=TEXT("file,seconds\n");
        PixelHandle=UGameViewportClient::OnScreenshotCaptured().AddRaw(this,&FCircuitTakeRecorder::OnPixels);
        UAudioMixerBlueprintLibrary::StartRecordingOutput(World,Duration+1.f);
    }
    if(Now-StartedAt>=Duration || !RecordingWorld.IsValid()){Finish();return true;}
    if(Requested && !FScreenshotRequest::IsScreenshotRequested() && Now-LastRequestAt>.25){
        Requested=false; ++MissedReadbacks;
    }
    if(Now>=NextAt && !Requested && !FScreenshotRequest::IsScreenshotRequested()){
        Requested=true; LastRequestAt=Now; NextAt=Now+(1./30.);
        FScreenshotRequest::RequestScreenshot(MissedReadbacks<2);
    }
    return true;
}

void FCircuitTakeRecorder::OnPixels(int32 W,int32 H,const TArray<FColor>& Pixels)
{
    if(!Requested || W<=0 || H<=0) return;
    Requested=false;
    const double At=FPlatformTime::Seconds()-StartedAt;
    const FString Name=FString::Printf(TEXT("frame_%05d.jpg"),FrameCount);
    TArray64<uint8> Encoded;
    if(FImageUtils::CompressImage(Encoded,TEXT("jpg"),FImageView(Pixels.GetData(),W,H),90)
        && FFileHelper::SaveArrayToFile(Encoded,*FPaths::Combine(Folder,Name))){
        Frames+=FString::Printf(TEXT("%s,%.6f\n"),*Name,At);
        ++FrameCount;
    }
}

void FCircuitTakeRecorder::Finish()
{
    FinishedAt=FPlatformTime::Seconds();
    if(PixelHandle.IsValid()){UGameViewportClient::OnScreenshotCaptured().Remove(PixelHandle);PixelHandle.Reset();}
    if(auto* World=RecordingWorld.Get())
        UAudioMixerBlueprintLibrary::StopRecordingOutput(World,EAudioRecordingExportType::WavFile,TEXT("master"),Folder);
    FFileHelper::SaveStringToFile(Frames,*FPaths::Combine(Folder,TEXT("frames.csv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}

void FCircuitTakeRecorder::Shutdown()
{
    if(TickHandle.IsValid()) FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);
    if(PixelHandle.IsValid()) UGameViewportClient::OnScreenshotCaptured().Remove(PixelHandle);
}
