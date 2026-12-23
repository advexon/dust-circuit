#include "CircuitDeployment.h"
#include "CircuitInterface.h"
#include "CircuitLoading.h"
#include "CircuitRoyale.h"

using namespace CircuitInterface;
using EFace=FCircuitPainter::EFace;

namespace
{
// Written on the game thread before travel starts. The movie player's thread
// only reads it while the game thread is blocked in that travel.
FCircuitDeployment::FCard Card;
bool SeenMenu=false;

const TCHAR* Tips[]={
    TEXT("Every race drops you somewhere new. Check the map before you commit to a road."),
    TEXT("Ram crates to break them. You do not need to stop."),
    TEXT("A third of the roadside crates move every match."),
    TEXT("Hold boost while accelerating. Driving recharges it."),
    TEXT("Breaking a crate with a full rack tops up your boost."),
    TEXT("Break line of sight to shake off a missile."),
    TEXT("Save scatter for close range."),
    TEXT("A repair kit restores 38 hull. Use it before you need it."),
    TEXT("A wrecked buggy drops everything it was carrying."),
    TEXT("Broken crates return after 30 seconds."),
    TEXT("The storm wears down your hull. Move before the circle does."),
};

float Ease(float T) { T=FMath::Clamp(T,0.f,1.f);return 1.f-FMath::Cube(1.f-T); }
float Swing(float T) { T=FMath::Clamp(T,0.f,1.f);return T*T*(3.f-2.f*T); }
FLinearColor Dim(FLinearColor C,float Alpha) { C.A*=FMath::Clamp(Alpha,0.f,1.f);return C; }
constexpr float Slant=.34f;

float WipeEdge(const FCircuitPainter& Out,float Progress,float Y)
{
    const float W=Out.Extent.X,H=Out.Extent.Y;
    return FMath::Lerp(-90.f,W+H*Slant+90.f,Swing(Progress))-Y*Slant;
}

void PaintPhoto(FCircuitPainter& Out,int32 Venue,float Zoom,float Pan,float Alpha,float Exit)
{
    // Crop uniformly to cover any viewport, including ultrawide.
    const float W=Out.Extent.X,H=Out.Extent.Y;
    const float PhotoW=FMath::Max(W,H*(16.f/9.f))*Zoom;
    const FVector2f Span(W/PhotoW,H/(PhotoW*.5625f));
    const FVector2f UV((1.f-Span.X)*(.5f+Pan),(1.f-Span.Y)*.5f);
    if(Exit<=0.f) {Out.Photo(Venue,0,0,W,H,UV,Span,Alpha);return;}
    constexpr int32 Strips=48;
    for(int32 I=0;I<Strips;++I) {
        const float Y=H*I/Strips,Tall=H/Strips,X=FMath::Clamp(WipeEdge(Out,Exit,Y),0.f,W);
        if(X>=W) continue;
        Out.Photo(Venue,X,Y,W-X,Tall,UV+FVector2f(X/W*Span.X,Span.Y*I/Strips),FVector2f((W-X)/W*Span.X,Span.Y/Strips),Alpha);
    }
}

void PaintEdge(FCircuitPainter& Out,float Progress)
{
    const float H=Out.Extent.Y;
    auto Band=[&](float Shift,float Width,FLinearColor Tint) {
        Out.Line(FVector2f(WipeEdge(Out,Progress,-20)+Shift,-20),FVector2f(WipeEdge(Out,Progress,H+20)+Shift,H+20),Tint,Width);
    };
    Band(4,24,Amber);
    Band(-28,8,Mint);
    Band(-46,3,Dim(Paper,.65f));
}

void PaintContours(FCircuitPainter& Out,double Now,float Age,float Motion)
{
    // Survey contours draw outward, then two buggies chase each other around one.
    const FVector2f Centre(Out.Extent.X*.5f+274.f,Out.Extent.Y*.5f-27.f);
    const float Drift=Motion*.05f*FMath::Sin(float(FMath::Fmod(Now,20.*PI))*.8f);
    auto Route=[&](float Angle,float Radius) {
        const float Warp=1.f+.049f*FMath::Cos(3.f*Angle+Drift*4.f)+.038f*FMath::Sin(5.f*Angle-Drift*6.f)+.016f*FMath::Sin(9.f*Angle);
        return Centre+FVector2f(FMath::Cos(Angle),FMath::Sin(Angle))*Radius*Warp;
    };
    for(int32 Band=0;Band<23;++Band) {
        const float Grown=Ease((Age-Band*.025f)/.8f);
        if(Grown<=0.f) continue;
        const bool Lane=Band==11;
        const auto Tint=Lane?Dim(Mint,.45f):Dim(Rail,FMath::Max(0.f,.73f-.06f*FMath::Abs(Band-11)));
        const int32 Steps=FMath::CeilToInt(112*Grown);
        FVector2f Last=Route(Band*.21f,36.f+Band*14.f);
        for(int32 I=1;I<=Steps;++I) {
            const FVector2f Next=Route(Band*.21f+I*(2.f*PI/112.f),36.f+Band*14.f);
            Out.Line(Last,Next,Tint,Lane?3.f:1.f);
            Last=Next;
        }
    }
    const float Fade=Ease((Age-.45f)/.5f);
    for(int32 Car=0;Car<2;++Car) {
        const float Theta=float(FMath::Fmod(Now,3.6)/3.6)*2.f*PI-Car*(.55f+.16f*FMath::Sin(float(FMath::Fmod(Now,7.)/7.)*2.f*PI));
        const auto Wake=Car?Amber:Mint;
        for(int32 I=0;I<24;++I)
            Out.Line(Route(Theta-I*.038f,190.f),Route(Theta-(I+1)*.038f,190.f),Dim(Wake,Fade*(1.f-I/24.f)*(Car?.5f:1.f)),5.f);
        const auto Tip=Route(Theta,190.f);
        Out.Box(Tip.X-10,Tip.Y-10,20,20,Dim(Carbon,Fade));
        Out.Box(Tip.X-6,Tip.Y-6,12,12,Dim(Car?Paper:Amber,Fade));
    }
}

void PaintChart(FCircuitPainter& Out,const FCircuitDeployment::FView& View,double Now,float Age,float Alpha)
{
    const auto& C=View.Card;
    constexpr float Side=252.f,Pad=16.f;
    const float Right=Out.Extent.X-(Out.Extent.X-1280.f)*.5f-52.f;
    const float Enter=Ease((Age-.35f)/.55f);
    Alpha*=Enter;
    if(Alpha<=0.f) return;
    const FVector2f P(Right-Side-Pad*2+(1.f-Enter)*46.f*C.Motion,(Out.Extent.Y-720.f)*.5f+98.f);
    Out.Box(P.X,P.Y,Side+Pad*2,Side+Pad*2+72.f,Dim(Color(0x0c1116,.80f),Alpha));
    Out.Box(P.X,P.Y,(Side+Pad*2)*Enter,3,Dim(Amber,Alpha));
    const FVector2f Map=P+FVector2f(Pad,Pad+4);
    const auto Grid=Dim(Color(0x39444d,.45f),Alpha);
    for(int32 I=0;I<=4;++I) {
        Out.Box(Map.X+Side*I/4,Map.Y,1,Side,Grid);
        Out.Box(Map.X,Map.Y+Side*I/4,Side,1,Grid);
    }
    FCircuitDeployment::Roads(Out,C.Venue,Map,Side,Age-.45f,Now,Dim(Paper,Alpha*.82f),2.2f,C.Motion);
    for(const auto& Site:ACircuitRoyale::PreviewSites(C.Venue)) {
        const auto Q=FCircuitDeployment::OnChart(C.Venue,FVector2D(Site.Position),Map,Side);
        Out.Box(Q.X-3,Q.Y-3,6,6,Dim(Carbon,Alpha));
        Out.Box(Q.X-2,Q.Y-2,4,4,Dim(Ice,Alpha));
    }
    const float Known=View.Start.IsSet() ? float(Now-View.StartKnownAt) : -1.f;
    const bool Locked=Known>=FCircuitDeployment::LockSeconds;
    const float LineY=Map.Y+Side+14.f;
    if(!Locked) {
        // Search the real road network for this match's starting point.
        const auto Nodes=FCircuitRoadPlanner::Nodes(C.Venue);
        const auto Edges=FCircuitRoadPlanner::Edges(C.Venue);
        if(!Edges.IsEmpty() && C.Motion>.01f) {
            const float Slow=Known>0.f ? Known/FCircuitDeployment::LockSeconds : 0.f;
            const int32 Beat=FMath::FloorToInt((Age-Slow*Slow*.28f)*11.f);
            const auto& Edge=Edges[GetTypeHash(uint32(Beat)*92821u+C.Tip)%Edges.Num()];
            const float Along=(GetTypeHash(uint32(Beat)*7919u+17u)%100)*.01f;
            const auto Q=FCircuitDeployment::OnChart(C.Venue,FMath::Lerp(Nodes[Edge.X],Nodes[Edge.Y],double(Along)),Map,Side);
            const auto Tint=Dim(Mint,Alpha*.8f);
            Out.Box(Q.X-8,Q.Y-8,16,1.5f,Tint);Out.Box(Q.X-8,Q.Y+7,16,1.5f,Tint);
            Out.Box(Q.X-8,Q.Y-8,1.5f,16,Tint);Out.Box(Q.X+7,Q.Y-8,1.5f,16,Tint);
        }
        Out.Text(TEXT("STARTING POINT"),Map.X,LineY,13,Dim(Muted,Alpha),EFace::Bold);
        const int32 Dots=1+FMath::FloorToInt(Age*4.f)%3;
        Out.Text(FString(TEXT("Searching"))+FString::ChrN(Dots,TCHAR('.')),Map.X,LineY+20,24,Dim(Paper,Alpha*.75f),EFace::Title);
        return;
    }
    const float Hit=Known-FCircuitDeployment::LockSeconds;
    const auto Q=FCircuitDeployment::OnChart(C.Venue,*View.Start,Map,Side);
    // Cross hairs close in from the frame, then a ring keeps the place visible.
    const float Close=C.Motion>.01f ? Ease(Hit/.38f) : 1.f;
    const auto Hair=Dim(Amber,Alpha*(.9f-.55f*Close));
    Out.Box(Map.X,Q.Y-.5f,(Q.X-Map.X)*Close,1.5f,Hair);
    Out.Box(FMath::Lerp(Map.X+Side,Q.X,Close),Q.Y-.5f,(Map.X+Side-Q.X)*Close,1.5f,Hair);
    Out.Box(Q.X-.5f,Map.Y,1.5f,(Q.Y-Map.Y)*Close,Hair);
    Out.Box(Q.X-.5f,FMath::Lerp(Map.Y+Side,Q.Y,Close),1.5f,(Map.Y+Side-Q.Y)*Close,Hair);
    for(int32 Ring=0;Ring<2;++Ring) {
        const float Phase=C.Motion>.01f ? FMath::Frac(Hit*.8f+Ring*.5f) : .45f;
        const float Radius=7.f+Phase*24.f;
        const auto Tint=Dim(Amber,Alpha*(1.f-Phase));
        FVector2f Last=Q+FVector2f(Radius,0);
        for(int32 I=1;I<=20;++I) {
            const float A=I*2.f*PI/20.f;
            const FVector2f Next=Q+FVector2f(FMath::Cos(A),FMath::Sin(A))*Radius;
            Out.Line(Last,Next,Tint,2.f);
            Last=Next;
        }
    }
    Out.Box(Q.X-6,Q.Y-6,12,12,Dim(Carbon,Alpha));
    Out.Box(Q.X-4,Q.Y-4,8,8,Dim(Amber,Alpha));
    const float Reveal=Ease(Hit/.3f);
    Out.Text(TEXT("YOU START NEAR"),Map.X,LineY,13,Dim(Amber,Alpha*Reveal),EFace::Bold);
    Out.Text(ACircuitRoyale::NearestLandmark(C.Venue,*View.Start),Map.X+(1.f-Reveal)*18.f*C.Motion,LineY+20,24,Dim(Paper,Alpha*Reveal),EFace::Title);
}
}

