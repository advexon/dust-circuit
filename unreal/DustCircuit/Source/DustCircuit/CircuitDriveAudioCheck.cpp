#include "CircuitRoyale.h"
#include "CircuitDriveAudio.h"
#include "CircuitRoadRoute.h"
#include "AudioMixerBlueprintLibrary.h"
#include "ChaosWheeledVehicleMovementComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "WheeledVehiclePawn.h"

void ACircuitRoyale::TickDriveAudioCheck(float Dt)
{
    const FString Folder=FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Playtests"),RunName));
    const double Now=FPlatformTime::Seconds();
    if(DriveAudioFinished>0){
        const int64 Bytes=IFileManager::Get().FileSize(*FPaths::Combine(Folder,TEXT("master.wav")));
        if(Now-DriveAudioFinished>1.0 && Bytes>10000) FPlatformMisc::RequestExit(false);
        else if(Now-DriveAudioFinished>10.) FPlatformMisc::RequestExitWithStatus(false,2);
        return;
    }
    auto* Car=Rigs[0].Car.Get();
    auto* Move=CastChecked<UChaosWheeledVehicleMovementComponent>(Car->GetVehicleMovementComponent());
    if(DriveAudioStart==0){
        if(Venue<0 || Venue>2){FPlatformMisc::RequestExitWithStatus(false,3);return;}
        // Follow a long surveyed road edge, or a parallel untreated shoulder.
        // Require a chassis-width clear strip of actual district mesh before moving the car.
        const FVector2D DistrictCenters[]={{-4500,-3500},{5000,8500},{4500,-3500}};
        const FVector2D OuterSites[]={{-60500,-38000},{-69800,-13200},{-60600,-44500}};
        const FVector2D Center=DistrictCenters[Venue], Axis=(OuterSites[Venue]-Center).GetSafeNormal();
        const FVector2D Right(-Axis.Y,Axis.X);
        const bool Pavement=Venue==2;
        bool Found=false;
        for(int I=0;I<12 && !Found;++I){
            const float Offset=Pavement ? 0.f : (I%2?-1.f:1.f)*(3200.f+1100.f*(I%3));
            const FVector2D From=Center+Axis*(12500.+(I/2)*4800.)+Right*Offset;
            FVector Start;
            if(!BareRoad(From,Start)) continue;
            FVector Last=Start;
            bool Clear=true;
            for(int M=0;M<=210 && Clear;M+=5){
                const FVector2D XY=From+Axis*(M*100.);
                for(float Side:{-180.f,0.f,180.f}){
                    FVector Ground;
                    const FVector2D Point=XY+Right*Side;
                    if(!BareRoad(Point,Ground) || FMath::Abs(Ground.Z-Last.Z)>200. ||
                       (Pavement && FCircuitRoadPlanner::RoadCoverage(Venue,Point)<.65f) ||
                       (!Pavement && FCircuitRoadPlanner::RoadCoverage(Venue,Point)>.22f)){Clear=false;break;}
                    if(Side==0.f) Last=Ground;
                }
            }
            if(!Clear) continue;
            Found=true;
            DriveAudioHeading=FVector(Axis,0.);
            Car->SetActorLocationAndRotation(Start+FVector(0,0,80),DriveAudioHeading.Rotation(),false,nullptr,ETeleportType::TeleportPhysics);
            Car->GetMesh()->SetPhysicsLinearVelocity(FVector::ZeroVector);
            Car->GetMesh()->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
        }
        if(!Found){FPlatformMisc::RequestExitWithStatus(false,4);return;}
        Move->SetUseAutomaticGears(true);
        Move->SetTargetGear(1,true);
        FApp::SetUnfocusedVolumeMultiplier(1.f);
        IFileManager::Get().MakeDirectory(*Folder,true);
        DriveAudioSamples=TEXT("seconds,wallSeconds,speedKmh,rpm,gear,pedal,grounded,roadCoverage,shifts");
        for(int I=0;I<8;++I) DriveAudioSamples+=FString::Printf(TEXT(",gain%d,pitch%d,playing%d"),I,I,I);
        DriveAudioSamples+=TEXT("\n");
        DriveAudioStart=Now;
        UAudioMixerBlueprintLibrary::StartRecordingOutput(this,17.f);
    }
    Clock+=Dt;
    const float Pedal=Clock>=2.f && Clock<8.f ? 1.f : 0.f;
    const bool Handbrake=Clock>=9.5f && Clock<10.2f;
    Move->SetThrottleInput(Pedal);
    // The player vehicle treats a held brake at rest as a request for reverse.
    // Hold the parking brake for the idle measurement and engage it again at walking speed.
    const bool LowSpeed=Car->GetVelocity().SizeSquared2D()<FMath::Square(160.);
    Move->SetBrakeInput(Clock>=10.2f && !LowSpeed ? 1.f : 0.f);
    Move->SetHandbrakeInput(Clock<1.9f || Handbrake || (Clock>=10.2f && LowSpeed));
    const double Error=FMath::FindDeltaAngleDegrees(Car->GetActorRotation().Yaw,DriveAudioHeading.Rotation().Yaw);
    Move->SetSteeringInput(Handbrake?.36f:FMath::Clamp(float(Error*.034),-.35f,.35f));
    SampleTires();
    if(Clock>=NextDriveAudioSample){
        NextDriveAudioSample=Clock+.045f;
        int Contacts=0;
        float Coverage=0.f;
        for(int I=0;I<Move->GetNumWheels();++I){
            const auto& Wheel=Move->GetWheelState(I);
            if(!Wheel.bInContact) continue;
            ++Contacts;
            Coverage+=FCircuitRoadPlanner::RoadCoverage(Venue,FVector2D(Wheel.ContactPoint));
        }
        auto* Audio=Car->FindComponentByClass<UCircuitDriveAudio>();
        DriveAudioSamples+=FString::Printf(TEXT("%.4f,%.4f,%.3f,%.1f,%d,%.2f,%d,%.3f,%d"),
            Clock,Now-DriveAudioStart,Car->GetVelocity().Size2D()*.036,Move->GetEngineRotationSpeed(),
            Move->GetCurrentGear(),Move->GetThrottleInput(),Contacts,Contacts?Coverage/Contacts:0.f,Audio?Audio->ShiftCount():0);
        for(int I=0;I<8;++I) DriveAudioSamples+=FString::Printf(TEXT(",%.5f,%.5f,%d"),
            Audio?Audio->VoiceGain(I):0.f,Audio?Audio->VoicePitch(I):0.f,Audio && Audio->IsVoicePlaying(I)?1:0);
        DriveAudioSamples+=TEXT("\n");
    }
    if(Clock>=13.f){
        UAudioMixerBlueprintLibrary::StopRecordingOutput(this,EAudioRecordingExportType::WavFile,TEXT("master"),Folder);
        FFileHelper::SaveStringToFile(DriveAudioSamples,*FPaths::Combine(Folder,TEXT("drive.csv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
        DriveAudioFinished=Now;
    }
}
