#include "CircuitMountainCamera.h"
#include "CircuitField.h"
#include "CircuitHUD.h"
#include "CircuitInterface.h"
#include "CircuitOnline.h"
#include "CircuitRaceView.h"
#include "Engine/Canvas.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "UObject/UObjectIterator.h"
#include "WheeledVehiclePawn.h"

// Three short shots frame a match: the district and grid before the lights, the
// player's own wreck, and the winner before the race report. They only replace
// the finished camera view, so driving, spectating and replication never see them.
namespace
{
struct FVista { FVector From, To, Look; };

// Metres. The four open districts each show the landmark on their poster.
const FVista Vistas[]={
    {{ 560.,  40.,13.},{ 640.,  85.,10.},{1105.,  278., 88.}},
    {{ 205., 590.,15.},{ 214., 612.,12.},{ 312.,  640., 17.}},
    {{-560.,-880.,44.},{-430.,-905.,31.},{ 180.,-1062., 26.}},
    {{ 120.,-260.,52.},{  40.,-330.,40.},{-1250.,-3350.,1330.}}};

float Ease(float T) { return FMath::SmoothStep(0.f,1.f,FMath::Clamp(T,0.f,1.f)); }

// Highest solid ground under a point, so no dolly path can dip into a hillside.
double GroundUnder(const UWorld* World,const FVector& Point)
{
    FHitResult Hit;
    const FVector Top(Point.X,Point.Y,200000.),Bottom(Point.X,Point.Y,-60000.);
    return World->LineTraceSingleByObjectType(Hit,Top,Bottom,FCollisionObjectQueryParams(ECC_WorldStatic),
        FCollisionQueryParams(SCENE_QUERY_STAT(ShotGround),false)) ? Hit.ImpactPoint.Z : 0.;
}

FVector Reach(const UWorld* World,const FVector& Focus,const FVector& End,const AActor* Ignore)
{
    FHitResult Hit;
    if(!World->SweepSingleByObjectType(Hit,Focus,End,FQuat::Identity,FCollisionObjectQueryParams(ECC_WorldStatic),
        FCollisionShape::MakeSphere(24.f),FCollisionQueryParams(SCENE_QUERY_STAT(ShotReach),false,Ignore))) return End;
    return Hit.bStartPenetrating ? End : Hit.Location+(Focus-End).GetSafeNormal()*12.;
}
}

float ACircuitMountainCamera::ShotLength(EShot Kind)
{
    switch(Kind) {
        case EShot::Intro: return IntroSeconds;
        case EShot::Wreck: return 2.7f;
        case EShot::Finale: return 4.4f;
        default: return 0.f;
    }
}

float ACircuitMountainCamera::CutShade() const
{
    if(Shot!=EShot::Intro || Still) return 0.f;
    return FMath::Clamp(1.f-FMath::Abs(ShotAge-IntroSeconds*VistaShare)/.20f,0.f,1.f);
}

void ACircuitMountainCamera::BeginShot(EShot Kind,AActor* Subject)
{
    // The match can end while the wreck is still on screen. Put it away before the subject changes.
    if(Shot!=EShot::None) EndShot();
    Shot=Kind;
    ShotAge=0.f;
    ShotCut=false;
    ShotSubject=Subject;
    ShotSpot=Subject?Subject->GetActorLocation():FVector::ZeroVector;
    ShotYaw=Subject?Subject->GetActorRotation().Yaw:0.;
    const auto* Driver=Cast<ACircuitDriver>(PCOwner);
    Still=Driver && Driver->ImpactScale()<=0.f;
    ++ShotsPlayed[int32(Kind)];
    ShotTurn=0.;
    NextSmoke=NextClear=0.f;
    if(Still) return;
    SetGameCameraCutThisFrame();
    if(Kind==EShot::Intro) ClearSightline(1000.,190.,{38.,90.,140.});
    else if(Kind==EShot::Finale) ClearSightline(880.,60.,{28.,70.,112.});
    else if(Kind==EShot::Wreck) {
        // Show the burnt chassis where it stopped. Only this screen sees it, so a host never does it for guests.
        const double Drop=ShotSpot.Z-GroundUnder(GetWorld(),ShotSpot);
        if(Subject && GetNetMode()!=NM_ListenServer && FMath::Abs(Drop)<190.) {
            Subject->SetActorHiddenInGame(false);
            RevealedWreck=true;
            WreckPose=Subject->GetActorTransform();
        }
        for(TActorIterator<ACircuitField> It(GetWorld());It;++It) {Flames=*It;break;}
        ClearSightline(900.,330.,{205.,233.,262.});
    }
}

