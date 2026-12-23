#include "CircuitHUD.h"
#include "CircuitCanvasPainter.h"
#include "CircuitInterface.h"
#include "CircuitOnline.h"
#include "CircuitRoyale.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "WheeledVehiclePawn.h"

FCircuitCanvasPainter::FCircuitCanvasPainter(ACircuitHUD& Owner,float Units) : HUD(Owner),S(Units)
{
    Extent=FVector2f(HUD.Canvas->SizeX/S,HUD.Canvas->SizeY/S);
}
void FCircuitCanvasPainter::Box(float X,float Y,float W,float H,FLinearColor Tint)
{
    if(Tint.A>0.f) HUD.DrawRect(Tint,X*S,Y*S,W*S,H*S);
}
void FCircuitCanvasPainter::Line(FVector2f A,FVector2f B,FLinearColor Tint,float Width)
{
    if(Tint.A>0.f) HUD.DrawLine(A.X*S,A.Y*S,B.X*S,B.Y*S,Tint,Width*S);
}
void FCircuitCanvasPainter::Fade(float X,float Y,float W,float H,FLinearColor From,FLinearColor To,bool Horizontal)
{
    HUD.DrawScrim({X,Y},{W,H},S,From,To,Horizontal);
}
void FCircuitCanvasPainter::Text(const FString& Value,float X,float Y,float Height,FLinearColor Tint,EFace Face,float Anchor)
{
    if(Tint.A<=.01f) return;
    HUD.DrawLabel(Value,{X,Y},Height,S,Tint,Face==EFace::Title?TEXT("Bold Italic"):Face==EFace::Bold?TEXT("Bold"):TEXT("Regular"),Anchor);
}
void FCircuitCanvasPainter::Photo(int32 Venue,float X,float Y,float W,float H,FVector2f UV,FVector2f Span,float Alpha)
{
    if(!HUD.VenueArt.IsValidIndex(Venue) || !HUD.VenueArt[Venue]) return;
    HUD.DrawTexture(HUD.VenueArt[Venue],X*S,Y*S,W*S,H*S,UV.X,UV.Y,Span.X,Span.Y,FLinearColor(1,1,1,Alpha),Alpha<1.f?BLEND_Translucent:BLEND_Opaque);
}

void ACircuitHUD::DrawCover(float S)
{
    auto* Server=GetWorld()->GetAuthGameMode<ACircuitRoyale>();
    const auto* Net=GetWorld()->GetGameState<ACircuitOnlineState>();
    const auto* Driver=Cast<ACircuitDriver>(GetOwningPlayerController());
    const auto* Guest=Cast<ACircuitOnlineDriver>(Driver);
    if(!Server && !Net) return;
    const auto Stage=Server ? Server->Stage : ECircuitStage(Net->Stage);
    const bool Waiting=Server ? Server->WaitingForGrid : Net->Lobby;
    // A guest has no district until the host's first update arrives.
    const int32 Venue=Server ? FMath::Clamp(Server->Venue,0,ACircuitRoyale::VenueCount()-1) :
        Net->Drivers.IsEmpty() ? INDEX_NONE : FMath::Clamp(int32(Net->Venue),0,ACircuitRoyale::VenueCount()-1);
    const int32 Format=Server ? int32(Server->Format) : Net->Format;
    const double Now=FPlatformTime::Seconds();
    if(Driver) FCircuitDeployment::SetMotion(Driver->ImpactScale());
    const auto& Known=FCircuitDeployment::Current();
    if(CoverSince<0.) {
        CoverSince=Now;
        // A guest travels when the host does, without passing through the menu.
        if(!Server && Venue!=INDEX_NONE && Now-Known.StartedAt>30.) FCircuitDeployment::Begin(FCircuitDeployment::EKind::Race,Venue,Format);
    }
    if(Venue!=INDEX_NONE && (Known.Venue!=Venue || Known.Kind!=FCircuitDeployment::EKind::Race))
        FCircuitDeployment::Begin(FCircuitDeployment::EKind::Race,Venue,Format);

    CoverView.Card=FCircuitDeployment::Current();
    CoverView.Card.Format=Format;
    CoverView.Exit=0.f;
    if(!CoverView.Start.IsSet()) {
        const AActor* Car=nullptr;
        if(Server) Car=Server->Rigs.IsEmpty()?nullptr:Server->Rigs[0].Car.Get();
        else if(Guest && Net->Drivers.IsValidIndex(Guest->Seat)) Car=Net->Drivers[Guest->Seat].Car.Get();
        if(Car) {CoverView.Start=FVector2D(Car->GetActorLocation());CoverView.StartKnownAt=Now;}
    }
    CoverView.Kicker=Waiting?TEXT("MULTIPLAYER GRID"):TEXT("DISTRICT DEPLOYMENT");
    const bool Pad=Driver && Driver->UsingGamepad();
    FString Status=Venue==INDEX_NONE?TEXT("Connecting to the host"):Stage==ECircuitStage::PreparingGrid?TEXT("Placing the drivers"):TEXT("Choosing the starting grid");
    if(Waiting && Server)Status=FString::Printf(TEXT("HOST LOBBY    %s    /    %d of 10 human drivers    /    %s  Start"),
        *Server->LobbyEndpoint,GetWorld()->GetNumPlayerControllers(),Pad?TEXT("A"):TEXT("ENTER"));
    else if(Waiting && Venue!=INDEX_NONE)Status=FString::Printf(TEXT("ONLINE GRID    %d of 10 human drivers    /    Waiting for host"),Net->Humans);
    if(Waiting || Stage==ECircuitStage::PreparingGrid) Status+=Pad?TEXT("    /    B  Leave"):TEXT("    /    M  Leave");
    else if(!Server && GuestGridReadiness.WaitSeconds>=10.) Status=TEXT("Waiting for the host to assign a vehicle    /    M  Leave");
    CoverView.Status=Status;
    FCircuitCanvasPainter Painter(*this,S);
    FCircuitDeployment::Paint(Painter,CoverView,Now);
    CoverShown=CoverDrawnNow=true;

    if(Server && Server->IsPlaytest() && !Waiting && Stage==ECircuitStage::PreparingGrid) {
        const float Age=float(Now-CoverSince);
        if(GridArtShot==0){ Server->TestCapture(TEXT("grid-loading")); ++GridArtShot; }
        else if(GridArtShot==1 && Age>.18f){ Server->TestCapture(TEXT("grid-loading-late")); ++GridArtShot; }
        else if(GridArtShot==2 && Now-CoverView.StartKnownAt>FCircuitDeployment::LockSeconds+.6f){ Server->TestCapture(TEXT("grid-start")); ++GridArtShot; }
    }
}

void ACircuitHUD::DrawCoverExit(float S)
{
    const double Now=FPlatformTime::Seconds();
    if(CoverShown) {CoverShown=false;CoverLeft=Now;}
    if(CoverLeft<0.) return;
    CoverView.Exit=FMath::Max(.001f,float((Now-CoverLeft)/FCircuitDeployment::ExitSeconds));
    if(CoverView.Exit>=1.f) {CoverLeft=-1.;return;}
    FCircuitCanvasPainter Painter(*this,S);
    FCircuitDeployment::Paint(Painter,CoverView,Now);
}
