#include "CircuitTransit.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "CircuitRoyale.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"

void ACircuitTransit::Capture(const TCHAR* Name)
{
    if(!PendingShot.IsEmpty()||!GEngine||!GetWorld()->GetGameViewport())return;
    PendingShot=Name;UGameViewportClient::OnScreenshotCaptured().AddUObject(this,&ACircuitTransit::SavePixels);
    FScreenshotRequest::RequestScreenshot(true);
}
void ACircuitTransit::SavePixels(int32 W,int32 H,const TArray<FColor>& Pixels)
{
    const auto Folder=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Playtests/Transit"));
    IFileManager::Get().MakeDirectory(*Folder,true);TArray64<uint8> Data;
    FImageUtils::PNGCompressImageArray(W,H,Pixels,Data);FFileHelper::SaveArrayToFile(Data,*FPaths::Combine(Folder,PendingShot+TEXT(".png")));
    PendingShot.Empty();UGameViewportClient::OnScreenshotCaptured().RemoveAll(this);
}
void ACircuitTransit::FinishCheck(bool Passed)
{
    auto* State=GetGameInstance()->GetSubsystem<UCircuitTransitSession>();if(State->CompletedTest)return;
    State->CompletedTest=true;State->Success=Passed;State->MenuSeconds=0;
    auto D=MakeShared<FJsonObject>();D->SetBoolField(TEXT("passed"),false);D->SetBoolField(TEXT("menuButton"),State->Dispatched);
    D->SetBoolField(TEXT("isolatedFromRoyale"),!GetWorld()->GetAuthGameMode<ACircuitRoyale>());
    D->SetNumberField(TEXT("boardings"),Boardings);D->SetNumberField(TEXT("exits"),Exits);
    D->SetNumberField(TEXT("cameraSwaps"),CameraSwaps);D->SetNumberField(TEXT("doorsOpened"),DoorsOpened);D->SetNumberField(TEXT("stopsServiced"),SeenStops);
    D->SetNumberField(TEXT("seconds"),Age);D->SetNumberField(TEXT("walkedMetres"),FootTravel);D->SetNumberField(TEXT("peakKmh"),PeakSpeed);
    D->SetNumberField(TEXT("travelMetres"),Bus?Bus->WheelTravel:0);D->SetNumberField(TEXT("step"),CheckStep);
    D->SetNumberField(TEXT("distanceToStop"),Bus?Distance():-1);
    if(Bus)D->SetStringField(TEXT("busLocation"),Bus->GetActorLocation().ToString());
    if(Operator)D->SetStringField(TEXT("operatorLocation"),Operator->GetActorLocation().ToString());
    auto Writer=TJsonWriterFactory<>::Create(&State->Report);FJsonSerializer::Serialize(D,Writer);ReturnToBriefing();
}

void ACircuitTransit::RunCheck(float Dt)
{
    if(FMath::FloorToInt((Age-Dt)/4)<FMath::FloorToInt(Age/4))UE_LOG(LogTemp,Display,TEXT("TRANSIT_CONTROL t=%.1f step=%d stop=%d kmh=%.2f distance=%.2f entry=%.1f door=%.2f bus=%s adult=%s shot=%s"),Age,CheckStep,Stop,Bus->Speed(),Distance(),FVector::Dist2D(Bus->Entry(),Operator->GetActorLocation()),Bus->DoorFraction,*Bus->GetActorLocation().ToString(),*Operator->GetActorLocation().ToString(),*PendingShot);
    StepAge+=Dt;auto Next=[this]{++CheckStep;StepAge=0;};
    if(Age>155){FinishCheck(false);return;}
    if(!PendingShot.IsEmpty())return;
    auto* PC=GetWorld()->GetFirstPlayerController();if(!PC)return;
    const float Photo=Film?2.25f:.6f;
    switch(CheckStep){
        case 0:
            if(StepAge>Photo+.4f){
                // A real third-person depot shot, looking across the boarding apron to the coach.
                Capture(TEXT("01-operator"));Next();
            }break;
        case 1:{
            if(!OnFoot){Next();break;}
            FVector Toward=(Bus->Entry()-Operator->GetActorLocation()).GetSafeNormal2D();
            if(FVector::Dist2D(Bus->Entry(),Operator->GetActorLocation())>146){Operator->AddMovementInput(Toward,1);break;}
            BoardOrExit();if(!OnFoot)Next();break;
        }
        case 2:
            if(StepAge>Photo){
                ACameraActor* Cam=GetWorld()->SpawnActor<ACameraActor>();
                const FVector Target=Bus->GetActorLocation()+FVector(0,0,145);
                const FVector Pos=Bus->GetActorTransform().TransformPositionNoScale(FVector(875,1130,308));
                Cam->SetActorLocationAndRotation(Pos,(Target-Pos).Rotation());Cam->GetCameraComponent()->FieldOfView=60;
                PC->SetViewTarget(Cam);Next();
            }break;
        case 3:
            if(StepAge>Photo){Bus->RecordWheelContacts(TEXT("parked"));Capture(TEXT("02-coach"));Next();}break;
        case 4:
            if(StepAge>Photo*.5f){
                PC->SetViewTarget(Bus);Bus->ToggleView();++CameraSwaps;Bus->Headlamps=true;Bus->Wipers=true;
                Bus->ToggleDoor();Next();
            }break;
        case 5:
            if(StepAge>Photo){Capture(TEXT("03-cockpit"));Next();}break;
        case 6:{
            if(Finished){Next();break;}
            if(Bus->DoorOpen){
                if(Distance()>8.5f){Bus->ToggleDoor();}else Bus->SetDrive(0,1,0);
                break;
            }
            const float D=Distance(),Kmh=Bus->Speed();
            const FVector Delta=Stops[Stop]-Bus->GetActorLocation();
            const float Turn=FMath::FindDeltaAngleDegrees(Bus->GetActorRotation().Yaw,Delta.Rotation().Yaw);
            const float GoalSpeed=FMath::Min(30.f,FMath::Sqrt(2*1.65f*FMath::Max(0.f,D-3.f))*3.6f);
            if(D<7.8f){Bus->SetDrive(0,1,0);if(Kmh<1.1f){Bus->ToggleDoor();++DoorsOpened;}}
            else Bus->SetDrive(Kmh<GoalSpeed?.85f:0.f,Kmh>GoalSpeed+1? .65f:0.f,FMath::Clamp(Turn/23.f,-.68f,.68f));
            if(Stop==1 && CameraSwaps==1 && D>26){
                Bus->ToggleView();++CameraSwaps;Capture(TEXT("04-on-route"));
            }
            break;
        }
        case 7:
            if(OnFoot){Next();break;}
            if(StepAge>Photo*.4f){if(Bus->Interior){Bus->ToggleView();++CameraSwaps;}BoardOrExit();if(OnFoot)Next();}break;
        case 8:
            if(StepAge>Photo*.5f){Bus->RecordWheelContacts(TEXT("terminus"));Capture(TEXT("05-complete"));Next();}break;
        default:
            if(StepAge>Photo)FinishCheck(Finished && SeenStops==3 && FootTravel>.5f && Boardings==1 && Exits==1 && CameraSwaps>=2 && PeakSpeed>8);
    }
}
