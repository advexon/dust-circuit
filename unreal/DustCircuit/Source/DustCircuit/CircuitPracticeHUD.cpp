#include "CircuitPractice.h"
#include "CircuitSoundscape.h"
#include "CircuitInterface.h"
#include "CircuitRaceView.h"
#include "WheeledVehiclePawn.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"

void ACircuitPracticeHUD::DrawHUD()
{
    AHUD::DrawHUD();
    auto* Course=GetWorld()->GetAuthGameMode<ACircuitPractice>();
    auto* Driver=Cast<ACircuitDriver>(PlayerOwner);
    if(!Canvas || !Course || !Driver) return;
    using namespace CircuitInterface;
    if(auto* Soundscape=GetWorld()->GetSubsystem<UCircuitSoundscape>()) Soundscape->SetDistrict(0);
    const float S=FMath::Min(Canvas->SizeX/1280.f,Canvas->SizeY/720.f);
    const float W=Canvas->SizeX/S,H=Canvas->SizeY/S;
    if(Driver->IsPaused()) {DrawPausePanel(*Driver,false,S);return;}
    if(Course->CourseUnavailable || Course->Rigs.Num()!=2 || !Course->Rigs[0].Car.IsValid() || !Course->Rigs[1].Car.IsValid()) {
        DrawRect(Panel,20*S,24*S,570*S,74*S);
        DrawLabel(Course->CourseUnavailable?TEXT("Course unavailable"):TEXT("Preparing the driving school"),{36,34},24,S,Paper,TEXT("Bold"));
        if(Course->CourseUnavailable) DrawLabel(TEXT("M   Return to briefing"),{36,63},16,S,Amber);
        return;
    }
    const auto& Rig=Course->Rigs[0];
    const FCircuitRaceView Instruments{Course->Rigs,Course->Caches,Course->Sites,Course->Feed,Course->TeamPlace,Course->Zone,
        Course->Stage,Course->Format,0,0,0,INDEX_NONE,2,2,INDEX_NONE,Course->Lock,Course->Clock,0,false,false};
    DrawInstruments(Instruments,S);
    if(Course->Lesson!=EDrivingLesson::Finished) DrawWeaponSight(Instruments,S);
    const bool Pad=Driver->UsingGamepad(),Complete=Course->Lesson==EDrivingLesson::Finished;
    const TCHAR* Title=TEXT("");
    FString Hint;
    switch(Course->Lesson) {
        case EDrivingLesson::Drive:
            Title=TEXT("Drive down the lane");
            Hint=Pad?TEXT("RT to accelerate. Use the left stick to steer."):TEXT("Hold W to accelerate. A and D steer.");
            break;
        case EDrivingLesson::Crates:
            Title=TEXT("Break the two supply crates");
            Hint=FString::Printf(TEXT("Drive through the marked boxes to stock your rack.  %d / 2"),Rig.BoxesBroken);
            break;
        case EDrivingLesson::Primary:
            Title=TEXT("Fire your standard gun");
            Hint=Pad?TEXT("Face the parked target and press RB."):TEXT("Face the parked target and left-click. Your gun has unlimited ammo.");
            break;
        case EDrivingLesson::Select:
            Title=TEXT("Select the missile pack");
            Hint=Pad?TEXT("Cycle occupied slots with X. Watch the highlighted slot."):TEXT("Scroll the mouse wheel to highlight Missiles in your rack.");
            break;
        case EDrivingLesson::Launch:
            Title=TEXT("Launch a missile");
            Hint=Pad?TEXT("Point your buggy at the target and press LB."):TEXT("Point your buggy at the target and right-click to use the pack.");
            break;
        case EDrivingLesson::Finished:
            Title=TEXT("Course complete");
            Hint=FString::Printf(TEXT("Crates broken  %d     Standard shots  %d     Missiles launched  %d"),Rig.BoxesBroken,Rig.StandardShots,Rig.MissilesLaunched);
            break;
    }
    DrawRect(Panel,24*S,24*S,600*S,(Complete?169:123)*S);
    DrawRect(Amber,24*S,24*S,4*S,(Complete?169:123)*S);
    const FString Header=Complete?TEXT("DRIVING SCHOOL"):FString::Printf(TEXT("DRIVING SCHOOL    %d / 5"),1+int32(Course->Lesson));
    DrawLabel(Header,{42,36},16,S,Amber,TEXT("Bold"));
    DrawLabel(Title,{42,63},30,S,Paper,TEXT("Bold Italic"));
    DrawLabel(Hint,{42,106},17,S,Paper);
    if(Complete) {
        PanelButton(TEXT("PracticeReturn"),TEXT("Back to briefing"),Pad?TEXT("A"):TEXT("ENTER"),{42,145},{310,37},S,true);
    } else {
        DrawLabel(Pad?TEXT("B   Leave school"):TEXT("M   Leave school     K   Restart"),{W-24,25},15,S,Paper,TEXT("Bold"),1,true);
        FVector Location;FString Caption;
        if(Course->MarkLocation(Location,Caption)) {
            FVector2D Screen;
            const bool InFront=PlayerOwner->ProjectWorldLocationToScreen(Location,Screen,true);
            const float Metres=FVector::Dist2D(Rig.Position(),Location)*.01f;
            const auto Readout=FString::Printf(TEXT("%s   %.0f m"),*Caption,Metres);
            const bool ClearOfDashboard=Screen.X>440*S || Screen.Y<Canvas->SizeY-195*S;
            if(InFront && ClearOfDashboard && Screen.X>95*S && Screen.X<Canvas->SizeX-95*S && Screen.Y>180*S && Screen.Y<Canvas->SizeY-72*S) {
                Screen/=S;
                DrawRect(Amber,(Screen.X-3)*S,Screen.Y*S,6*S,6*S);
                DrawLabel(Readout,Screen-FVector2D(0,27),17,S,Paper,TEXT("Bold"),.5f,true);
            } else {
                const float Turn=FMath::FindDeltaAngleDegrees(Rig.Car->GetActorRotation().Yaw,(Location-Rig.Position()).Rotation().Yaw);
                const FString Bearing=FMath::Abs(Turn)>145?TEXT("Behind you"):Turn>0?TEXT("To your right"):TEXT("To your left");
                DrawLabel(Bearing+TEXT("   /   ")+Readout,{W*.5f,H-54},16,S,Paper,TEXT("Bold"),.5f,true);
            }
        }
    }
}

void ACircuitPracticeHUD::NotifyHitBoxClick(FName Name)
{
    auto* Course=GetWorld()->GetAuthGameMode<ACircuitPractice>();
    if(Course && (Name==TEXT("PracticeReturn") || Name==TEXT("Districts"))) {
        PlayerOwner->SetPause(false);
        Course->ReturnToBriefing();
        return;
    }
    Super::NotifyHitBoxClick(Name);
}