void ACircuitMountainCamera::ClearSightline(double Range,double Lift,TConstArrayView<double> Turns)
{
    const FVector Focus=ShotSpot+FVector::UpVector*85.;
    // Canopies have no collision, so measure the planted trees themselves.
    TArray<FVector> Trees;
    for(TActorIterator<AActor> It(GetWorld());It;++It) {
        if(!It->ActorHasTag(TEXT("CircuitTree"))) continue;
        TInlineComponentArray<UInstancedStaticMeshComponent*> Groves(*It);
        for(const auto* Grove:Groves) for(const int32 Index:Grove->GetInstancesOverlappingSphere(Focus,Range+600.,true)) {
            FTransform Tree;
            if(Grove->GetInstanceTransform(Index,Tree,true)) Trees.Add(Tree.GetLocation());
        }
    }
    // Supply crates are drawn without collision too.
    TArray<FVector> Crates;
    const auto Gather=[&](const auto& Boxes) {
        for(const auto& Box:Boxes) if(Box.Available && FVector::Dist2D(Box.Position,Focus)<Range+300.) Crates.Add(Box.Position);
    };
    if(const auto* Race=GetWorld()->GetAuthGameMode<ACircuitRoyale>()) Gather(Race->Caches);
    else if(const auto* Net=GetWorld()->GetGameState<ACircuitOnlineState>()) Gather(Net->Boxes);
    double Best=DBL_MAX;
    for(const double Offset:{0.,-45.,45.,-90.,90.,-135.,135.,180.}) {
        double Cost=FMath::Abs(Offset)*.004;
        for(const double Turn:Turns) {
            FVector Eye=Focus+FRotator(0.,ShotYaw+Turn+Offset,0.).Vector()*Range+FVector::UpVector*Lift;
            Eye.Z=FMath::Max(Eye.Z,GroundUnder(GetWorld(),Eye)+45.);
            Cost+=3.*(1.-FVector::Dist(Focus,Reach(GetWorld(),Focus,Eye,ShotSubject.Get()))/FVector::Dist(Focus,Eye));
            for(const auto& Crate:Crates)
                if(FMath::PointDistToSegment(FVector(Crate.X,Crate.Y,0),FVector(Focus.X,Focus.Y,0),FVector(Eye.X,Eye.Y,0))<210.) Cost+=1.;
            // Graded, so a wreck resting against a trunk is still filmed from its open side.
            for(const auto& Tree:Trees)
                Cost+=1.5*FMath::Max(0.,1.-FMath::PointDistToSegment(FVector(Tree.X,Tree.Y,0),FVector(Focus.X,Focus.Y,0),FVector(Eye.X,Eye.Y,0))/330.);
        }
        if(Cost<Best) {Best=Cost;ShotTurn=Offset;}
    }
}

void ACircuitMountainCamera::ClearCrates()
{
    static const FName Crate(TEXT("SM_MysteryCrate"));
    const FVector Spot=ShotSubject.IsValid()?ShotSubject->GetActorLocation():ShotSpot;
    for(auto* Model:TObjectRange<UStaticMeshComponent>()) {
        if(Model->GetWorld()!=GetWorld() || Model->bHiddenInGame || !Model->GetStaticMesh() || Model->GetStaticMesh()->GetFName()!=Crate) continue;
        if(FVector::DistSquared(Model->GetComponentLocation(),Spot)>FMath::Square(1900.)) continue;
        Model->SetHiddenInGame(true);
        ClearedCrates.Add(Model);
    }
}