void FCircuitDeployment::Begin(EKind Kind,int32 Venue,int32 Format)
{
    // The opening levels of a fresh launch are one uninterrupted boot.
    if(Kind==EKind::Menu && !SeenMenu && Card.Kind==EKind::Boot && Card.StartedAt>0.) return;
    Card.Kind=Kind;
    Card.Venue=Venue;
    Card.Format=Format;
    Card.StartedAt=FPlatformTime::Seconds();
    Card.Tip=int32(GetTypeHash(FGuid::NewGuid())%UE_ARRAY_COUNT(Tips));
}
void FCircuitDeployment::ReachMenu() { SeenMenu=true; }
void FCircuitDeployment::SetMotion(float Amount) { Card.Motion=FMath::Clamp(Amount,0.f,1.f); }
const FCircuitDeployment::FCard& FCircuitDeployment::Current() { return Card; }

FVector2f FCircuitDeployment::OnChart(int32 Venue,FVector2D World,FVector2f Corner,float Side)
{
    const double Width=ACircuitRoyale::ChartWidth(Venue);
    return Corner+FVector2f(Side*(.5+World.Y/Width),Side*(.5-World.X/Width));
}

void FCircuitDeployment::Roads(FCircuitPainter& Out,int32 Venue,FVector2f Corner,float Side,float Age,double Now,FLinearColor Tint,float Width,float Motion)
{
    const auto Nodes=FCircuitRoadPlanner::Nodes(Venue);
    const auto Edges=FCircuitRoadPlanner::Edges(Venue);
    if(Edges.IsEmpty() || Age<=0.f) return;
    if(Motion<=.01f) Age=10.f;
    auto At=[&](int32 Node) { return OnChart(Venue,Nodes[Node],Corner,Side); };
    float Total=0.f;
    for(const auto& Edge:Edges) Total+=FVector2f::Distance(At(Edge.X),At(Edge.Y));
    // Trace at a constant speed so long mountain roads and short track segments match.
    const float Drawn=Total*Swing(Age/1.05f);
    float Before=0.f;
    for(const auto& Edge:Edges) {
        const auto A=At(Edge.X),B=At(Edge.Y);
        const float Length=FVector2f::Distance(A,B);
        const float Part=Length>0.f ? FMath::Clamp((Drawn-Before)/Length,0.f,1.f) : 1.f;
        if(Part>0.f) {
            const auto End=FMath::Lerp(A,B,Part);
            Out.Line(A,End,Dim(Carbon,Tint.A*.8f),Width+2.5f);
            Out.Line(A,End,Tint,Width);
        }
        Before+=Length;
    }
    if(Motion<=.01f || Age<.9f) return;
    // Traffic: short bright streaks running along the finished network.
    const float Fade=FMath::Clamp((Age-.9f)*2.f,0.f,1.f)*Tint.A;
    for(int32 Car=0;Car<4;++Car) {
        const float Travel=float(FMath::Fmod(Now*.07+Car*.25,1.))*Total;
        float Walk=0.f;
        for(const auto& Edge:Edges) {
            const auto A=At(Edge.X),B=At(Edge.Y);
            const float Length=FVector2f::Distance(A,B);
            if(Walk+Length<Travel || Length<=0.f) {Walk+=Length;continue;}
            const float Head=(Travel-Walk)/Length,Tail=FMath::Max(0.f,Head-15.f/Length);
            Out.Line(FMath::Lerp(A,B,Tail),FMath::Lerp(A,B,Head),Dim(Car%2?Amber:Mint,Fade),Width+1.2f);
            break;
        }
    }
}

