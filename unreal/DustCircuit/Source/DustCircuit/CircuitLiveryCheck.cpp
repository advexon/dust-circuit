#include "CircuitHUD.h"
#include "CircuitBodyDamage.h"
#include "CircuitLivery.h"
#include "CircuitRoyale.h"
#include "CircuitShowroom.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Containers/Ticker.h"
#include "Dom/JsonObject.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerInput.h"
#include "HAL/FileManager.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonSerializer.h"
#include "WheeledVehiclePawn.h"

namespace
{
void SaveLiveryReport(const FString& Folder,const TCHAR* Filename,const TSharedRef<FJsonObject>& Report)
{
    const FString Dir=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Playtests"),Folder);
    IFileManager::Get().MakeDirectory(*Dir,true);
    FString Json;
    auto Writer=TJsonWriterFactory<>::Create(&Json);
    FJsonSerializer::Serialize(Report,Writer);
    FFileHelper::SaveStringToFile(Json,*FPaths::Combine(Dir,Filename),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}

TSharedRef<FJsonObject> InspectBody(const FCircuitRig& Rig,int32 Expected)
{
    auto Report=MakeShared<FJsonObject>();
    const auto* Damage=Rig.BodyDamage.Get();
    const auto* Body=Rig.Car.IsValid()?UCircuitBodyDamage::FindChassis(Rig.Car.Get()):nullptr;
    Report->SetNumberField(TEXT("livery"),Damage?Damage->GetLivery():INDEX_NONE);
    Report->SetBoolField(TEXT("paintMatches"),CircuitLivery::Matches(Body,Expected));
    Report->SetBoolField(TEXT("wear"),Damage && Damage->HasVisibleWear());
    if(Body && Body->GetStaticMesh()){
        Report->SetStringField(TEXT("mesh"),Body->GetStaticMesh()->GetName());
        TArray<TSharedPtr<FJsonValue>> Materials;
        for(int32 Slot=0;Slot<Body->GetNumMaterials();++Slot)
            Materials.Add(MakeShared<FJsonValueString>(GetNameSafe(Body->GetMaterial(Slot))));
        Report->SetArrayField(TEXT("materials"),Materials);
    }
    return Report;
}
}

void ACircuitDriver::RunLiveryCheck()
{
    int32 Target=0;
    FParse::Value(FCommandLine::Get(),TEXT("CircuitLiveryGoal="),Target);
    const FString Folder=FString::Printf(TEXT("Liveries/%d"),Target);
    const bool CheckLive=FParse::Param(FCommandLine::Get(),TEXT("CircuitCheckLivePortrait"));
    auto Report=MakeShared<FJsonObject>();
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this,
        [this,Report,Folder,Target,CheckLive,MenuStep=0,RaceStep=0,Initial=int32(INDEX_NONE),
         PortraitWait=0.,Start=FVector::ZeroVector](float) mutable {
        auto* Match=GetWorld()->GetAuthGameMode<ACircuitRoyale>();
        if(!Match || !GetHUD())return true;
        auto Key=[this](FKey Button,bool Down){
            InputKey(FInputKeyParams(Button,Down?IE_Pressed:IE_Released,Down?1.:0.,Button.IsGamepadKey()));
        };
        if(Match->Stage==ECircuitStage::Selection){
            if(!GetHUD()->GetHitBoxWithName(TEXT("Deploy")))return true;
            const int32 Selected=Match->GetSelectedLivery();
            if(MenuStep==4){
                bool Live=false;
                for(TActorIterator<ACircuitShowroom> Studio(GetWorld());Studio;++Studio)
                    Live|=Studio->IsShowingLivery(Target);
                const double Now=FPlatformTime::Seconds();
                if(PortraitWait==0.)PortraitWait=Now;
                if(CheckLive && !Live && Now-PortraitWait<12.)return true;
                Report->SetBoolField(TEXT("livePortrait"),Live);
            }
            switch(MenuStep++){
            case 0:{
                Initial=Selected;
                Report->SetNumberField(TEXT("initial"),Initial);
                int32 Count=0;
                for(int32 Id=0;Id<CircuitLivery::Count;++Id)
                    if(GetHUD()->GetHitBoxWithName(*FString::Printf(TEXT("Livery_%d"),Id)))++Count;
                Report->SetNumberField(TEXT("swatches"),Count);
                Key(EKeys::C,true);
                break;
            }
            case 1:
                Key(EKeys::C,false);
                Report->SetBoolField(TEXT("keyboard"),Selected==(Initial+1)%CircuitLivery::Count);
                Key(EKeys::Gamepad_FaceButton_Left,true);
                break;
            case 2:
                Key(EKeys::Gamepad_FaceButton_Left,false);
                Report->SetBoolField(TEXT("gamepad"),Selected==(Initial+2)%CircuitLivery::Count);
                Report->SetBoolField(TEXT("click"),Match->TestClick(*FString::Printf(TEXT("Livery_%d"),Target)));
                break;
            case 4:
                Report->SetNumberField(TEXT("selected"),Selected);
                Match->TestCapture(TEXT("briefing"),*Folder);
                break;
            case 5:
                if(CheckLive){
                    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this,
                        [this,Elapsed=0.f](float Dt) mutable {
                            Elapsed+=Dt;
                            InputKey(FInputKeyParams(EKeys::Gamepad_RightX,Elapsed<.85f?1.f:0.f,Dt,1,true));
                            return Elapsed<.85f;
                        }));
                }
                break;
            case 9:
                if(CheckLive) Match->TestCapture(TEXT("inspection"),*Folder);
                break;
            }
            if(MenuStep==(CheckLive?12:7)){
                SaveLiveryReport(Folder,TEXT("menu.json"),Report);
                Match->TestClick(TEXT("Deploy"));
            }
            return true;
        }
        if(Match->Stage!=ECircuitStage::Racing || Match->Rigs.IsEmpty())return true;
        const auto& Player=Match->Rigs[0];
        auto* Car=Player.Car.Get();
        auto* Damage=Player.BodyDamage.Get();
        if(!Car || !Damage)return true;
        switch(RaceStep++){
        case 0:{
            Report->SetBoolField(TEXT("possessed"),GetPawn()==Car);
            Report->SetObjectField(TEXT("clean"),InspectBody(Player,Target));
            TArray<TSharedPtr<FJsonValue>> Rivals;
            for(int32 I=1;I<Match->Rigs.Num();++I){
                const auto& Rig=Match->Rigs[I];
                Rivals.Add(MakeShared<FJsonValueObject>(InspectBody(Rig,Rig.BodyDamage.IsValid()?Rig.BodyDamage->GetLivery():INDEX_NONE)));
            }
            Report->SetArrayField(TEXT("opponents"),Rivals);
            auto* PhotoCamera=GetWorld()->SpawnActor<ACameraActor>();
            const auto Pose=Car->GetActorTransform();
            const auto Eye=Pose.TransformPosition(FVector(485,-540,265));
            PhotoCamera->SetActorLocationAndRotation(Eye,(Pose.TransformPosition(FVector(0,0,76))-Eye).Rotation());
            PhotoCamera->GetCameraComponent()->SetFieldOfView(49.f);
            GetHUD()->bShowHUD=false;
            SetViewTarget(PhotoCamera);
            break;
        }
        case 2: Match->TestCapture(TEXT("body"),*Folder);break;
        case 3:
            Damage->Mark(Car->GetActorTransform().TransformPosition(FVector(156,-40,73)),25.f);
            Report->SetObjectField(TEXT("dented"),InspectBody(Player,Target));
            break;
        case 4: Match->TestCapture(TEXT("dented"),*Folder);break;
        case 5:
            Damage->SetHull(100.f,25.f);
            Report->SetObjectField(TEXT("repaired"),InspectBody(Player,Target));
            break;
        case 6:
            SetViewTarget(Car);
            GetHUD()->bShowHUD=true;
            Start=Car->GetActorLocation();
            Key(EKeys::W,true);
            break;
        case 14:
            Key(EKeys::W,false);
            Report->SetNumberField(TEXT("metresDriven"),FVector::Dist2D(Start,Car->GetActorLocation())*.01);
            Match->TestCapture(TEXT("driving"),*Folder);
            break;
        case 16:
            SaveLiveryReport(Folder,TEXT("race.json"),Report);
            FPlatformMisc::RequestExit(false);
            return false;
        }
        return true;
    }),.32f);
}