void ACircuitMountainCamera::EndShot()
{
    if(Shot==EShot::None) return;
    for(const auto& Model:ClearedCrates) if(Model.IsValid()) Model->SetHiddenInGame(false);
    ClearedCrates.Reset();
    ShotSeconds[int32(Shot)]=ShotAge;
    if(Shot==EShot::Finale) FinaleShown=true;
    if(RevealedWreck) {
        RevealedWreck=false;
        if(Flames.IsValid()) Flames->QuenchWreck();
        if(auto* Chassis=ShotSubject.Get()) Chassis->SetActorHiddenInGame(true);
    }
    // The introduction hands over on the chase view itself. The others cut back.
    if(Shot!=EShot::Intro && !Still) SetGameCameraCutThisFrame();
    Shot=EShot::None;
    SetPace(1.f);
}

void ACircuitMountainCamera::SetPace(float Rate)
{
    // Slow motion belongs to a private match. Nobody else's race may stretch.
    if(!OwnsPace || GetNetMode()!=NM_Standalone) return;
    UGameplayStatics::SetGlobalTimeDilation(this,Rate);
    if(Rate>=1.f) OwnsPace=false;
}

void ACircuitMountainCamera::DirectShots(float Dt)
{
    auto Stage=ECircuitStage::Assembly;
    float Count=0.f;
    int32 Site=INDEX_NONE;
    AActor* Mine=nullptr;
    AActor* Champion=nullptr;
    bool Alive=true;
    const auto* Race=GetWorld()->GetAuthGameMode<ACircuitRoyale>();
    if(Race) {
        Stage=Race->Stage; Count=Race->Countdown; ShotVenue=Race->Venue; Site=Race->SupplySite;
        if(Race->Rigs.IsValidIndex(0)) {Mine=Race->Rigs[0].Car.Get();Alive=Race->Rigs[0].Alive();}
        if(Race->Rigs.IsValidIndex(Race->Winner)) Champion=Race->Rigs[Race->Winner].Car.Get();
    } else if(const auto* Net=GetWorld()->GetGameState<ACircuitOnlineState>()) {
        const auto* Guest=Cast<ACircuitOnlineDriver>(PCOwner);
        if(!Guest || Net->Lobby || !Net->Drivers.IsValidIndex(Guest->Seat)) return;
        Stage=ECircuitStage(Net->Stage); Count=Net->Countdown; ShotVenue=Net->Venue; Site=Net->SupplySite;
        Mine=Net->Drivers[Guest->Seat].Car.Get(); Alive=Net->Drivers[Guest->Seat].Hull>0;
        if(Net->Drivers.IsValidIndex(Net->Winner)) Champion=Net->Drivers[Net->Winner].Car.Get();
    } else return;

    constexpr float Lights=4.f;
    if(Stage==ECircuitStage::Countdown && !IntroShown && IsValid(Mine)) {
        IntroShown=true;
        if(Count>Lights+.5f) {
            const auto& Sites=ACircuitRoyale::PreviewSites(ShotVenue);
            ShotSite=Sites.IsValidIndex(Site)?Sites[Site].Position:Mine->GetActorLocation();
            BeginShot(EShot::Intro,Mine);
            // A guest who loads late joins the same moment of the sweep.
            ShotAge=FMath::Max(0.f,IntroSeconds-(Count-Lights));
        }
    }
    if(Stage==ECircuitStage::Racing) {
        if(Shot==EShot::Intro) EndShot();
        if(WasAlive && !Alive && IsValid(Mine)) BeginShot(EShot::Wreck,Mine);
        WasAlive=Alive;
    }
    if(Stage==ECircuitStage::Results && Shot!=EShot::Finale && !FinaleShown) {
        if(IsValid(Champion)) {
            BeginShot(EShot::Finale,Champion);
            OwnsPace=GetNetMode()==NM_Standalone;
            SetPace(Still?.999f:.28f);
        } else FinaleShown=true;
    }
    if(Shot==EShot::None) return;

    // Real seconds, so slow motion and accelerated test races keep the same edit.
    ShotAge+=FMath::Min(float(FApp::GetDeltaTime()),.1f);
    if(Shot==EShot::Intro && Race && Count<=Lights) ShotAge=IntroSeconds;
    if(RevealedWreck && Flames.IsValid()) Flames->BurnWreck(WreckPose,ShotAge);
    if(Shot==EShot::Wreck && !Still && Flames.IsValid() && ShotAge>=NextSmoke) {
        NextSmoke=ShotAge+.045f;
        Flames->Smoulder(ShotSpot,1.f);
    }
    if(Shot==EShot::Finale && !Still && ShotAge>=NextClear) {NextClear=ShotAge+.2f;ClearCrates();}
    if(Shot==EShot::Finale && !Still) SetPace(FMath::Lerp(.28f,.999f,Ease((ShotAge-.75f)/1.1f)));
    if(ShotAge>=ShotLength(Shot)*(Still && Shot!=EShot::Intro?.6f:1.f)) EndShot();
}

