#include "CircuitRoyale.h"
#include "CircuitHUD.h"
#include "CircuitOnline.h"
#include "CircuitField.h"
#include "CircuitBodyDamage.h"
#include "Components/StaticMeshComponent.h"
#include "CircuitMountainCamera.h"
#include "GameFramework/PlayerInput.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "GameFramework/GameUserSettings.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "UnrealClient.h"
#include "ImageUtils.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "Misc/FileHelper.h"
#include "Misc/CommandLine.h"
#include "Misc/App.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "Scalability.h"

#include "RHI.h"
#include "DynamicRHI.h"

namespace
{
FString ReportFolder(const FString& Name)
{
    FString Dir=FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Playtests"),Name));
    IFileManager::Get().MakeDirectory(*Dir,true);
    return Dir;
}
TSharedPtr<FJsonObject> Timing(const TArray<double>& Ms)
{
    auto Stats=MakeShared<FJsonObject>(); Stats->SetNumberField(TEXT("frames"),Ms.Num());
    if(Ms.IsEmpty()) return Stats;
    TArray<double> Sorted=Ms; Sorted.Sort();
    double Sum=0; for(double M:Ms) Sum+=M;
    Stats->SetNumberField(TEXT("wallSeconds"),Sum*.001);
    Stats->SetNumberField(TEXT("meanFps"),1000.*Ms.Num()/Sum);
    Stats->SetNumberField(TEXT("medianFrameMs"),Sorted[Sorted.Num()/2]);
    Stats->SetNumberField(TEXT("p95FrameMs"),Sorted[FMath::CeilToInt(.95*Sorted.Num())-1]);
    Stats->SetNumberField(TEXT("p99FrameMs"),Sorted[FMath::CeilToInt(.99*Sorted.Num())-1]);
    return Stats;
}
}
void ACircuitHUD::CheckReplay(ACircuitRoyale& Match)
{
    if(!Replay.Complete || Replay.Frames.Num()<2 || Replay.Frames.Last().Time<11.f) return;
    const auto Key=[this](FKey Button){
        PlayerOwner->InputKey(FInputKeyParams(Button,IE_Pressed,1.,Button.IsGamepadKey()));
        PlayerOwner->InputKey(FInputKeyParams(Button,IE_Released,0.,Button.IsGamepadKey()));
    };
    const float End=Replay.Cursor;
    if(!Match.TestClick(TEXT("ReplayBack")) || !FMath::IsNearlyEqual(Replay.Cursor,End-10,.01f)) return;
    Key(EKeys::Right);
    if(!FMath::IsNearlyEqual(Replay.Cursor,End,.01f)) return;
    Key(EKeys::Gamepad_FaceButton_Left);
    if(!Replay.Playing || Replay.Cursor>1.f) return;
    if(!Match.TestClick(TEXT("ReplayForward")) || Replay.Playing || Replay.Cursor<10.f) return;
    Key(EKeys::R);
    Replay.CheckedControls=Replay.Playing;
    Match.TestCapture(TEXT("replay"));
}

bool ACircuitRoyale::TestMouseLoadout(FCircuitRig& R)
{
    // The normal match driver still drives into crates and aims. Exercise physical mouse keys
    // against the real rack before giving weapon choice back to that driver.
    switch(MouseStep) {
    case 0:
        if(R.Occupied()) return false;
        MouseRounds=R.Shots;
        SetTestKey(EKeys::RightMouseButton,true);
        break;
    case 1:
        EmptyLootSilent=R.Shots==MouseRounds;
        SetTestKey(EKeys::RightMouseButton,false);
        break;
    case 2:
        if(R.Occupied()<2 || !R.Slots[R.Selected].Charges) return true;
        MouseOrigin=R.Selected;
        MouseNext=(MouseOrigin+1)%R.SlotCount;
        if(!R.Slots[MouseNext].Charges) MouseNext=(MouseNext+1)%R.SlotCount;
        SetTestKey(EKeys::MouseScrollDown,true);
        SetTestKey(EKeys::MouseScrollDown,false);
        break;
    case 3:
        WheelForward=R.Selected==MouseNext;
        SetTestKey(EKeys::MouseScrollUp,true);
        SetTestKey(EKeys::MouseScrollUp,false);
        break;
    case 4:
        WheelBack=R.Selected==MouseOrigin;
        MouseAmmo=R.Slots[R.Selected].Charges;
        MouseRounds=R.StandardShots;
        SetTestKey(EKeys::LeftMouseButton,true);
        break;
    case 5:
        PrimaryKeptLoot=R.StandardShots>MouseRounds && R.Slots[R.Selected].Charges==MouseAmmo;
        SetTestKey(EKeys::LeftMouseButton,false);
        break;
    default: return false;
    }
    ++MouseStep;
    return true;
}

