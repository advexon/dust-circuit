#include "CircuitHUD.h"
#include "CircuitRoyale.h"
#include "Containers/Ticker.h"
#include "Engine/World.h"
#include "GameFramework/PlayerInput.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "WheeledVehiclePawn.h"

void ACircuitDriver::RunControllerDriveCheck()
{
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this,
        [this,Deploy=false,Fired=false,FiredLoot=false,Released=false,Used=0,StartYaw=0.f,Changed=false,PressedMap=false,Opened=false,ChartClosed=false](float Dt) mutable {
        auto* Mode=GetWorld()->GetAuthGameMode<ACircuitRoyale>();
        if(!Mode)return true;
        auto Key=[this](FKey K,bool Down){
            InputKey(FInputKeyParams(K,Down?IE_Pressed:IE_Released,Down?1.:0.,true));
        };
        if(Mode->Stage==ECircuitStage::Selection){
            if(!Deploy && GetHUD() && GetHUD()->GetHitBoxWithName(TEXT("Deploy"))){
                Key(EKeys::Gamepad_FaceButton_Bottom,true);Deploy=true;
            }
            return true;
        }
        if(Mode->Stage!=ECircuitStage::Racing || Mode->Rigs.IsEmpty())return true;
        const auto& R=Mode->Rigs[0];
        const float Time=Mode->Clock;
        auto Axis=[this,Dt](FKey K,float Amount){InputKey(FInputKeyParams(K,Amount,Dt,1,true));};
        Axis(EKeys::Gamepad_RightTriggerAxis,Time<4.f?1.f:0.f);
        Axis(EKeys::Gamepad_LeftTriggerAxis,Time>=4.f && Time<5.5f?1.f:0.f);
        Axis(EKeys::Gamepad_LeftX,Time>=2.7f && Time<4.f?.65f:0.f);
        if(!Fired){
            StartYaw=R.Car->GetActorRotation().Yaw;Key(EKeys::Gamepad_RightShoulder,true);Fired=true;
        } else if(!Released && Time>.9f){Key(EKeys::Gamepad_RightShoulder,false);Released=true;}
        if(!FiredLoot && R.BoxesBroken>0){
            Key(EKeys::Gamepad_LeftShoulder,true);FiredLoot=true;
        } else if(FiredLoot && Time>4.5f)Key(EKeys::Gamepad_LeftShoulder,false);
        Changed|=FMath::Abs(FMath::FindDeltaAngleDegrees(StartYaw,R.Car->GetActorRotation().Yaw))>4;
        for(int I=0;I<4;++I)Used=FMath::Max(Used,R.ItemsUsed[I]);
        if(!PressedMap && Time>5.7f){
            Key(EKeys::Gamepad_Special_Left,true);PressedMap=true;
        } else if(!Opened && PressedMap && Mode->ShowAtlas) {
            Opened=true;Key(EKeys::Gamepad_Special_Left,false);
        } else if(Opened && !ChartClosed && Time>6.7f && Mode->ShowAtlas){
            Key(EKeys::Gamepad_FaceButton_Right,true);ChartClosed=true;
        }
        if(Time<8.f)return true;
        auto Report=MakeShared<FJsonObject>();
        Report->SetNumberField(TEXT("metres"),R.DistanceDriven/100.f);
        Report->SetNumberField(TEXT("standardShots"),R.StandardShots);
        Report->SetNumberField(TEXT("boxes"),R.BoxesBroken);
        Report->SetNumberField(TEXT("lootUsed"),Used);
        Report->SetBoolField(TEXT("turned"),Changed);
        Report->SetBoolField(TEXT("mapOpened"),Opened);
        Report->SetBoolField(TEXT("mapClosed"),ChartClosed && !Mode->ShowAtlas);
        FString Json;auto W=TJsonWriterFactory<>::Create(&Json);FJsonSerializer::Serialize(Report,W);
        const FString Dir=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Playtests/Preferences"));
        IFileManager::Get().MakeDirectory(*Dir,true);
        FFileHelper::SaveStringToFile(Json,*FPaths::Combine(Dir,TEXT("drive.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
        FPlatformMisc::RequestExit(false);return false;
    }));
}