void ACircuitMountainCamera::FrameShot(FMinimalViewInfo& View)
{
    if(Still) return;
    const auto* World=GetWorld();
    auto* Subject=ShotSubject.Get();
    if(Subject && Shot!=EShot::Wreck) {ShotSpot=Subject->GetActorLocation();}
    const FVector Focus=ShotSpot+FVector::UpVector*85.;
    double Sharp=0.;
    if(Shot==EShot::Intro) {
        const float T=ShotAge/IntroSeconds;
        if(T<VistaShare) {
            const float A=T/VistaShare;
            FVector From,To,Look;
            if(ShotVenue>=0 && ShotVenue<UE_ARRAY_COUNT(Vistas)) {
                const auto& V=Vistas[ShotVenue];
                From=V.From*100.;To=V.To*100.;Look=V.Look*100.;
            } else {
                // The circuits and mountain passes open on the contested stop.
                const double Range=ShotVenue>5?7200.:15500.;
                const FVector Out=FRotator(0.,ShotYaw+128.,0.).Vector();
                const FVector Along(-Out.Y,Out.X,0.);
                From=Out*Range-Along*Range*.22;To=Out*Range*.86+Along*Range*.18;
                From.Z=Range*.30;To.Z=Range*.23;
                From+=FVector(ShotSite.X,ShotSite.Y,0.);To+=FVector(ShotSite.X,ShotSite.Y,0.);
                Look=FVector(ShotSite.X,ShotSite.Y,GroundUnder(World,ShotSite)+Range*.03);
            }
            // Sample both ends once per frame. A linear floor between them stays smooth.
            const double FloorA=GroundUnder(World,From),FloorB=GroundUnder(World,To);
            From.Z+=FMath::Max(0.,FloorA);To.Z+=FMath::Max(0.,FloorB);
            View.Location=FMath::Lerp(From,To,double(A));
            View.Rotation=(Look-View.Location).Rotation();
            View.FOV=ShotVenue==3?82.f:58.f;
            return;
        }
        if(!ShotCut) {ShotCut=true;SetGameCameraCutThisFrame();}
        // A crane move that finishes exactly on the driver's own chase view.
        const float B=(T-VistaShare)/(1.f-VistaShare);
        const FVector Home=View.Location;
        const FRotator HomeAim=View.Rotation;
        const double Turn=FMath::Lerp(38.,164.,double(Ease(B*.92f)));
        const double Range=FMath::Lerp(1180.,760.,double(Ease(B)));
        FVector Crane=Focus+FRotator(0.,ShotYaw+Turn+ShotTurn*(1.-Ease(B)),0.).Vector()*Range;
        Crane.Z+=FMath::Lerp(40.,330.,double(Ease(B)));
        Crane.Z=FMath::Max(Crane.Z,GroundUnder(World,Crane)+55.);
        Crane=Reach(World,Focus,Crane,Subject);
        const float Settle=Ease((B-.52f)/.48f);
        View.Location=FMath::Lerp(Crane,Home,double(Settle));
        View.Rotation=FQuat::Slerp((Focus-Crane).ToOrientationQuat(),HomeAim.Quaternion(),Settle).Rotator();
        View.Rotation.Roll=0.;
        View.FOV=FMath::Lerp(48.f,View.FOV,Settle);
        Sharp=FVector::Dist(View.Location,Focus)*(1.-Settle);
    } else {
        const bool Win=Shot==EShot::Finale;
        const float T=ShotAge/ShotLength(Shot);
        const double Turn=Win?FMath::Lerp(28.,118.,double(Ease(T*.9f))):FMath::Lerp(205.,262.,double(T));
        const double Range=Win?FMath::Lerp(800.,960.,double(T)):FMath::Lerp(690.,1120.,double(Ease(T)));
        const double Lift=Win?FMath::Lerp(-18.,150.,double(Ease(T))):FMath::Lerp(150.,430.,double(Ease(T)));
        FVector Eye=Focus+FRotator(0.,ShotYaw+Turn+ShotTurn,0.).Vector()*Range+FVector::UpVector*Lift;
        Eye.Z=FMath::Max(Eye.Z,GroundUnder(World,Eye)+38.);
        Eye=Reach(World,Focus,Eye,Subject);
        View.Location=Eye;
        View.Rotation=(Focus-FVector::UpVector*(Win?26.:60.)-Eye).Rotation();
        View.FOV=Win?FMath::Lerp(46.f,54.f,T):68.f;
        if(Win) Sharp=FVector::Dist(Eye,Focus);
    }
    if(Sharp>120.) {
        auto& Film=View.PostProcessSettings;
        Film.bOverride_DepthOfFieldFocalDistance=Film.bOverride_DepthOfFieldFstop=Film.bOverride_DepthOfFieldSensorWidth=true;
        Film.DepthOfFieldFocalDistance=float(Sharp);
        Film.DepthOfFieldFstop=2.2f;
        Film.DepthOfFieldSensorWidth=36.f;
        View.PostProcessBlendWeight=1.f;
    }
}

