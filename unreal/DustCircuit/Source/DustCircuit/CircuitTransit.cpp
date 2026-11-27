#include "CircuitTransit.h"
#include "CircuitPractice.h"
#include "CircuitRoyale.h"
#include "CircuitRouteCard.h"
#include "CircuitTransitSound.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Canvas.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"

namespace
{
const FName DepotMap(TEXT("/Game/DustCircuit/Districts/Royale/CinderBasin"));
const TCHAR* Names[]={TEXT("Quarry gate"),TEXT("Fleet service bay"),TEXT("Cinder Valley terminus")};
FString ProofFolder(){return FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Playtests/Transit"));}
void SaveReport(TSharedRef<FJsonObject> Data)
{
    IFileManager::Get().MakeDirectory(*ProofFolder(),true);
    FString Json;auto Writer=TJsonWriterFactory<>::Create(&Json);FJsonSerializer::Serialize(Data,Writer);
    FFileHelper::SaveStringToFile(Json,*FPaths::Combine(ProofFolder(),TEXT("transit.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}
bool Ground(UPrimitiveComponent* Terrain,FVector XY,FVector& Out)
{
    if(!Terrain)return false;
    FHitResult Hit;const float Z=Terrain->Bounds.Origin.Z;
    if(!Terrain->LineTraceComponent(Hit,FVector(XY.X,XY.Y,Z+12000),FVector(XY.X,XY.Y,Z-12000),FCollisionQueryParams(SCENE_QUERY_STAT(CoachRoad),true)))return false;
    Out=Hit.ImpactPoint;return true;
}
}
ACircuitTransit::ACircuitTransit()
{
    PrimaryActorTick.bCanEverTick=true;DefaultPawnClass=nullptr;HUDClass=ACircuitTransitHUD::StaticClass();
}
void ACircuitTransit::Open(ACircuitRoyale& Menu)
{
    if(Menu.GetNetMode()!=NM_Standalone||Menu.Stage!=ECircuitStage::Selection)return;
    auto* State=Menu.GetGameInstance()->GetSubsystem<UCircuitPracticeSession>();
    State->District=Menu.SelectedVenue;State->Mode=Menu.Format;State->Pin=Menu.Waypoint;State->Restore=true;
    UGameplayStatics::OpenLevel(&Menu,DepotMap,true,TEXT("game=/Script/DustCircuit.CircuitTransit"));
}
bool ACircuitTransit::CheckMenu(ACircuitRoyale& Menu)
{
    if(!FParse::Param(FCommandLine::Get(),TEXT("CircuitTransitCheck")))return false;
    auto* State=Menu.GetGameInstance()->GetSubsystem<UCircuitTransitSession>();
    State->MenuSeconds+=Menu.GetWorld()->GetDeltaSeconds();if(State->MenuSeconds<.65f)return true;
    if(State->CompletedTest){
        TSharedPtr<FJsonObject> Data;auto Reader=TJsonReaderFactory<>::Create(State->Report);
        if(FJsonSerializer::Deserialize(Reader,Data)&&Data){
            const auto* Orig=Menu.GetGameInstance()->GetSubsystem<UCircuitPracticeSession>();
            const bool Restored=Menu.SelectedVenue==Orig->District && Menu.Format==Orig->Mode && Menu.Waypoint==Orig->Pin;
            Data->SetBoolField(TEXT("returnedToBriefing"),Restored);Data->SetBoolField(TEXT("passed"),State->Success && Restored);SaveReport(Data.ToSharedRef());
        }
        FPlatformMisc::RequestExit(false);return true;
    }
    if(State->Dispatched)return true;
    auto* PC=Menu.GetWorld()->GetFirstPlayerController();auto* Hud=PC?PC->GetHUD():nullptr;
    const auto* Box=Hud?Hud->GetHitBoxWithName(TEXT("TransitShift")):nullptr;
    if(Box){
        int32 W=0,H=0;PC->GetViewportSize(W,H);
        for(int32 Y=0;Y<H;Y+=5)for(int32 X=0;X<W;X+=5)if(Box->Contains({double(X),double(Y)})){
            State->Dispatched=Hud->UpdateAndDispatchHitBoxClickEvents({double(X),double(Y)},IE_Pressed);return true;
        }
    }
    if(State->MenuSeconds>12){auto D=MakeShared<FJsonObject>();D->SetBoolField(TEXT("menuButton"),false);SaveReport(D);FPlatformMisc::RequestExit(false);}
    return true;
}

void ACircuitTransit::BeginPlay()
{
    Super::BeginPlay();IsTest=FParse::Param(FCommandLine::Get(),TEXT("CircuitTransitCheck"));Film=FParse::Param(FCommandLine::Get(),TEXT("CircuitTransitFilm"));
}

bool ACircuitTransit::Setup()
{
    auto* PC=GetWorld()->GetFirstPlayerController();if(!PC)return false;
    UStaticMeshComponent* Terrain=nullptr;FCollisionQueryParams PropsQuery(SCENE_QUERY_STAT(CoachLaneSurvey),false);
    for(TActorIterator<AActor> It(GetWorld());It;++It)if(It->ActorHasTag(TEXT("DistrictGround"))){
        Terrain=It->FindComponentByClass<UStaticMeshComponent>();PropsQuery.AddIgnoredActor(*It);
    }
    FVector RoadStart(-60500,-38000,0);RouteForward=FVector(24590,-21400,0).GetSafeNormal();
    const FVector Right(-RouteForward.Y,RouteForward.X,0);
    const auto Heading=RouteForward.Rotation();FVector GroundStart;bool Found=false;
    // Survey the real road, including the bus overhang, before installing this shift.
    for(float Advance : {2300.f,4200.f,6400.f,8600.f}){
        for(float Lateral : {175.f,-175.f,430.f,-430.f,740.f,-740.f}){
            FVector Sample=RoadStart+RouteForward*Advance+Right*Lateral;FVector Prev=FVector::ZeroVector;
            if(!Ground(Terrain,Sample,GroundStart))continue;
            Found=true;
            for(int I=-1;I<=25;++I){
                FVector Here;
                if(!Ground(Terrain,Sample+RouteForward*(I*650.f),Here) || (I>=0 && FMath::Abs(Here.Z-Prev.Z)>118)){Found=false;break;}
                if(GetWorld()->OverlapBlockingTestByChannel(Here+FVector(0,0,160),Heading.Quaternion(),ECC_Visibility,FCollisionShape::MakeBox(FVector(325,151,115)),PropsQuery)){Found=false;break;}
                Prev=Here;
            }
            if(Found)break;
        }
        if(Found)break;
    }
    if(!Found)return false;
    FActorSpawnParameters P;P.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    Bus=GetWorld()->SpawnActor<ACircuitTransitBus>(ACircuitTransitBus::StaticClass(),GroundStart+FVector(0,0,32),Heading,P);
    if(!Bus)return false;
    Bus->SetContactSurface(Terrain);
    for(const float Along : {3900.f,9100.f,14700.f}){
        FVector Point;if(!Ground(Terrain,GroundStart+RouteForward*Along,Point))return false;Stops.Add(Point);
    }
    FVector Spawn;Ground(Terrain,Bus->Entry()+Right*220-RouteForward*135,Spawn);
    Operator=GetWorld()->SpawnActor<ACircuitTransitOperator>(ACircuitTransitOperator::StaticClass(),Spawn+FVector(0,0,90),(Bus->Entry()-Spawn).Rotation(),P);
    if(!Operator)return false;
    const FRotator View=(Bus->Entry()+FVector(0,0,100)-Operator->GetActorLocation()).Rotation();
    PC->Possess(Operator);PC->SetControlRotation({-9,View.Yaw,0});PC->SetInputMode(FInputModeGameOnly());PC->bShowMouseCursor=false;
    Bus->ToggleDoor();DoorsOpened=1;LastFoot=Operator->GetActorLocation();return true;
}
void ACircuitTransit::BoardOrExit()
{
    auto* PC=GetWorld()->GetFirstPlayerController();if(!PC || !Bus || !Operator || StepThrough>0 || !Bus->DoorOpen || Bus->DoorFraction<.86 || Bus->Speed()>2)return;
    if(OnFoot){
        if(FVector::Dist2D(Operator->GetActorLocation(),Bus->Entry())>215.f)return;
        GettingOn=true;StepThrough=.001f;StepFrom=Operator->GetActorLocation();StepTo=Bus->GetActorTransform().TransformPositionNoScale({304,87,164});
        Operator->SetActorEnableCollision(false);Operator->GetCharacterMovement()->DisableMovement();
    }else{
        const FVector ExitPoint=Bus->BoardingGround();FVector Foot=ExitPoint;
        FCollisionQueryParams Q(SCENE_QUERY_STAT(CoachDoorGround),false);Q.AddIgnoredActor(Bus);Q.AddIgnoredActor(Operator);
        FHitResult H;if(!GetWorld()->LineTraceSingleByChannel(H,ExitPoint+FVector(0,0,180),ExitPoint-FVector(0,0,340),ECC_Visibility,Q))return;
        Foot=H.ImpactPoint+FVector(0,0,Operator->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+4);
        if(GetWorld()->OverlapBlockingTestByChannel(Foot,FQuat::Identity,ECC_Pawn,FCollisionShape::MakeCapsule(31,83),Q))return;
        if(Bus->Interior)Bus->ToggleView();Bus->SetDrive(0,1,0);Bus->SetOperatorVisible(false);
        GettingOn=false;StepThrough=.001f;StepFrom=Bus->GetActorTransform().TransformPositionNoScale({304,87,164});StepTo=Foot;
        Operator->SetActorLocation(StepFrom);Operator->SetVisibleOnFoot(true);Operator->SetActorEnableCollision(false);Operator->GetCharacterMovement()->DisableMovement();
    }
}
void ACircuitTransit::AdvanceBoarding(float Dt)
{
    auto* PC=GetWorld()->GetFirstPlayerController();if(!PC)return;
    Operator->ClimbingSteps=true;StepThrough=FMath::Min(1.f,StepThrough+Dt/1.0f);
    const float T=FMath::SmoothStep(0.f,1.f,StepThrough);
    const FVector Curve=FMath::Lerp(StepFrom,StepTo,T)+FVector(0,0,6*FMath::Sin(PI*T));
    Operator->SetActorLocationAndRotation(Curve,(StepTo-StepFrom).GetSafeNormal2D().Rotation(),false,nullptr,ETeleportType::TeleportPhysics);
    if(StepThrough<1)return;
    StepThrough=0;Operator->ClimbingSteps=false;
    if(GettingOn){
        Operator->SetVisibleOnFoot(false);PC->Possess(Bus);PC->SetControlRotation(Bus->GetActorRotation());Bus->SetOperatorVisible(true);OnFoot=false;++Boardings;
    }else{
        Operator->SetVisibleOnFoot(true);PC->Possess(Operator);PC->SetControlRotation({-7,(Bus->Entry()-StepTo).Rotation().Yaw,0});OnFoot=true;++Exits;LastFoot=StepTo;
    }
}
float ACircuitTransit::Distance() const{return Stops.IsValidIndex(Stop) && Bus ? FVector::Dist2D(Stops[Stop],Bus->GetActorLocation())*.01f:0;}
FString ACircuitTransit::StopName() const{return Finished?TEXT("Shift complete"):Stops.IsValidIndex(Stop)?Names[Stop]:TEXT("Cinder Valley depot");}
FString ACircuitTransit::Prompt() const
{
    if(Finished)return TEXT("Service complete. Park here or return to briefing with M.");
    if(OnFoot)return Bus && FVector::Dist2D(Operator->GetActorLocation(),Bus->Entry())<215 && Bus->DoorOpen ? TEXT("Board at the open front door  •  F"):TEXT("Walk to the front passenger door");
    if(Dwell>0)return TEXT("Hold the doors open while the stop is serviced");
    if(Bus && Bus->DoorOpen)return TEXT("Close the doors with E before pulling away");
    if(Distance()<10)return TEXT("Stop within the bay, then open the doors with E");
    return TEXT("Follow the depot road to the marked service stop");
}
void ACircuitTransit::SampleControls(float Dt)
{
    auto* PC=GetWorld()->GetFirstPlayerController();if(!PC)return;
    auto edge=[&](FKey K,FKey Pad){return PC->WasInputKeyJustPressed(K)||PC->WasInputKeyJustPressed(Pad);};
    if(edge(EKeys::M,EKeys::Gamepad_Special_Left)){ReturnToBriefing();return;}
    if(edge(EKeys::E,EKeys::Gamepad_FaceButton_Left) && (!OnFoot || FVector::Dist2D(Operator->GetActorLocation(),Bus->Entry())<260)){
        bool Was=Bus->DoorOpen;Bus->ToggleDoor();if(!Was&&Bus->DoorOpen)++DoorsOpened;
    }
    if(edge(EKeys::F,EKeys::Gamepad_FaceButton_Top))BoardOrExit();
    if(OnFoot){
        float MX=0,MY=0;PC->GetInputMouseDelta(MX,MY);
        FRotator R=PC->GetControlRotation();R.Yaw+=MX*.12f+PC->GetInputAnalogKeyState(EKeys::Gamepad_RightX)*100*Dt;
        R.Pitch=FMath::Clamp(FRotator::NormalizeAxis(R.Pitch)-MY*.12f+PC->GetInputAnalogKeyState(EKeys::Gamepad_RightY)*85*Dt,-60.f,55.f);PC->SetControlRotation(R);
        const float Forward=PC->IsInputKeyDown(EKeys::W)-PC->IsInputKeyDown(EKeys::S)+PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftY);
        const float Strafe=PC->IsInputKeyDown(EKeys::D)-PC->IsInputKeyDown(EKeys::A)+PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftX);
        Operator->GetCharacterMovement()->MaxWalkSpeed=PC->IsInputKeyDown(EKeys::LeftShift)?350:175;
        const FVector Fwd=FRotationMatrix(FRotator(0,R.Yaw,0)).GetUnitAxis(EAxis::X);
        Operator->AddMovementInput(Fwd,Forward);Operator->AddMovementInput(FVector(-Fwd.Y,Fwd.X,0),Strafe);
        if(edge(EKeys::SpaceBar,EKeys::Gamepad_FaceButton_Bottom))Operator->Jump();
    }else{
        if(edge(EKeys::Tab,EKeys::Gamepad_FaceButton_Right)){Bus->ToggleView();++CameraSwaps;}
        float LookX=0,LookY=0;if(PC->IsInputKeyDown(EKeys::RightMouseButton))PC->GetInputMouseDelta(LookX,LookY);
        Bus->OrbitCamera(LookX*.17f+PC->GetInputAnalogKeyState(EKeys::Gamepad_RightX)*92*Dt,-LookY*.17f+PC->GetInputAnalogKeyState(EKeys::Gamepad_RightY)*65*Dt);
        if(PC->WasInputKeyJustPressed(EKeys::L))Bus->Headlamps=!Bus->Headlamps;
        if(PC->WasInputKeyJustPressed(EKeys::V))Bus->Wipers=!Bus->Wipers;
        if(PC->WasInputKeyJustPressed(EKeys::Z)){Bus->LeftSignal=!Bus->LeftSignal;Bus->RightSignal=false;}
        if(PC->WasInputKeyJustPressed(EKeys::X)){Bus->RightSignal=!Bus->RightSignal;Bus->LeftSignal=false;}
        const float Gas=FMath::Max(float(PC->IsInputKeyDown(EKeys::W)),PC->GetInputAnalogKeyState(EKeys::Gamepad_RightTriggerAxis));
        const float Brake=FMath::Max(float(PC->IsInputKeyDown(EKeys::S)||PC->IsInputKeyDown(EKeys::SpaceBar)),PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftTriggerAxis));
        const float Wheel=PC->IsInputKeyDown(EKeys::D)-PC->IsInputKeyDown(EKeys::A)+PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftX);
        Bus->SetDrive(Gas,Brake,FMath::Clamp(Wheel,-1.f,1.f));
    }
}
void ACircuitTransit::ReturnToBriefing()
{
    if(Leaving)return;Leaving=true;
    UGameplayStatics::OpenLevel(this,DepotMap,true);
}
void ACircuitTransit::Tick(float Dt)
{
    Super::Tick(Dt);Age+=Dt;if(Leaving)return;
    if(!Bus||!Operator){if(!Setup() && Age>8){if(IsTest)FinishCheck(false);else ReturnToBriefing();}return;}
    PeakSpeed=FMath::Max(PeakSpeed,Bus->Speed());
    if(OnFoot){
        const FVector Position=Operator->GetActorLocation();
        const float Travel=FVector::Dist2D(LastFoot,Position);
        FootTravel+=Travel*.01f;
        LastFoot=Position;
        if(StepThrough<=0 && Operator->GetCharacterMovement()->IsMovingOnGround()){
            const bool Running=Operator->GetVelocity().SizeSquared2D()>FMath::Square(245.f);
            const float Stride=Running?112.f:73.f;
            StepTravelCm+=Travel;
            if(StepTravelCm>=Stride){
                if(auto* Audio=GetWorld()->GetSubsystem<UCircuitSoundscape>()) Audio->Footstep(Position,RightFoot,Running);
                RightFoot=!RightFoot;
                StepTravelCm=FMath::Fmod(StepTravelCm,Stride);
            }
        }
    }
    if(StepThrough>0){AdvanceBoarding(Dt);return;}
    if(IsTest)RunCheck(Dt);else SampleControls(Dt);
    if(!Finished && !OnFoot && Bus->DoorOpen && Bus->DoorFraction>.98f && Bus->Speed()<1.8f && Distance()<=850.f*.01f){
        Dwell+=Dt;if(Dwell>=1.25f){++Stop;++SeenStops;Dwell=0;Finished=Stop>=Stops.Num();}
    }else Dwell=0;
}

void ACircuitTransitHUD::DrawHUD()
{
    Super::DrawHUD();auto* G=GetWorld()->GetAuthGameMode<ACircuitTransit>();if(!G||!G->Bus||!G->Operator||!Canvas)return;
    if(!Card){Card=CreateWidget<UCircuitRouteCard>(PlayerOwner,UCircuitRouteCard::StaticClass());if(Card)Card->AddToViewport();}
    if(Card)Card->SetRoute(G->StopName(),G->Prompt(),G->Stop+1,G->Stops.Num(),G->OnFoot||G->Finished?-1.f:G->Distance());
    const float Ui=FMath::Min(Canvas->SizeX/1280.f,Canvas->SizeY/720.f);
    if(!G->OnFoot){
        if(G->Bus->Interior && G->Bus->Mirror()){
            const float W=230*Ui,H=77*Ui,X=Canvas->SizeX-W-22*Ui,YMirror=20*Ui;
            DrawRect(FLinearColor(.025,.029,.025,.98),X-4*Ui,YMirror-4*Ui,W+8*Ui,H+8*Ui);
            DrawTexture(G->Bus->Mirror(),X,YMirror,W,H,1,0,-1,1);
        }
        const float Y=Canvas->SizeY-88*Ui;
        DrawRect(FLinearColor(.014,.028,.03,.94),22*Ui,Y,215*Ui,67*Ui);
        DrawText(FString::Printf(TEXT("%02d  km/h"),FMath::RoundToInt(G->Bus->Speed())),FLinearColor(.97,.91,.74),35*Ui,Y+7*Ui,GEngine->GetLargeFont(),1.02*Ui);
        DrawText(G->Bus->DoorOpen?TEXT("DOORS OPEN"):TEXT("DOORS CLOSED"),FLinearColor(.48,.83,.73),36*Ui,Y+42*Ui,GEngine->GetSmallFont(),Ui);
    }
    if(!G->Finished&&!G->OnFoot && G->Stops.IsValidIndex(G->Stop)){
        FVector2D P;if(PlayerOwner->ProjectWorldLocationToScreen(G->Stops[G->Stop]+FVector(0,0,165),P,true) && P.X>90*Ui && P.X<Canvas->SizeX-90*Ui && P.Y>160*Ui && P.Y<Canvas->SizeY-100*Ui){
            DrawRect(FLinearColor(.04,.08,.085,.92),P.X-48*Ui,P.Y-11*Ui,96*Ui,23*Ui);
            DrawText(FString::Printf(TEXT("STOP  %d m"),FMath::RoundToInt(G->Distance())),FLinearColor(1,.79,.38),P.X-38*Ui,P.Y-9*Ui,GEngine->GetSmallFont(),Ui);
        }
    }
}