bool ACircuitRoyale::TestClick(FName Name)
{
    auto* HUD=GetWorld()->GetFirstPlayerController()->GetHUD();
    const auto* Box=HUD ? HUD->GetHitBoxWithName(Name) : nullptr;
    if(!Box) return false;
    const auto Viewport=GetWorld()->GetGameViewport()->Viewport->GetSizeXY();
    // Use the shipping HUD's current hit geometry at the actual test resolution.
    for(int Y=0; Y<Viewport.Y; Y+=5)
        for(int X=0; X<Viewport.X; X+=5)
            if(Box->Contains({double(X),double(Y)}))
                return HUD->UpdateAndDispatchHitBoxClickEvents({double(X),double(Y)},IE_Pressed);
    return false;
}
void ACircuitRoyale::TestBotMenuInput()
{
    if(MenuAge<.3f*(BriefingTestStep+1)) return;
    const auto Selected=GetSelectedBotDifficulty();
    const bool Reload=FParse::Param(FCommandLine::Get(),TEXT("CircuitBotMenuReload"));
    auto* Hud=GetWorld()->GetFirstPlayerController()->GetHUD();
    if(!Hud) return;
    auto SelectorCount=[Hud]() {
        int32 Count=0;
        for(int32 I=0;I<3;++I)
            if(Hud->GetHitBoxWithName(*FString::Printf(TEXT("BotDifficulty_%d"),I))) ++Count;
        return Count;
    };
    const int32 Step=BriefingTestStep++;
    bool Passed=true,Finished=false;
    if(Reload) {
        Passed=Selected==ECircuitBotDifficulty::Hard && Format==ECircuitFormat::Solo && SelectorCount()==3;
        if(Step==0) TestCapture(TEXT("reloaded-hard"));
        Finished=Step>=1;
    } else switch(Step) {
        case 0:
            Passed=Selected==ECircuitBotDifficulty::Medium && SelectorCount()==3;
            TestCapture(TEXT("default-medium"));
            break;
        case 1: Passed=TestClick(TEXT("BotDifficulty_2")); break;
        case 2:
            Passed=Selected==ECircuitBotDifficulty::Hard;
            SetTestKey(EKeys::F,true);
            break;
        case 3:
            Passed=Selected==ECircuitBotDifficulty::Easy;
            SetTestKey(EKeys::F,false);
            TestCapture(TEXT("easy"));
            break;
        case 4:
            Passed=TestClick(TEXT("BotDifficulty_1")) && GetSelectedBotDifficulty()==ECircuitBotDifficulty::Medium
                && TestClick(TEXT("BotDifficulty_0")) && GetSelectedBotDifficulty()==ECircuitBotDifficulty::Easy
                && TestClick(TEXT("BotDifficulty_1"));
            break;
        case 5:
            Passed=Selected==ECircuitBotDifficulty::Medium;
            SetTestKey(EKeys::Gamepad_RightShoulder,true);
            break;
        case 6:
            Passed=Selected==ECircuitBotDifficulty::Hard;
            SetTestKey(EKeys::Gamepad_RightShoulder,false);
            TestCapture(TEXT("hard-controller"));
            break;
        case 7: Passed=TestClick(TEXT("Format_1")); break;
        case 8:
            Passed=Format==ECircuitFormat::Duos && SelectorCount()==0 && GetActiveBotDifficulty()==ECircuitBotDifficulty::Medium;
            SetTestKey(EKeys::F,true);
            break;
        case 9:
            Passed=Selected==ECircuitBotDifficulty::Hard;
            SetTestKey(EKeys::F,false);
            Passed=TestClick(TEXT("Format_2")) && Passed;
            break;
        case 10:
            Passed=Format==ECircuitFormat::FiveVsFive && SelectorCount()==0 && GetActiveBotDifficulty()==ECircuitBotDifficulty::Medium;
            SetTestKey(EKeys::Gamepad_RightShoulder,true);
            break;
        case 11:
            Passed=Selected==ECircuitBotDifficulty::Hard;
            SetTestKey(EKeys::Gamepad_RightShoulder,false);
            Passed=TestClick(TEXT("Format_0")) && Passed;
            break;
        default:
            Passed=Format==ECircuitFormat::Solo && Selected==ECircuitBotDifficulty::Hard && SelectorCount()==3;
            Finished=true;
            break;
    }
    if(!Passed || Finished) {
        auto Result=MakeShared<FJsonObject>();
        Result->SetBoolField(TEXT("passed"),Passed);
        Result->SetNumberField(TEXT("step"),Step);
        Result->SetStringField(TEXT("selected"),BotDifficultyName(Selected));
        Result->SetStringField(TEXT("active"),BotDifficultyName(GetActiveBotDifficulty()));
        Result->SetNumberField(TEXT("visibleChoices"),SelectorCount());
        FString Json; auto Writer=TJsonWriterFactory<>::Create(&Json); FJsonSerializer::Serialize(Result,Writer);
        FFileHelper::SaveStringToFile(Json,*FPaths::Combine(ReportFolder(RunName),TEXT("menu-check.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
        FPlatformMisc::RequestExit(false);
    }
}

void ACircuitRoyale::TestBriefingInput()
{
    static const bool CheckBotMenu=FParse::Param(FCommandLine::Get(),TEXT("CircuitBotMenuCheck"));
    if(CheckBotMenu) { TestBotMenuInput(); return; }
    // Give a random district draw the time it needs to settle.
    if(Rolling()) {MenuAge=.25f*BriefingTestStep;return;}
    if(MenuAge<.25f*(BriefingTestStep+1)) return;
    const int Index=BriefingTestStep++;
    if(Index<VenueCount()){
        TestClicksOK=TestClick(*FString::Printf(TEXT("District_%d"),Index)) && SelectedVenue==Index && TestClicksOK;
        return;
    }
    const int Step=Index-VenueCount()+4;
    if(Step<7){
        const int Mode=Step-4;
        TestClicksOK=TestClick(*FString::Printf(TEXT("Format_%d"),Mode)) && int(Format)==Mode && TestClicksOK;
        return;
    }
    switch(Step){
    case 7: TestClicksOK=TestClick(TEXT("Landmark_0")) && Waypoint==0 && TestClicksOK; break;
    case 8: TestClicksOK=TestClick(TEXT("ClearPin")) && Waypoint==INDEX_NONE && TestClicksOK;
        RolledFrom=SelectedVenue; TestClicksOK=TestClick(TEXT("RollDistrict")) && Rolling() && TestClicksOK; break;
    case 9: {
        TestClicksOK=SelectedVenue!=RolledFrom && TestClicksOK;
        // Deploying mid-draw takes the drawn district, not whichever card is passing.
        RolledFrom=SelectedVenue; RollVenue();
        const int32 Drawn=(SelectedVenue+RollSteps)%VenueCount();
        RollStarted-=.3; TickRoll(); FinishRoll();
        TestClicksOK=SelectedVenue==Drawn && Drawn!=RolledFrom && !Rolling() && TestClicksOK;
        // Clicking a card mid-draw keeps that card.
        RollVenue();
        TestClicksOK=TestClick(*FString::Printf(TEXT("District_%d"),TestVenue)) && SelectedVenue==TestVenue && !Rolling() && TestClicksOK;
        break;
    }
    case 10: TestClicksOK=SelectedVenue==TestVenue && TestClick(TEXT("Landmark_1")) && Waypoint==1 && TestClicksOK; break;
    case 11: TestClicksOK=TestClick(*FString::Printf(TEXT("Format_%d"),TestFormat)) && int(Format)==TestFormat && TestClicksOK; break;
    case 12: TestCapture(TEXT("menu")); break;
    case 13: {
        const bool Clicked=TestClick(TEXT("Deploy"));
        auto J=MakeShared<FJsonObject>();
        J->SetBoolField(TEXT("districtAndPinClicks"),TestClicksOK);
        J->SetBoolField(TEXT("deployClick"),Clicked);
        J->SetStringField(TEXT("district"),VenueName(SelectedVenue));
        const auto& Markers=PreviewSites(SelectedVenue);
        J->SetStringField(TEXT("waypoint"),Markers.IsValidIndex(Waypoint)?Markers[Waypoint].Name:FString());
        FString Json; auto W=TJsonWriterFactory<>::Create(&Json); FJsonSerializer::Serialize(J,W);
        FFileHelper::SaveStringToFile(Json,*FPaths::Combine(ReportFolder(RunName),TEXT("briefing.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
        if (!Clicked) OpenDistrict(SelectedVenue,true);
        break;
    }
    }
}
bool ACircuitRoyale::CheckResultDestination()
{
    auto* Session=GetGameInstance<UCircuitSession>();
    if(!Session || Session->TestResultButton.IsNone() || Stage==ECircuitStage::Results) return false;
    auto* PC=GetWorld()->GetFirstPlayerController();
    const bool Replay=Session->TestResultButton==TEXT("ResultReplay");
    if(Replay && Stage==ECircuitStage::Assembly) return false;
    if(!Replay && (!PC->GetHUD() || !PC->GetHUD()->GetHitBoxWithName(TEXT("Deploy")))) return false;
    auto J=MakeShared<FJsonObject>();
    J->SetStringField(TEXT("button"),Session->TestResultButton.ToString());
    J->SetBoolField(TEXT("destination"),Replay?Stage==ECircuitStage::PreparingGrid:Stage==ECircuitStage::Selection);
    FString Json;auto W=TJsonWriterFactory<>::Create(&Json);FJsonSerializer::Serialize(J,W);
    FFileHelper::SaveStringToFile(Json,*FPaths::Combine(ReportFolder(RunName),TEXT("result-action.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    Session->TestResultButton=NAME_None;
    FPlatformMisc::RequestExit(false);
    return true;
}

void ACircuitRoyale::TestCapture(const TCHAR* Label,const TCHAR* Folder)
{
    const bool AlreadyRequested=!PendingCaptures.IsEmpty();
    const FString Group=Folder ? FString(Folder) : (IsPlaytest()?RunName:TEXT("MenuCheck"));
    PendingCaptures.AddUnique(FPaths::Combine(ReportFolder(Group),FString(Label)+TEXT(".png")));
    if(AlreadyRequested) return;
    // Shipping omits the editor's file writer. Use the viewport's actual captured pixels.
    auto& Captured=UGameViewportClient::OnScreenshotCaptured();
    if(!Captured.IsBoundToObject(this)) Captured.AddUObject(this,&ACircuitRoyale::SaveTestPixels);
    FScreenshotRequest::RequestScreenshot(PendingCaptures[0],false,false);
}
void ACircuitRoyale::SaveTestPixels(int32 Width,int32 Height,const TArray<FColor>& Pixels)
{
    if(PendingCaptures.IsEmpty()) return;
    TArray64<uint8> Png;
    FImageUtils::PNGCompressImageArray(Width,Height,Pixels,Png);
    for(const FString& Path : PendingCaptures) FFileHelper::SaveArrayToFile(Png,*Path);
    PendingCaptures.Reset();
    UGameViewportClient::OnScreenshotCaptured().RemoveAll(this);
}
void ACircuitRoyale::WriteReport() const
{
    auto J=MakeShared<FJsonObject>();
    const auto* Viewer=GetWorld()->GetFirstPlayerController();
    if(auto* Camera=Viewer?Cast<ACircuitMountainCamera>(Viewer->PlayerCameraManager):nullptr) Camera->Report(*J);
    J->SetStringField(TEXT("map"),GetWorld()->GetMapName());
    J->SetStringField(TEXT("selectedBotDifficulty"),BotDifficultyName(GetSelectedBotDifficulty()));
    J->SetStringField(TEXT("activeBotDifficulty"),BotDifficultyName(GetActiveBotDifficulty()));
    J->SetNumberField(TEXT("gridWaitSeconds"),GridReadiness.WaitSeconds);
    J->SetBoolField(TEXT("gridChassisDrawn"),GridReadiness.BodyVisible);
    J->SetBoolField(TEXT("gridGroundDrawn"),GridReadiness.GroundVisible);
    J->SetBoolField(TEXT("gridVisibilityFallback"),GridReadiness.UsedFallback);
    J->SetStringField(TEXT("driver"),TEXT("Automated player uses driving and mouse inputs through the player controller"));
    if(CheckBriefing) {
        J->SetStringField(TEXT("deployedWaypoint"),Sites.IsValidIndex(InitialWaypoint)?Sites[InitialWaypoint].Name:FString());
        // Check both directions and every landmark pair against the packaged driving graph.
        FCircuitRoadPlanner Planner;
        int32 VerifiedRoutes=0;
        for(const auto& From:Sites) for(const auto& To:Sites) {
            const FVector2D A(From.Position),B(To.Position);
            const auto Forward=Planner.Route(Venue,A,B),Back=Planner.Route(Venue,B,A);
            if(Forward.Points.IsEmpty() || Back.Points.IsEmpty()) continue;
            double Length=0.;
            FVector2D Previous=A;
            for(const auto& P:Forward.Points) { Length+=FVector2D::Distance(P,Previous); Previous=P; }
            if(Forward.Points.Last().Equals(B,1.) && Back.Points.Last().Equals(A,1.) &&
               (A==B || Forward.Points.Num()>1) &&
               FMath::Abs(Length*.01-Forward.Metres)<.1 && FMath::Abs(Forward.Metres-Back.Metres)<.1)
                ++VerifiedRoutes;
        }
        J->SetNumberField(TEXT("verifiedRoadRoutes"),VerifiedRoutes);
        // Mid-road goals where the nearer endpoint by air is the longer drive.
        // The four expected turns were measured on the authored road networks.
        struct FApproachCase { int32 Map; FVector2D Start,Goal,Next; };
        const FApproachCase Approaches[]={
            {4,{500,-28500},{-106400,-31800},{-51000,-27000}},
            {5,{-20500,55000},{21200,23300},{42500,26000}},
            {6,{11067,-2133},{-10000,-13733.4},{17333,-2533}},
            {7,{-5100,12100},{3540,-14220},{-6200,8600}}
        };
        int32 CorrectApproaches=0;
        for(const auto& Case:Approaches) {
            FVector2D Aim;
            if(Planner.DrivingAim(Case.Map,Case.Start,Case.Goal,800.f,Aim) &&
               FVector2D::DotProduct((Aim-Case.Start).GetSafeNormal(),(Case.Next-Case.Start).GetSafeNormal())>.999)
                ++CorrectApproaches;
        }
        J->SetNumberField(TEXT("correctMidRoadApproaches"),CorrectApproaches);
        const FVector2D Origin(0,0),East(1,0);
        FCircuitRoadRoute Sample;
        Sample.Points={Origin,{5000,0},{5000,5000}};
        const bool Right=Sample.Instruction(Origin,East,0)==TEXT("Turn right  50 m");
        const bool Reverse=Sample.Instruction(Origin,-East,0)==TEXT("Turn around");
        const bool Join=Sample.Instruction({0,3000},East,0)==TEXT("Join road  30 m");
        Sample.Points.Last().Y=-5000;
        const bool Left=Sample.Instruction(Origin,East,0)==TEXT("Turn left  50 m");
        J->SetBoolField(TEXT("turnCuesCorrect"),Right && Left && Join && Reverse);
        const auto* PC=GetWorld()->GetFirstPlayerController();
        const auto* HUD=PC->GetHUD();
        J->SetBoolField(TEXT("resultsPointer"),PC->bShowMouseCursor && PC->bEnableClickEvents);
        J->SetBoolField(TEXT("resultButtons"),HUD && HUD->GetHitBoxWithName(TEXT("ResultReplay")) && HUD->GetHitBoxWithName(TEXT("ResultDistricts")) && HUD->GetHitBoxWithName(TEXT("ResultQuit")));
        J->SetBoolField(TEXT("chartWaypointEdit"),TestClicksOK && TestWaypointEdited);
        const auto& Preview=PreviewSites(Venue);
        bool Same=Preview.Num()==Sites.Num();
        for(int I=0; Same && I<Sites.Num(); ++I)
            Same=Preview[I].Name==Sites[I].Name && FVector::DistSquared2D(Preview[I].Position,Sites[I].Position)<1.;
        J->SetBoolField(TEXT("briefingMatchesLevel"),Same);
    }
    J->SetNumberField(TEXT("openingZoneRadiusM"),OpeningRadius()*.01f);
    J->SetNumberField(TEXT("spawnSpanM"),SpawnSpan*.01f);
    double MinGap=DBL_MAX;
    for(int I=0;I<Rigs.Num();++I) for(int K=I+1;K<Rigs.Num();++K)
        MinGap=FMath::Min(MinGap,FVector::Dist2D(Rigs[I].StartingSpot,Rigs[K].StartingSpot));
    J->SetNumberField(TEXT("minGridGapM"),MinGap*.01);
    J->SetStringField(TEXT("supplyRally"),Sites.IsValidIndex(SupplySite)?Sites[SupplySite].Name:FString());
    if(SupplySite!=INDEX_NONE) {
        J->SetNumberField(TEXT("rallyXM"),Destination.X*.01);
        J->SetNumberField(TEXT("rallyYM"),Destination.Y*.01);
    }
    J->SetNumberField(TEXT("movedStops"),MovedDepots);
    J->SetNumberField(TEXT("finalXM"),Destination.X*.01);
    J->SetNumberField(TEXT("finalYM"),Destination.Y*.01);
    J->SetNumberField(TEXT("rallyCrates"),RallyCrates);
    J->SetNumberField(TEXT("squadCalls"),SquadOrderCalls);
    J->SetNumberField(TEXT("squadCancels"),SquadOrderCancels);
    J->SetNumberField(TEXT("wingmanRouteDecisions"),WingmanRouteDecisions);
    J->SetNumberField(TEXT("rallyContestedSeconds"),RallyContestedSeconds);
    J->SetNumberField(TEXT("firstCombatAt"),FirstCombatAt);
    J->SetNumberField(TEXT("lastCombatAt"),LastCombatAt);
    J->SetNumberField(TEXT("duelWarningAt"),DuelWarningAt);
    J->SetNumberField(TEXT("duelSurgeAt"),DuelActivatedAt);
    J->SetNumberField(TEXT("stormScheduleSeconds"),StormScheduleTime);
    J->SetNumberField(TEXT("finalPairAt"),FinalPairAt);
    J->SetNumberField(TEXT("finalPairCombatAt"),FinalPairCombatAt);
    J->SetNumberField(TEXT("landmarks"),Sites.Num());
    J->SetNumberField(TEXT("placedAssets"),PropCount);
    if(CheckMouse) {
        J->SetBoolField(TEXT("emptyRightClickSilent"),EmptyLootSilent);
        J->SetBoolField(TEXT("primaryPreservedPack"),PrimaryKeptLoot);
        J->SetBoolField(TEXT("wheelNext"),WheelForward);
        J->SetBoolField(TEXT("wheelPrevious"),WheelBack);
    }
    J->SetNumberField(TEXT("visibleWeaponKicks"),Field->VisibleWeaponKicks);
    J->SetNumberField(TEXT("restoredWeaponKicks"),Field->RestoredWeaponKicks);
    J->SetNumberField(TEXT("unresolvedWeaponKicks"),Field->UnresolvedWeaponKicks);
    J->SetNumberField(TEXT("visibleWeaponKinds"),Field->VisibleWeaponKinds);
    J->SetNumberField(TEXT("nearbyDischarges"),Field->SeenDischarges);
    J->SetNumberField(TEXT("metalImpactEffects"),Field->SeenMetalHits);
    J->SetNumberField(TEXT("dustImpactEffects"),Field->SeenGroundHits);
    if(const auto* HUD=Cast<ACircuitHUD>(GetWorld()->GetFirstPlayerController()->GetHUD())) {
        J->SetNumberField(TEXT("visibleEnemySamples"),HUD->SpottedSamples);
        J->SetNumberField(TEXT("replayFrames"),HUD->ReplayFrameCount());
        J->SetBoolField(TEXT("replayControls"),HUD->ReplayControlsVerified());
        J->SetNumberField(TEXT("damageHudEvents"),HUD->DamageHudEvents);
        J->SetNumberField(TEXT("damageHudKinds"),HUD->DamageHudKinds);
        J->SetNumberField(TEXT("occludedEnemySamples"),HUD->CoveredSamples);
        J->SetNumberField(TEXT("offscreenEnemySamples"),HUD->OutsideViewSamples);
    }
    J->SetNumberField(TEXT("stockedStops"),DepotCount);
    int32 Graded=0,Checked=0;
    double MaxCrateGrade=0.;
    for(const auto& Cache:Caches) {
        if(!Cache.Available || !Cache.Model.IsValid()) continue;
        ++Checked;
        const double Tilt=FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Cache.Model->GetUpVector().Z,-1.,1.)));
        if(Tilt>1.) ++Graded;
        MaxCrateGrade=FMath::Max(MaxCrateGrade,Tilt);
    }
    J->SetNumberField(TEXT("standingCrates"),Checked);
    J->SetNumberField(TEXT("gradedCrates"),Graded);
    J->SetNumberField(TEXT("maxCrateTiltDegrees"),MaxCrateGrade);
    J->SetNumberField(TEXT("wreckCachesDropped"),WreckDrops);
    J->SetNumberField(TEXT("depotsRestocked"),CachesReopened);
    J->SetNumberField(TEXT("missileCoverImpacts"),MissileCoverImpacts);
    J->SetNumberField(TEXT("packedWheelSamples"),RoadContacts);
    J->SetNumberField(TEXT("looseWheelSamples"),LooseContacts);
    J->SetNumberField(TEXT("minTireGripScale"),LowestGrip);
    J->SetNumberField(TEXT("maxTireGripScale"),HighestGrip);
    J->SetNumberField(TEXT("hardLandings"),HardLandings);
    J->SetNumberField(TEXT("wallImpacts"),WallHits);
    J->SetNumberField(TEXT("buggyImpacts"),RamHits);
    J->SetNumberField(TEXT("nearbyWreckBlasts"),Field->SeenWrecks);
    J->SetNumberField(TEXT("localTireClouds"),Field->RenderedTireClouds);
    J->SetNumberField(TEXT("localTrailSegments"),Field->TrailSegments);
    J->SetNumberField(TEXT("localCrateEffects"),Field->RenderedCrates);
    J->SetNumberField(TEXT("keyboardTransitions"),TestInputEdges);
    J->SetNumberField(TEXT("turnCaptureKmh"),TurnCaptureSpeed);
    J->SetNumberField(TEXT("turnCaptureDegreesPerSecond"),TurnCaptureYawRate);
    J->SetNumberField(TEXT("seed"),Seed); J->SetNumberField(TEXT("entrants"),Rigs.Num());
    J->SetNumberField(TEXT("survivors"),AliveCount);
    J->SetNumberField(TEXT("format"),int(Format)); J->SetNumberField(TEXT("teamSize"),TeamSize());
    J->SetNumberField(TEXT("teamsAlive"),TeamsAlive); J->SetNumberField(TEXT("winningTeam"),Rigs[Winner].Team); J->SetStringField(TEXT("winner"),Rigs[Winner].Name);
    J->SetNumberField(TEXT("matchSeconds"),Clock); J->SetNumberField(TEXT("playerPlace"),Rigs[0].Place);
    J->SetNumberField(TEXT("endZoneRadiusM"),LastActiveRadius/100);
    J->SetNumberField(TEXT("simulationRate"),UGameplayStatics::GetGlobalTimeDilation(this)); J->SetStringField(TEXT("renderer"),GDynamicRHI->GetName()); J->SetStringField(TEXT("gpu"),GRHIAdapterName); J->SetStringField(TEXT("cpu"),FPlatformMisc::GetCPUBrand());
    if(auto* V=GEngine->GameViewport->Viewport) J->SetStringField(TEXT("viewport"),V->GetSizeXY().ToString());
    if(auto* Driver=Cast<ACircuitDriver>(GetWorld()->GetFirstPlayerController())){
        J->SetStringField(TEXT("graphicsPresetLabel"),Driver->QualityLabel());
        // Historical benchmark reports identify the numeric scalability tiers by these names.
        const TCHAR* Presets[]={TEXT("Performance"),TEXT("Balanced"),TEXT("High"),TEXT("Epic"),TEXT("Cinematic")};
        const int32 Tier=GEngine->GetGameUserSettings()->GetOverallScalabilityLevel();
        J->SetStringField(TEXT("graphicsPreset"),Tier>=0 && Tier<UE_ARRAY_COUNT(Presets) ? Presets[Tier] : TEXT("Custom"));
    }
    if(auto* C=IConsoleManager::Get().FindConsoleVariable(TEXT("r.Lumen.DiffuseIndirect.Allow"))) J->SetBoolField(TEXT("lumenDiffuseAllowed"),C->GetInt()!=0);
    J->SetNumberField(TEXT("scalabilityResolutionQuality"),Scalability::GetQualityLevels().ResolutionQuality);
    J->SetNumberField(TEXT("globalIlluminationQuality"),Scalability::GetQualityLevels().GlobalIlluminationQuality);
    if(auto* C=IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenPercentage"))) J->SetNumberField(TEXT("screenPercentageCvar"),C->GetFloat());
    for (const auto& Entry : {TPair<const TCHAR*,const TCHAR*>(TEXT("secondaryScreenPercent"),TEXT("r.SecondaryScreenPercentage.GameViewport")),
            {TEXT("anisotropy"),TEXT("r.MaxAnisotropy")}, {TEXT("motionBlurQuality"),TEXT("r.MotionBlurQuality")},
            {TEXT("depthOfFieldQuality"),TEXT("r.DepthOfFieldQuality")}, {TEXT("movingHistorySamples"),TEXT("r.TSR.Velocity.WeightClampingSampleCount")},
            {TEXT("virtualShadows"),TEXT("r.Shadow.Virtual.Enable")}, {TEXT("translucentLightingVolume"),TEXT("r.TranslucentLightingVolume")},
            {TEXT("shadowCascades"),TEXT("r.Shadow.CSM.MaxCascades")}, {TEXT("bloomQuality"),TEXT("r.BloomQuality")},
            {TEXT("sharpen"),TEXT("r.Tonemapper.Sharpen")}})
        if (auto* C=IConsoleManager::Get().FindConsoleVariable(Entry.Value)) J->SetNumberField(Entry.Key,C->GetFloat());
    if(auto* C=IConsoleManager::Get().FindConsoleVariable(TEXT("r.VSync"))) J->SetBoolField(TEXT("vsync"),C->GetInt()!=0);
    // The frame timer above measures wall time. Sample hardware/engine counters separately.
    auto AddWorkSamples=[&](const TCHAR* Key,const TArray<double>& Samples){
        if(Samples.IsEmpty())return;
        TArray<double> Sorted=Samples;
        Sorted.Sort();
        auto Stats=MakeShared<FJsonObject>();
        Stats->SetNumberField(TEXT("samples"),Sorted.Num());
        Stats->SetNumberField(TEXT("medianMs"),Sorted[Sorted.Num()/2]);
        Stats->SetNumberField(TEXT("p95Ms"),Sorted[FMath::CeilToInt(.95*Sorted.Num())-1]);
        J->SetObjectField(Key,Stats);
    };
    AddWorkSamples(TEXT("gameThreadWork"),GameThreadMs);
    AddWorkSamples(TEXT("renderThreadWork"),RenderThreadMs);
    AddWorkSamples(TEXT("gpuFrameTime"),GpuFrameMs);
    J->SetObjectField(TEXT("frameTiming"),Timing(FrameMs)); J->SetObjectField(TEXT("openingGridFrameTiming"),Timing(OpeningMs));
    TArray<TSharedPtr<FJsonValue>> Cars,Events;
    for(auto& R:Rigs)
    {
        auto C=MakeShared<FJsonObject>(); C->SetStringField(TEXT("name"),R.Name); C->SetNumberField(TEXT("place"),R.Place);
        C->SetNumberField(TEXT("team"),R.Team);C->SetNumberField(TEXT("teamPlace"),TeamPlace[R.Team]);
        C->SetBoolField(TEXT("alive"),R.Alive());C->SetNumberField(TEXT("boxesBroken"),R.BoxesBroken);C->SetNumberField(TEXT("peakSlots"),R.PeakSlots);
        TArray<TSharedPtr<FJsonValue>> Inventory;
        for(int Kind=0;Kind<4;++Kind) {
            auto Item=MakeShared<FJsonObject>();Item->SetNumberField(TEXT("granted"),R.Granted[Kind]);Item->SetNumberField(TEXT("used"),R.ItemsUsed[Kind]);Item->SetNumberField(TEXT("held"),R.Ammo(ECacheGear(Kind)));Item->SetNumberField(TEXT("dropped"),R.Dropped[Kind]);Item->SetNumberField(TEXT("discarded"),R.Discarded[Kind]);
            Inventory.Add(MakeShared<FJsonValueObject>(Item));
        }
        C->SetArrayField(TEXT("inventory"),Inventory);
        C->SetNumberField(TEXT("roadsideBoxesBroken"),R.DepotBoxes);
        C->SetNumberField(TEXT("fullRackBreaks"),R.FullRackBreaks);
        C->SetNumberField(TEXT("salvageBreaks"),R.SalvageBreaks);
        C->SetNumberField(TEXT("routedDecisions"),R.RoutedDecisions);
        C->SetNumberField(TEXT("cacheDetours"),R.CacheDetours);
        C->SetNumberField(TEXT("recoveryAttempts"),R.RecoveryAttempts);
        C->SetNumberField(TEXT("trafficYields"),R.TrafficYields);
        C->SetNumberField(TEXT("obstacleDetours"),R.ObstacleDetours);
        C->SetNumberField(TEXT("obstacleBrakes"),R.ObstacleBrakes);
        C->SetNumberField(TEXT("treeContacts"),R.TreeContacts);
        C->SetNumberField(TEXT("treeBreaks"),R.TreeBreaks);
        C->SetNumberField(TEXT("rockContacts"),R.RockContacts);
        C->SetNumberField(TEXT("boostStarts"),R.BoostStarts);
        C->SetNumberField(TEXT("boostSeconds"),R.BoostSeconds);
        C->SetNumberField(TEXT("boostLeft"),R.BoostCharge);
        C->SetNumberField(TEXT("boostSpent"),R.BoostSpent);
        C->SetNumberField(TEXT("boostFromRoad"),R.BoostFromRoad);
        C->SetNumberField(TEXT("boostFromDrift"),R.BoostFromDrift);
        C->SetNumberField(TEXT("boostFromLoot"),R.BoostFromLoot);
        C->SetNumberField(TEXT("botDecisions"),R.BotDecisions);
        C->SetNumberField(TEXT("botDecisionSeconds"),R.BotDecisionSeconds);
        C->SetNumberField(TEXT("botFirstShots"),R.BotFirstShots);
        C->SetNumberField(TEXT("botFirstShotSeconds"),R.BotFirstShotSeconds);
        C->SetNumberField(TEXT("botMinFirstShotSeconds"),R.BotFirstShots?R.BotMinFirstShotSeconds:-1.f);
        C->SetNumberField(TEXT("startXM"),R.StartingSpot.X*.01);
        if(R.BodyDamage.IsValid())
        {
            C->SetNumberField(TEXT("livery"),R.BodyDamage->GetLivery());
            C->SetBoolField(TEXT("liveryVisible"),R.BodyDamage->HasExpectedLivery());
        }
        C->SetNumberField(TEXT("startYM"),R.StartingSpot.Y*.01);
        C->SetNumberField(TEXT("rallyBoxesBroken"),R.RallyBoxesBroken);
        C->SetBoolField(TEXT("reachedRally"),R.ReachedRally);
        C->SetNumberField(TEXT("visibleTargetAcquisitions"),R.SeenTargets);
        C->SetNumberField(TEXT("occludedTargetsRejected"),R.CoverRejections);
        C->SetNumberField(TEXT("lastKnownPositionDecisions"),R.MemoryDecisions);
        C->SetNumberField(TEXT("heardShotDecisions"),R.HeardDecisions);
        C->SetNumberField(TEXT("damageDealt"),R.DamageDealt);
        C->SetNumberField(TEXT("survivedSeconds"),R.EliminatedAt>=0.f?R.EliminatedAt:Clock);
        C->SetNumberField(TEXT("kills"),R.Kills); C->SetNumberField(TEXT("shots"),R.Shots); C->SetNumberField(TEXT("hits"),R.Hits);
        C->SetNumberField(TEXT("gunPickups"),R.GunPickups); C->SetNumberField(TEXT("podPickups"),R.PodPickups);
        C->SetNumberField(TEXT("wreckPickups"),R.Salvaged); C->SetNumberField(TEXT("gunRoundsFired"),R.GunShots);
        C->SetNumberField(TEXT("standardShots"),R.StandardShots); C->SetNumberField(TEXT("gunHits"),R.GunHits); C->SetNumberField(TEXT("missilesFired"),R.MissilesLaunched);
        C->SetNumberField(TEXT("missileHits"),R.MissileHits);
        C->SetNumberField(TEXT("gunReceived"),R.GunReceived); C->SetNumberField(TEXT("missilesReceived"),R.MissilesReceived);
        C->SetNumberField(TEXT("gunRemaining"),R.Ammo(ECacheGear::Repeater)); C->SetNumberField(TEXT("missilesRemaining"),R.Ammo(ECacheGear::MissilePod));
        C->SetNumberField(TEXT("gunAtKO"),R.GunLeftAtKO); C->SetNumberField(TEXT("missilesAtKO"),R.MissilesLeftAtKO);
        C->SetNumberField(TEXT("drivenMetres"),R.DistanceDriven*.01f); Cars.Add(MakeShared<FJsonValueObject>(C));
    }
    for(auto& E:Eliminations)
    {
        auto C=MakeShared<FJsonObject>(); C->SetStringField(TEXT("eliminated"),E.Victim); C->SetStringField(TEXT("by"),E.Source);
        C->SetNumberField(TEXT("second"),E.Time); C->SetNumberField(TEXT("place"),E.Place); Events.Add(MakeShared<FJsonValueObject>(C));
    }
    if(const auto* Driver=GetWorld()->GetFirstPlayerController())
        if(const auto* HUD=Cast<ACircuitHUD>(Driver->GetHUD())) {
            J->SetNumberField(TEXT("strikesShown"),HUD->StrikesShown);
            J->SetNumberField(TEXT("bannersShown"),HUD->BannersShown);
        }
    if(const auto* Session=GetGameInstance<UCircuitSession>()) {
        const auto& Award=Session->LastAward;
        auto Xp=MakeShared<FJsonObject>();
        for(const auto& Line:Award.Lines) Xp->SetNumberField(Line.Label,Line.Xp);
        J->SetObjectField(TEXT("award"),Xp);
        J->SetNumberField(TEXT("awardTotal"),Award.Total);
        J->SetNumberField(TEXT("xpBefore"),Award.Before);
        J->SetNumberField(TEXT("xpAfter"),Award.After);
        J->SetNumberField(TEXT("contractsCompleted"),Award.Completed.Num());
    }
    J->SetArrayField(TEXT("standings"),Cars); J->SetArrayField(TEXT("eliminations"),Events);
    FString S; TSharedRef<TJsonWriter<>> Writer=TJsonWriterFactory<>::Create(&S); FJsonSerializer::Serialize(J,Writer);
    FFileHelper::SaveStringToFile(S,*FPaths::Combine(ReportFolder(RunName),TEXT("match.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}

// Exercise the shipping player input stack without taking keyboard focus from the desktop.
void ACircuitDriver::RunMenuCheck()
{
    if(FParse::Param(FCommandLine::Get(),TEXT("CircuitAllTiersCheck"))){
        FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this,
            [this,Step=0,Levels=TArray<TSharedPtr<FJsonValue>>()](float) mutable {
                auto* Game=GetWorld()->GetAuthGameMode<ACircuitRoyale>();
                if(!Game || Game->Stage!=ECircuitStage::Selection)return true;
                auto Key=[this](FKey K,bool Down){InputKey(FInputKeyParams(K,Down?IE_Pressed:IE_Released,Down?1.:0.,false));};
                if(Step==0)Key(EKeys::Escape,true);
                else if(Step==1)Key(EKeys::Escape,false);
                else if((Step%2)==0){
                    auto Row=MakeShared<FJsonObject>();
                    Row->SetStringField(TEXT("preset"),QualityLabel());
                    Row->SetBoolField(TEXT("inOptions"),IsPaused());
                    auto* S=GEngine->GetGameUserSettings();
                    Row->SetNumberField(TEXT("effects"),S->GetVisualEffectQuality());
                    Row->SetNumberField(TEXT("viewDistance"),S->GetViewDistanceQuality());
                    Row->SetNumberField(TEXT("foliage"),S->GetFoliageQuality());
                    Row->SetNumberField(TEXT("shadows"),S->GetShadowQuality());
                    Levels.Add(MakeShared<FJsonValueObject>(Row));
                    if(Levels.Num()==6){
                        auto Report=MakeShared<FJsonObject>();Report->SetArrayField(TEXT("cycle"),Levels);
                        FString Json;auto W=TJsonWriterFactory<>::Create(&Json);FJsonSerializer::Serialize(Report,W);
                        FFileHelper::SaveStringToFile(Json,*FPaths::Combine(ReportFolder(TEXT("MenuCheck")),TEXT("tiers.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
                        FPlatformMisc::RequestExit(false);return false;
                    }
                    Key(EKeys::G,true);
                }else Key(EKeys::G,false);
                ++Step;return true;
            }),.45f);
        return;
    }
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this,
        [this,Step=0,Initial=FString(),Changed=FString(),Paused=false,Resumed=false](float) mutable {
        auto* Mode=GetWorld()->GetAuthGameMode<ACircuitRoyale>();
        if(!Mode || Mode->Stage!=ECircuitStage::Selection)return true;
        auto Key=[this](FKey K,bool Down){InputKey(FInputKeyParams(K,Down?IE_Pressed:IE_Released,Down?1.:0.,false));};
        switch(Step++){
        case 0: Initial=QualityLabel();Key(EKeys::Escape,true);break;
        case 1: Paused=IsPaused();Key(EKeys::Escape,false);Mode->TestCapture(TEXT("options"));break;
        case 2: Key(EKeys::G,true);break;
        case 3: Changed=QualityLabel();Key(EKeys::G,false);break;
        case 4: Key(EKeys::Escape,true);break;
        case 5: Resumed=!IsPaused();Key(EKeys::Escape,false);break;
        case 6: Key(EKeys::Escape,true);break;
        case 7: Key(EKeys::Escape,false);break;
        default:{
            auto Data=MakeShared<FJsonObject>();
            Data->SetStringField(TEXT("renderer"),GDynamicRHI->GetName());Data->SetBoolField(TEXT("paused"),Paused);Data->SetBoolField(TEXT("resumed"),Resumed);
            Data->SetBoolField(TEXT("pausedAgain"),IsPaused());Data->SetStringField(TEXT("before"),Initial);
            Data->SetStringField(TEXT("after"),Changed);
            if(auto* C=IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenPercentage"))) Data->SetNumberField(TEXT("scenePercent"),C->GetFloat());
            if(auto* C=IConsoleManager::Get().FindConsoleVariable(TEXT("r.Shadow.Virtual.Enable"))) Data->SetNumberField(TEXT("virtualShadows"),C->GetInt());
            if(auto* C=IConsoleManager::Get().FindConsoleVariable(TEXT("r.TranslucentLightingVolume"))) Data->SetNumberField(TEXT("translucentLightingVolume"),C->GetInt());
            FString S;auto W=TJsonWriterFactory<>::Create(&S);FJsonSerializer::Serialize(Data,W);
            FFileHelper::SaveStringToFile(S,*FPaths::Combine(ReportFolder(TEXT("MenuCheck")),TEXT("controls.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
            Key(EKeys::Q,true);
            // Closing the game asks first. Accept with the key the prompt shows.
            FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this,[this](float){
                if(PendingPrompt()==ECircuitPrompt::Quit) InputKey(FInputKeyParams(EKeys::Enter,IE_Pressed,1.,false));
                return false;
            }),.5f);
            return false;
        }}
        return true;
    }),.35f);
}
