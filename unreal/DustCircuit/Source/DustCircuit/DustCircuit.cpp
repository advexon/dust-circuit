#include "Modules/ModuleManager.h"

#if WITH_EDITOR
#include "Engine/GameViewportClient.h"
#include "HAL/FileManager.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

class FDustCircuitEditorModule : public FDefaultGameModuleImpl
{
public:
    void StartupModule() override
    {
        if (FParse::Param(FCommandLine::Get(), TEXT("DUMPMOVIE")) &&
            FParse::Value(FCommandLine::Get(), TEXT("CircuitFootage="), OutputDirectory) &&
            IFileManager::Get().MakeDirectory(*OutputDirectory, true))
        {
            CaptureHandle = UGameViewportClient::OnScreenshotCaptured().AddRaw(this, &FDustCircuitEditorModule::CaptureFrame);
        }
    }

    void ShutdownModule() override
    {
        if (CaptureHandle.IsValid())
            UGameViewportClient::OnScreenshotCaptured().Remove(CaptureHandle);
    }

private:
    void CaptureFrame(int32 Width, int32 Height, const TArray<FColor>& Pixels)
    {
        TArray64<uint8> Encoded;
        const FImageView Image(Pixels.GetData(), Width, Height);
        const FString Filename = FPaths::Combine(OutputDirectory, FString::Printf(TEXT("take_%06d.jpg"), Frame++));
        if (!FImageUtils::CompressImage(Encoded, TEXT("jpg"), Image, 94) ||
            !FFileHelper::SaveArrayToFile(Encoded, *Filename))
        {
            UE_LOG(LogTemp, Error, TEXT("Could not write trailer frame %s"), *Filename);
            FPlatformMisc::RequestExitWithStatus(false, 1);
        }
    }
    FString OutputDirectory;
    FDelegateHandle CaptureHandle;
    int32 Frame = 0;
};

IMPLEMENT_PRIMARY_GAME_MODULE(FDustCircuitEditorModule, DustCircuit, "DustCircuit");
#else
IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl, DustCircuit, "DustCircuit");
#endif