void FCircuitDeployment::Wipe(FCircuitPainter& Out,float Progress,FLinearColor Cover)
{
    if(Progress>=1.f) return;
    const float W=Out.Extent.X,H=Out.Extent.Y;
    constexpr int32 Strips=48;
    for(int32 I=0;I<Strips;++I) {
        const float Y=H*I/Strips,X=FMath::Clamp(WipeEdge(Out,Progress,Y+H*.5f/Strips),0.f,W);
        if(X<W) Out.Box(X,Y,W-X,H/Strips+1.f,Cover);
    }
    PaintEdge(Out,Progress);
}

void FCircuitDeployment::Paint(FCircuitPainter& Out,const FView& View,double Now)
{
    const auto& C=View.Card;
    const float W=Out.Extent.X,H=Out.Extent.Y;
    const float Age=float(Now-C.StartedAt);
    const float Motion=C.Motion;
    const bool Moving=Motion>.01f;
    const bool District=C.Venue>=0 && C.Venue<ACircuitRoyale::VenueCount() && C.Kind!=EKind::Boot;
    const float Left=(W-1280.f)*.5f+52.f,Right=W-Left;
    const float Shown=1.f-FMath::Clamp(View.Exit*3.2f,0.f,1.f);
    // With reduced motion the card only fades.
    const float ExitWipe=Moving ? View.Exit : 0.f;
    const float Solid=Moving ? 1.f : 1.f-View.Exit;

    if(View.Exit<=0.f) Out.Box(0,0,W,H,Carbon);
    if(District) {
        const float Push=1.f-FMath::Exp(-Age*.22f);
        PaintPhoto(Out,C.Venue,1.10f-.075f*Push*Motion,(.35f-.7f*Push)*Motion,Solid,ExitWipe);
    }
    if(ExitWipe>0.f) PaintEdge(Out,ExitWipe);
    if(Shown<=0.f) return;

    const auto Clear=Color(0x0a1111,0.f);
    if(District) {
        Out.Fade(0,0,W,151,Dim(Color(0x0a1111,.80f),Shown),Clear,false);
        Out.Fade(0,H-345,W,286,Clear,Dim(Carbon,Shown),false);
        Out.Fade(0,0,W*.55f,H-59,Dim(Color(0x0a1111,.42f),Shown),Clear,true);
        Out.Box(0,H-59,W,59,Dim(Carbon,Shown));
    } else PaintContours(Out,Now,Age,Motion);

    // Logo strokes land one after another.
    auto Slide=[&](float Delay,float Seconds) { if(C.Kind==EKind::Boot) Delay*=.3f; return Moving ? Ease((Age-Delay)/Seconds) : 1.f; };
    if(C.Kind==EKind::Boot || !District) {
        const float X=(W-1280.f)*.5f,Y=(H-720.f)*.5f;
        for(int32 I=0;I<3;++I) {
            const float In=Slide(.08f+I*.07f,.3f);
            const FVector2f Foot(X+104.f+I*16.f,Y+226.f);
            Out.Line(Foot,Foot+FVector2f(11,-28)*In,Dim(Amber,Shown*In),10.f);
        }
        const float A=Slide(.18f,.5f),B=Slide(.28f,.5f);
        Out.Text(C.Kind==EKind::Join?TEXT("JOINING GAME"):TEXT("DISTRICT ROYALE"),X+171,Y+201,20,Dim(Mint,Shown*A),EFace::Bold);
        Out.Text(TEXT("DUST"),X+92-(1-A)*60,Y+227,113,Dim(Paper,Shown*A),EFace::Title);
        Out.Text(TEXT("CIRCUIT"),X+92-(1-B)*60,Y+325,113,Dim(Amber,Shown*B),EFace::Title);
        Out.Box(X+100,Y+456,330.f*Slide(.5f,.7f),3,Dim(Mint,Shown));
    } else {
        for(int32 I=0;I<3;++I) {
            const float In=Slide(.10f+I*.06f,.25f);
            Out.Line({Left+I*10,54},{Left+I*10+7*In,54-18*In},Dim(Amber,Shown*In),6);
        }
        Out.Text(TEXT("DUST CIRCUIT"),Left+41,31,22,Dim(Paper,Shown*Slide(.2f,.4f)),EFace::Title);
        Out.Text(FString::Printf(TEXT("DISTRICT   %02d  /  %02d"),C.Venue+1,ACircuitRoyale::VenueCount()),Right,35,16,Dim(Paper,Shown*Slide(.2f,.4f)),EFace::Bold,1.f);
        const float Kick=Slide(.30f,.4f),Name=Slide(.36f,.5f),Detail=Slide(.5f,.5f);
        FString Kicker=View.Kicker,Title=FString(ACircuitRoyale::VenueName(C.Venue)).ToUpper();
        if(Kicker.IsEmpty()) Kicker=C.Kind==EKind::Menu?TEXT("RETURNING TO THE GARAGE"):C.Kind==EKind::School?TEXT("PRACTICE GROUND"):TEXT("DISTRICT DEPLOYMENT");
        if(C.Kind==EKind::School) Title=TEXT("DRIVING SCHOOL");
        Out.Box(Left,H-190,30.f*Kick,3,Dim(Amber,Shown));
        Out.Text(Kicker,Left+42,H-199,16,Dim(Mint,Shown*Kick),EFace::Bold);
        Out.Text(Title,Left-3-(1-Name)*70.f,H-178,68,Dim(Paper,Shown*Name),EFace::Title);
        if(C.Kind==EKind::Race) {
            Out.Text(FString(ACircuitRoyale::FormatName(ECircuitFormat(C.Format)))+TEXT("   /   10 drivers   /   ")+ACircuitRoyale::VenueDescription(C.Venue),
                Left,H-96,18,Dim(Paper,Shown*Detail),EFace::Regular);
            PaintChart(Out,View,Now,Age,Shown);
        }
    }

    // Footer: a moving trail, what is happening, and one thing worth knowing.
    FCircuitLoading::Trail(Left,H-59,Right-Left,Now,[&](float X,float Y,float A,float B,FLinearColor Tint){Out.Box(X,Y,A,B,Dim(Tint,Shown));});
    FString Status=View.Status;
    if(Status.IsEmpty()) Status=C.Kind==EKind::Boot?TEXT("Starting up"):C.Kind==EKind::Menu?TEXT("Opening the garage"):
        C.Kind==EKind::Join?TEXT("Connecting to the host"):C.Kind==EKind::School?TEXT("Setting out the course"):TEXT("Loading the district");
    Out.Text(Status,Left,H-40,17,Dim(Paper,Shown),EFace::Regular);
    constexpr float Hold=5.5f;
    const float Cycle=FMath::Fmod(Age,Hold);
    const int32 Tip=(C.Tip+FMath::FloorToInt(FMath::Max(0.f,Age)/Hold))%UE_ARRAY_COUNT(Tips);
    // A lobby shows its address in the footer, so leave that line to it.
    if(Status.Len()<60) {
        const float TipFade=Moving ? FMath::Min(Ease((Cycle-.25f)/.4f),Ease((Hold-Cycle)/.3f)) : 1.f;
        Out.Text(Tips[Tip],Right,H-40,17,Dim(Muted,Shown*TipFade),EFace::Regular,1.f);
    }
    // Booting starts from a blank window, so show the title at once.
    if(Moving && View.Exit<=0.f && C.Kind!=EKind::Boot) Wipe(Out,(Age-.02f)/.62f,Carbon);
}