void ACircuitMountainCamera::DoUpdateCamera(float Dt)
{
    Super::DoUpdateCamera(Dt);
    if(!PCOwner || !PCOwner->IsLocalController() || !Cast<ACircuitDriver>(PCOwner)) return;
    DirectShots(Dt);
    if(Shot==EShot::None) return;
    auto View=GetCameraCacheView();
    FrameShot(View);
    FillCameraCache(View);
}

void ACircuitHUD::DrawCinematic(const FCircuitRaceView& Race,const ACircuitMountainCamera& Camera,float S)
{
    using namespace CircuitInterface;
    using EShot=ACircuitMountainCamera::EShot;
    const float W=Canvas->SizeX/S,H=Canvas->SizeY/S;
    const float Age=Camera.ShotTime(),Left=Camera.ShotLeft();
    const bool Moving=!Camera.Holding();
    const auto Enter=[&](float Delay) {return Moving?Ease((Age-Delay)/.45f):1.f;};
    const float Leave=Ease(Left/.35f);
    const float Bars=Moving?54.f*Ease(Age/.5f)*Ease(Left/.5f):0.f;
    if(Bars>0.f) {
        DrawRect(FLinearColor::Black,0,0,Canvas->SizeX,Bars*S);
        DrawRect(FLinearColor::Black,0,Canvas->SizeY-Bars*S,Canvas->SizeX,Bars*S+1);
    }
    if(const float Shade=Camera.CutShade();Shade>0.f) DrawRect(FLinearColor(0,0,0,Shade),0,0,Canvas->SizeX,Canvas->SizeY);
    const auto Tinted=[&](FLinearColor C,float A) {return C.CopyWithNewOpacity(C.A*A*Leave);};
    const auto Slashes=[&](float X,float Y,FLinearColor Tint) {
        for(int32 I=0;I<3;++I) DrawLine((X+I*9)*S,(Y+22)*S,(X+9+I*9)*S,Y*S,Tint,4*S);
    };
    const auto Backing=Color(0x070a0e,.74f);
    if(Camera.CurrentShot()==EShot::Intro) {
        const float A=Enter(.25f),B=Enter(.55f),Y=H-190;
        DrawScrim({0,Y-22},{640,132},S,Tinted(Backing,A),Backing.CopyWithNewOpacity(0),true);
        Slashes(48-20*(1-A),Y-9,Tinted(Amber,A));
        DrawLabel(TEXT("NOW ENTERING"),{88,Y-8},16,S,Tinted(Amber,A),TEXT("Bold"));
        DrawLabel(FString(Race.VenueName(Race.Venue)).ToUpper(),{48-26*(1-A),Y+12},56,S,Tinted(Paper,A),TEXT("Bold Italic"));
        DrawLabel(ACircuitRoyale::VenueDescription(Race.Venue),{50,Y+76},18,S,Tinted(Paper,B),TEXT("Regular"));
        if(GetNetMode()==NM_Standalone) {
            const auto* Driver=Cast<ACircuitDriver>(PlayerOwner);
            DrawLabel(Driver && Driver->UsingGamepad()?TEXT("A   Skip"):TEXT("SPACE   Skip"),{W-48,H-Bars-32},15,S,Tinted(Paper,B),TEXT("Bold"),1);
        }
        return;
    }
    const auto& Local=Race.Rigs[Race.LocalId];
    const bool Finale=Camera.CurrentShot()==EShot::Finale;
    if(Finale && !Race.Rigs.IsValidIndex(Race.Winner)) return;
    const bool Won=Finale && Race.Allied(Race.LocalId,Race.Winner);
    FString Title,Detail;
    if(Finale) {
        const auto& Winner=Race.Rigs[Race.Winner];
        const bool Solo=Race.TeamSize()==1;
        Title=Won?(Solo?TEXT("VICTORY"):TEXT("SQUAD VICTORY")):(Solo?Winner.Name:Race.TeamName(Winner.Team)+TEXT(" SQUAD")).ToUpper()+TEXT(" WINS");
        if(Won) Detail=FString::Printf(TEXT("Last %s running    /    %d elimination%s"),Solo?TEXT("buggy"):TEXT("squad"),Local.Kills,Local.Kills==1?TEXT(""):TEXT("s"));
        else if(Race.TeamPlace.IsValidIndex(Local.Team)) Detail=FString::Printf(TEXT("You placed #%d of %d"),Race.TeamPlace[Local.Team],Race.TeamPlace.Num());
    } else {
        Title=TEXT("ELIMINATED");
        Detail=Local.EliminatedBy.IsEmpty()?FString():TEXT("By ")+Local.EliminatedBy;
        if(Race.TeamSize()==1) Detail+=FString::Printf(TEXT("%sPlaced #%d"),Detail.IsEmpty()?TEXT(""):TEXT("    /    "),Local.Place);
    }
    const auto Accent=Won?Amber:Finale?Mint:Color(0xfc774e);
    const float A=Enter(Finale?.35f:.12f),B=Enter(Finale?.75f:.4f),Y=H-196;
    DrawScrim({W*.5f-470,Y-14},{470,122},S,Backing.CopyWithNewOpacity(0),Tinted(Backing,A),true);
    DrawScrim({W*.5f,Y-14},{470,122},S,Tinted(Backing,A),Backing.CopyWithNewOpacity(0),true);
    const float Rule=260.f*A;
    DrawRect(Tinted(Accent,A),(W*.5f-Rule)*S,(Y-14)*S,2*Rule*S,2.5f*S);
    DrawLabel(Title,{W*.5f,Y-4+14*(1-A)},Won?68:56,S,Tinted(Won?Amber:Paper,A),TEXT("Bold Italic"),.5f);
    DrawLabel(Detail,{W*.5f,Y+74},19,S,Tinted(Paper,B),TEXT("Bold"),.5f);
}
