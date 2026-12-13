#include "CircuitHUD.h"
#include "CircuitMountainCamera.h"
#include "CircuitRoyale.h"
#include "Camera/CameraComponent.h"
#include "Containers/Ticker.h"
#include "Dom/JsonObject.h"
#include "Engine/World.h"
#include "GameFramework/PlayerInput.h"
#include "HAL/FileManager.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonSerializer.h"
#include "WheeledVehiclePawn.h"

void ACircuitDriver::RunLookCheck()
{
    int32 District=0;
    FParse::Value(FCommandLine::Get(),TEXT("CircuitLookVenue="),District);
    if(District<0 || District>=ACircuitRoyale::VenueCount()) {
        FPlatformMisc::RequestExitWithStatus(false,1);
        return;
    }
    auto Report=MakeShared<FJsonObject>();
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this,
        [this,Report,District,Launched=false,Step=0,Frames=0,Elapsed=0.f,Held=FKey(),PendingMouse=0.](float Dt) mutable {
        auto* Race=GetWorld()->GetAuthGameMode<ACircuitRoyale>();
        auto* View=Cast<ACircuitMountainCamera>(PlayerCameraManager);
        if(!Race || !View) return true;
        if(Race->Stage==ECircuitStage::Selection) {
            if(!Launched && GetHUD() && GetHUD()->GetHitBoxWithName(TEXT("Deploy"))) {
                Launched=true;
                Race->SelectVenue(District);
                Race->OpenDistrict(District,true);
            }
            return true;
        }
        if(Race->Stage!=ECircuitStage::Racing || Race->Rigs.IsEmpty()) return true;
        auto* Car=Race->Rigs[0].Car.Get();
        if(!Car || GetViewTarget()!=Car) return true;
        if(Held.IsValid()) {
            InputKey(FInputKeyParams(Held,IE_Released,0.,false));
            Held=FKey();
        }
        // A screenshot is captured at the next draw. Send new input only afterwards.
        if(PendingMouse!=0.) {
            InputKey(FInputKeyParams(EKeys::MouseY,PendingMouse,Dt,1,false));
            PendingMouse=0.;
        }
        // Let the input stack, Blueprint camera switch and final rendered POV settle.
        Elapsed+=Dt;
        if(++Frames<5 || Elapsed<(Step==0?.70f:.36f)) return true;
        Frames=0;
        Elapsed=0;
        auto Press=[this,&Held](FKey Button) {
            Held=Button;
            InputKey(FInputKeyParams(Button,IE_Pressed,1.,false));
        };
        auto Mouse=[&PendingMouse](double Counts) { PendingMouse=Counts; };
        auto Sample=[&](const TCHAR* Label,bool Capture=false) {
            auto State=MakeShared<FJsonObject>();
            State->SetNumberField(TEXT("offset"),View->VerticalLook());
            State->SetNumberField(TEXT("pitch"),FRotator::NormalizeAxis(View->GetCameraRotation().Pitch));
            State->SetBoolField(TEXT("chart"),Race->ShowAtlas);
            State->SetBoolField(TEXT("cursor"),bShowMouseCursor);
            TInlineComponentArray<UCameraComponent*> Cameras(Car);
            for(auto* Lens:Cameras)
                if(Lens->IsActive()) State->SetStringField(TEXT("camera"),Lens->GetName());
            Report->SetObjectField(Label,State);
            if(Capture) Race->TestCapture(Label,TEXT("MouseLook"));
        };
        switch(Step++) {
        case 0: Sample(TEXT("normal"),true); Mouse(180.); break;
        case 1: Sample(TEXT("up"),true); Mouse(-400.); break;
        case 2: Sample(TEXT("down"),true); break;
        case 3: Press(EKeys::MiddleMouseButton); break;
        case 4: Sample(TEXT("reset")); Press(EKeys::V); break;
        case 5: Sample(TEXT("chart")); Mouse(320.); break;
        case 6: Sample(TEXT("chartMoved")); Press(EKeys::V); break;
        case 7: Sample(TEXT("closed")); Press(EKeys::Tab); break;
        case 8: Sample(TEXT("hood"),true); Mouse(180.); break;
        case 9: Sample(TEXT("hoodUp"),true); Mouse(-400.); break;
        case 10: Sample(TEXT("hoodDown"),true); break;
        case 11: Press(EKeys::MiddleMouseButton); break;
        case 12: Sample(TEXT("hoodReset")); Press(EKeys::Tab); break;
        case 13: Sample(TEXT("back")); Mouse(1600.); break;
        case 14: Sample(TEXT("maxUp")); Mouse(-3000.); break;
        case 15: Sample(TEXT("maxDown")); Press(EKeys::MiddleMouseButton); break;
        default: {
            Sample(TEXT("final"));
            Report->SetNumberField(TEXT("venue"),Race->Venue);
            Report->SetBoolField(TEXT("alive"),Race->Rigs[0].Alive());
            const FString Dir=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Playtests/MouseLook"));
            IFileManager::Get().MakeDirectory(*Dir,true);
            FString Json;
            auto Writer=TJsonWriterFactory<>::Create(&Json);
            FJsonSerializer::Serialize(Report,Writer);
            FFileHelper::SaveStringToFile(Json,*FPaths::Combine(Dir,TEXT("look.json")),
                FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
            FPlatformMisc::RequestExit(false);
            return false;
        }
        }
        return true;
    }));
}
