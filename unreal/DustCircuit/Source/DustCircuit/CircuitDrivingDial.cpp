#include "CircuitHUD.h"
#include "CircuitRaceView.h"
#include "CircuitMapInk.h"
#include "Camera/PlayerCameraManager.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GlobalRenderResources.h"
#include "TextureResource.h"
#include "WheeledVehiclePawn.h"

using namespace CircuitMapInk;

namespace
{
FString DistanceText(double Metres)
{
    return Metres>=1000 ? FString::Printf(TEXT("%.1f km"),Metres*.001) : FString::Printf(TEXT("%d m"),FMath::RoundToInt(Metres));
}

// Lays a dashed or solid circle in world space, limited to the part inside the window.
void ZoneRing(FDialInk& Paint,const FMapView& V,FVector2D World,double RadiusCm,TFunctionRef<void(FVector2D,FVector2D,FVector2D,FVector2D)> Draw,double StepPixels,bool Dashed)
{
    const auto O=V.Project(World);
    const double R=RadiusCm*V.PixelsPerCm,D=FVector2D::Distance(V.Center,O);
    if(R<.5 || FMath::Abs(D-R)>V.Radius+24.) return;
    const double Reach=V.Radius+24.;
    const double Facing=FMath::Atan2(V.Center.Y-O.Y,V.Center.X-O.X);
    const double Half=D+R<=Reach || D<.01 ? PI : FMath::Acos(FMath::Clamp((D*D+R*R-Reach*Reach)/(2*D*R),-1.,1.));
    const int32 Count=2*FMath::Max(12,FMath::CeilToInt(PI*R/StepPixels));
    const double Step=2*PI/Count;
    const int32 First=FMath::FloorToInt((Facing-Half)/Step),Last=FMath::CeilToInt((Facing+Half)/Step);
    for(int32 I=First;I<Last && I<First+Count;++I) {
        if(Dashed && (I&1)) continue;
        const FVector2D A(FMath::Cos(I*Step),FMath::Sin(I*Step)),B(FMath::Cos((I+1)*Step),FMath::Sin((I+1)*Step));
        Draw(O+A*R,O+B*R,A,B);
    }
}
}

void ACircuitHUD::DrawDrivingDial(const FCircuitRaceView& Game,float S)
{
    const auto& Rig=Game.Rigs[Game.Watched];
    if(!Rig.Car.IsValid()) return;
    const auto Car=FVector2D(Rig.Position());
    const double Yaw=Rig.Car->GetActorRotation().Yaw;
    const double Dt=FMath::Min(double(GetWorld()->GetDeltaSeconds()),.1);
    // Snap to a new spectator vehicle, smooth small physics-driven heading changes.
    if(DialWatched!=Game.Watched) { DialYaw=Yaw; DialWatched=Game.Watched; DialZoom=Game.WideMinimap?1.:0.; }
    else DialYaw=FRotator::NormalizeAxis(DialYaw+FMath::FindDeltaAngleDegrees(DialYaw,Yaw)*(1.-FMath::Exp(-14.*Dt)));
    DialZoom=FMath::FInterpConstantTo(DialZoom,Game.WideMinimap?1.:0.,Dt,4.5);
    const double Angle=FMath::DegreesToRadians(DialYaw);
    const FVector2D Fwd(FMath::Cos(Angle),FMath::Sin(Angle)),Right(-Fwd.Y,Fwd.X);
    const FVector2D Screen(Canvas->SizeX/S,Canvas->SizeY/S);
    const FVector2D Center(Screen.X-150,Screen.Y-185);
    constexpr double R=118,Frame=5.5,Bezel=126;
    const auto* Driver=Cast<ACircuitDriver>(PlayerOwner);
    const bool Contrast=Driver && Driver->HighContrast();
    const double Across=FMath::Lerp(25000.,60000.,FMath::SmoothStep(0.,1.,DialZoom));
    const double K=2*R/Across;
    const auto Velocity=FVector2D(Rig.Car->GetVelocity());
    // The buggy sits below the middle, and lower still at speed, to show more of the road ahead.
    const double Bias=FMath::Clamp(FVector2D::DotProduct(Velocity,Fwd)*K*.8,-26.,18.);
    const auto Player=Center+FVector2D(0,22+Bias);
    const FMapView V{Center,Player,Car,Fwd,Right,R,K,ACircuitRoyale::ChartWidth(Game.Venue)};
    const double Outside=FVector2D::Distance(Car,Game.Zone.Center)-Game.Zone.Radius;
    const bool Danger=Outside>0 || Game.Zone.Radius<=0;
    const double Pulse=.5+.5*FMath::Sin(Game.Clock*5.);
    FDialInk Paint(Canvas,S,Center,R+1.5);

    // Lift the dial off the scene, then lay down the chart.
    Paint.Band(Center+FVector2D(0,2),R,Bezel+9,FLinearColor(0,0,0,.62f),FLinearColor(0,0,0,0));
    Paint.Disk(Center,R+2,Beyond(Game.Venue));
    Paint.Chart(V,Atlases[Game.Venue]);
    Paint.Masked=true;
    if(Contrast) Paint.Disk(Center,R+1,FLinearColor(.002,.006,.010,.45f));

    // Redraw roads as shapes so they stay sharp at every zoom and resolution.
    {
        const auto Nodes=FCircuitRoadPlanner::Nodes(Game.Venue);
        const double Lane=2*FMath::Max(2.1,FCircuitRoadPlanner::LaneHalfWidth(Game.Venue)*K);
        TArray<TPair<FVector2D,FVector2D>,TInlineAllocator<32>> Seen;
        for(const auto& Edge:FCircuitRoadPlanner::Edges(Game.Venue)) {
            const auto A=V.Project(Nodes[Edge.X]),B=V.Project(Nodes[Edge.Y]);
            if(FMath::PointDistToSegmentSquared(FVector(Center,0),FVector(A,0),FVector(B,0))<FMath::Square(R+Lane)) Seen.Emplace(A,B);
        }
        for(int32 Pass=0;Pass<2;++Pass) {
            const double Width=Pass?Lane:Lane+3.4;
            const auto Color=Pass?RoadInk(Game.Venue):Coal;
            for(const auto& E:Seen) {
                Paint.Line(E.Key,E.Value,Width,Color);
                Paint.Disk(E.Key,Width*.5,Color);
                Paint.Disk(E.Value,Width*.5,Color);
            }
        }
    }
    // The four open districts end at a wall on the edge of the chart.
    if(Game.Venue<4) {
        const double H=V.ChartWidth*.5;
        const FVector2D Corner[]={V.Project({H,H}),V.Project({H,-H}),V.Project({-H,-H}),V.Project({-H,H})};
        for(int32 I=0;I<4;++I) Paint.Line(Corner[I],Corner[(I+1)%4],1.6,Ivory.CopyWithNewOpacity(.55f));
    }

    // Storm: a clear wash outside the safe circle that glows along its edge.
    if(Game.Zone.Radius>0) {
        const auto Safe=V.Project(Game.Zone.Center);
        const double SafeRadius=Game.Zone.Radius*K,D=FVector2D::Distance(Center,Safe);
        const FLinearColor Wash=Ink(168,20,48,Contrast?.52f:.38f),Glow=Ink(255,64,72,.50f);
        if(D>=SafeRadius+R) Paint.Disk(Center,R+1,Wash);
        else if(D+R>SafeRadius) {
            constexpr int32 Columns=56;
            FVector2D Last[4];
            for(int32 I=0;I<=Columns;++I) {
                const double T=PI*I/Columns,X=Center.X-(R+1)*FMath::Cos(T),H=(R+1)*FMath::Sin(T);
                const double Half=FMath::Sqrt(FMath::Max(0.,SafeRadius*SafeRadius-FMath::Square(X-Safe.X)));
                const double Top=Center.Y-H,Bottom=Center.Y+H;
                const FVector2D P[]={{X,Top},{X,FMath::Clamp(Safe.Y-Half,Top,Bottom)},{X,FMath::Clamp(Safe.Y+Half,Top,Bottom)},{X,Bottom}};
                for(int32 J:{0,2}) if(I>0 && (P[J+1].Y>P[J].Y || Last[J+1].Y>Last[J].Y))
                    Paint.Quad(Last[J],P[J],P[J+1],Last[J+1],Wash,Wash);
                for(int32 J=0;J<4;++J) Last[J]=P[J];
            }
        }
        ZoneRing(Paint,V,Game.Zone.Center,Game.Zone.Radius,[&](FVector2D A,FVector2D B,FVector2D NA,FVector2D NB) {
            Paint.Quad(A,B,B+NB*15.,A+NA*15.,Glow,Glow.CopyWithNewOpacity(0.f));
        },5.,false);
        const auto Stroke=[&](double Width,FLinearColor Color) {
            return [&Paint,Width,Color](FVector2D A,FVector2D B,FVector2D,FVector2D){ Paint.Line(A,B,Width,Color); };
        };
        ZoneRing(Paint,V,Game.Zone.Center,Game.Zone.Radius,Stroke(4.,Coal.CopyWithNewOpacity(.75f)),5.,false);
        ZoneRing(Paint,V,Game.Zone.Center,Game.Zone.Radius,Stroke(2.,Mint),5.,false);
        if((FVector2D::Distance(Game.Zone.Center,Game.Zone.Forecast)+FMath::Abs(Game.Zone.Radius-Game.Zone.NextRadius))*K>2) {
            ZoneRing(Paint,V,Game.Zone.Forecast,Game.Zone.NextRadius,Stroke(3.8,Coal.CopyWithNewOpacity(.7f)),6.5,true);
            ZoneRing(Paint,V,Game.Zone.Forecast,Game.Zone.NextRadius,Stroke(1.9,Gold),6.5,true);
        }
    } else Paint.Disk(Center,R+1,Ink(168,20,48,.38f));

    // Where the camera looks, as a soft beam under every marker.
    if(const auto* Camera=PlayerOwner->PlayerCameraManager.Get()) {
        const double Look=FRotator::NormalizeAxis(Camera->GetCameraRotation().Yaw-DialYaw);
        const double Sweep=FMath::Clamp(double(Camera->GetFOVAngle()),25.,130.);
        constexpr double Reach=84.;
        constexpr int32 Rays=48;
        auto Alpha=[](int32 I){ return .34f*FMath::SmoothStep(0.f,1.f,FMath::Min(I,Rays-I)/14.f); };
        for(int32 I=0;I<Rays;++I) {
            const auto A=ClockHand(Look+Sweep*(double(I)/Rays-.5)),B=ClockHand(Look+Sweep*(double(I+1)/Rays-.5));
            Paint.Polygon({{Player,Ivory.CopyWithNewOpacity(.5f*(Alpha(I)+Alpha(I+1)))},{Player+A*Reach,Ivory.CopyWithNewOpacity(0.f)},{Player+B*Reach,Ivory.CopyWithNewOpacity(0.f)}});
        }
    }

    const bool Rally=Game.Sites.IsValidIndex(Game.SupplySite);
    const int32 RouteSite=Game.RouteSite();
    const bool SquadGoal=RouteSite!=INDEX_NONE && RouteSite==Game.SquadSite;
    const auto RouteInk=SquadGoal?Mint:Cyan;
    const auto* Goal=Game.Sites.IsValidIndex(RouteSite)?&Game.Sites[RouteSite]:nullptr;
    FCircuitRoadRoute Route;
    if(Goal && Outside<=0) {
        Route=RoadPlanner.Route(Game.Venue,Car,FVector2D(Goal->Position));
        if(!Route.Points.IsEmpty() && FVector2D::Distance(Car,FVector2D(Goal->Position))>2500) {
            TArray<FVector2D,TInlineAllocator<26>> Road;
            for(const auto& P:Route.Points) Road.Add(V.Project(P));
            // Dots lead to the road; a solid line means there is a road to follow.
            const auto Join=(Road[0]-Player).GetSafeNormal();
            const double Gap=FMath::Min(FVector2D::Distance(Player,Road[0]),2*R);
            for(int32 Pass=0;Pass<2;++Pass) {
                const auto Color=Pass?RouteInk:Coal;
                Paint.Path(Road,Pass?4.4:7.4,Color);
                for(double T=18.;T<Gap-3.;T+=8.) Paint.Disk(Player+Join*T,Pass?1.9:3.2,Color);
            }
        }
    }
    if(Outside>0 && Game.Zone.Radius>0) {
        // The shortest way to safety. Never imply this is a road.
        const auto Direction=(V.Project(Game.Zone.Center)-Player).GetSafeNormal();
        const FVector2D Side(-Direction.Y,Direction.X);
        for(double T=25.;T<Outside*K && T<R*2;T+=13.) {
            const auto P=Player+Direction*T;
            if(!V.Contains(P,8.)) break;
            const FVector2D Points[]={P-Side*4.5-Direction*3.,P+Direction*1.5,P+Side*4.5-Direction*3.};
            Paint.Path(Points,4.6,Coal);
            Paint.Path(Points,2.2,Mint);
        }
    }

    // Darken the rim a little so markers there stay legible.
    Paint.Band(Center,R*.80,R+1.5,FLinearColor(0,0,0,0),FLinearColor(.001,.004,.007,.50f));

    for(int32 I=0;I<Game.Sites.Num();++I) {
        const auto P=V.Project(FVector2D(Game.Sites[I].Position));
        if(I==RouteSite || !V.Contains(P,10) || FVector2D::DistSquared(P,Player)<18*18) continue;
        const bool Special=I==Game.SquadSite || I==Game.SupplySite;
        if(Special) Paint.Pin(P,5.,I==Game.SquadSite?Mint:Gold);
        else {
            const FVector2D Points[]={P-FVector2D(0,5),P+FVector2D(5,0),P+FVector2D(0,5),P-FVector2D(5,0)};
            Paint.Path(Points,3.8,Coal,true);
            Paint.Badge(Points,Coal,Ivory,1.6);
        }
    }
    // Keep pickups and rivals at bumper range from hiding beneath the player's marker.
    auto ClearPlayer=[&](FVector2D P,double Reach=19.) {
        const auto Delta=P-Player;
        return Delta.SizeSquared()<Reach*Reach ? Player+Delta.GetSafeNormal()*Reach : P;
    };
    // A rack can leave several boxes a few metres apart, so group them in screen space.
    struct FParcelMark { FVector2D Anchor; bool Fresh,Salvage,Nearby,Stacked; };
    TArray<FParcelMark,TInlineAllocator<32>> Parcels;
    for(const auto& Cache:Game.Caches) {
        if(!Cache.Available) continue;
        const FVector2D W(Cache.Position);
        const bool Nearby=FVector2D::DistSquared(Car,W)<=5000.*5000.;
        if(Cache.IsSalvage && !Nearby) continue;
        const auto P=V.Project(W);
        if(!V.Contains(P,10)) continue;
        const auto Anchor=ClearPlayer(P,21.);
        if(auto* Group=Parcels.FindByPredicate([&](const FParcelMark& Other){ return FVector2D::DistSquared(Anchor,Other.Anchor)<14.*14.; })) {
            Group->Stacked=true;
            Group->Fresh|=!Cache.IsSalvage;
            Group->Salvage|=Cache.IsSalvage;
            Group->Nearby|=Nearby;
        } else Parcels.Add(FParcelMark{Anchor,!Cache.IsSalvage,Cache.IsSalvage,Nearby,false});
    }
    for(const auto& Mark:Parcels) {
        const double Size=Mark.Nearby?4.7:3.8;
        const FVector2D Step=Mark.Stacked?FVector2D(1.9,-1.9):FVector2D::ZeroVector;
        if(Mark.Stacked) Paint.Crate(Mark.Anchor+Step,Size,Mark.Fresh?Gold:Ivory);
        Paint.Crate(Mark.Anchor-Step,Size,Mark.Salvage?Ivory:Gold);
    }
    // Speed offsets the car from the middle, so cast from the car to the rim for a true bearing.
    auto AtRim=[&](FVector2D Target,double Padding,FVector2D& D) {
        D=(Target-Player).GetSafeNormal();
        const auto Inset=Player-Center;
        const double Along=FVector2D::DotProduct(Inset,D);
        return Player+D*(-Along+FMath::Sqrt(FMath::Max(0.,Along*Along+FMath::Square(R-Padding)-Inset.SizeSquared())));
    };
    FVector2D Bearing;
    for(int32 I=0;I<Game.Rigs.Num();++I) {
        const auto& Other=Game.Rigs[I];
        if(I==Game.Watched || !Other.Alive()) continue;
        const auto P=V.Project(FVector2D(Other.Position()));
        if(Game.Allied(Game.Watched,I)) {
            if(V.Contains(P,10)) Paint.Arrow(ClearPlayer(P),ClockHand(Other.Car->GetActorRotation().Yaw-DialYaw),7.6,Mint,1.5);
            else { const auto Edge=AtRim(P,8.,Bearing); Paint.Pointer(Edge,Bearing,6.4,Mint); }
        } else if(EnemyContacts.Contains(I)) {
            if(V.Contains(P,9)) {
                const auto Dot=ClearPlayer(P);
                Paint.Ring(Dot,7.+4.*Pulse,1.6,Coral.CopyWithNewOpacity(.75f*(1.-Pulse)));
                Paint.Disk(Dot,6.4,Coal);
                Paint.Disk(Dot,4.8,Coral);
                Paint.Disk(Dot,1.6,Ivory);
            } else { const auto Edge=AtRim(P,8.,Bearing); Paint.Pointer(Edge,Bearing,7.4,Coral); }
        }
    }
    Paint.Masked=false;
    const auto Nose=ClockHand(FMath::FindDeltaAngleDegrees(DialYaw,Yaw));
    Paint.Disk(Player+FVector2D(0,1.5),17.,FLinearColor(0,0,0,.50f),FLinearColor(0,0,0,0));
    Paint.Arrow(Player,Nose,11.5,Ivory,1.9);

    // Frame: one dark band, one fine line, and a north marker that travels round it.
    Paint.Band(Center,R-.6,R+.6,Coal.CopyWithNewOpacity(0.f),Coal);
    Paint.Band(Center,R+.6,R+Frame,Coal,Coal);
    Paint.Ring(Center,R+Frame,1.7,Danger?FMath::Lerp(Coral,Ink(120,28,30),float(Pulse)):Ink(196,204,204));
    for(int32 Deg=45;Deg<360;Deg+=45) {
        const auto D=ClockHand(Deg-DialYaw);
        const bool Major=Deg%90==0;
        Paint.Line(Center+D*(R+(Major?-3.5:.8)),Center+D*(R+Frame-1.2),Major?2.2:1.2,Major?Ivory:Ink(130,142,146));
    }
    const auto North=Center+ClockHand(-DialYaw)*(R+Frame*.5);
    Paint.Disk(North,10.4,Coal);
    Paint.Disk(North,8.7,Gold);

    if(Goal && Outside<=0) {
        const auto Target=V.Project(FVector2D(Goal->Position));
        if(!V.Contains(Target,14)) {
            auto Edge=AtRim(Target,11.,Bearing);
            // Step inside the north badge when both share a bearing.
            if(FVector2D::DistSquared(Edge,North)<24.*24.) Edge=AtRim(Target,27.,Bearing);
            Paint.RimPin(Edge,Bearing,6.4,RouteInk);
        } else if(FVector2D::DistSquared(Target,Player)>16*16) Paint.Pin(Target,6.4,RouteInk);
    }
    if(Outside>0 && Game.Zone.Radius>0) {
        const auto Safe=V.Project(Game.Zone.Center);
        if(!V.Contains(Safe,12)) { const auto Edge=AtRim(Safe,8.,Bearing); Paint.Pointer(Edge,Bearing,9.,Mint); }
    }

    // One chip in the spare corner: the zoom key and how much ground the dial covers.
    const FVector2D Chip=Center+FVector2D(96,117.5);
    auto Pill=[&](FVector2D P,double Half,double Round,FLinearColor Color) {
        Paint.Line(P-FVector2D(Half,0),P+FVector2D(Half,0),Round*2,Color);
        for(int32 Sign:{-1,1}) for(int32 I=0;I<12;++I) {
            const auto A=ClockHand(Sign*15.*I),B=ClockHand(Sign*15.*(I+1));
            const auto O=P+FVector2D(Sign*Half,0);
            const double In=Round-.5/S,Out=Round+.5/S;
            Paint.Polygon({{O,Color},{O+A*In,Color},{O+B*In,Color}});
            Paint.Quad(O+A*In,O+B*In,O+B*Out,O+A*Out,Color,Color.CopyWithNewOpacity(0.f));
        }
    };
    Pill(Chip,21.5,8.6,Coal.CopyWithNewOpacity(.94f));
    Paint.Disk(Chip-FVector2D(21.5,0),6.6,Ivory);

    const ACircuitRoyale::FSite* Nearest=nullptr;
    double Distance=MAX_dbl;
    for(const auto& Site:Game.Sites) {
        const double Gap=FVector2D::DistSquared(Car,FVector2D(Site.Position));
        if(Gap<Distance) {Nearest=&Site; Distance=Gap;}
    }
    const bool Arrived=Goal && FVector2D::Distance(Car,FVector2D(Goal->Position))<=2500.;
    const FLinearColor Back(Coal.R,Coal.G,Coal.B,Contrast?.98f:.88f);
    const FLinearColor Soft(Coal.R,Coal.G,Coal.B,Contrast?.95f:.66f);
    const bool Guidance=Goal && Outside<=0 && !Arrived && !Route.Points.IsEmpty();
    const bool RallyTag=(SquadGoal || (Rally && RouteSite==Game.SupplySite)) && Outside<=0;
    Paint.Flush();
    DrawLabel(TEXT("N"),North-FVector2D(0,8.1),14.5,S,Coal,TEXT("Bold"),.5);
    DrawLabel(Driver && Driver->UsingGamepad()?TEXT("Y"):TEXT("Z"),Chip-FVector2D(21.5,6.6),12,S,Coal,TEXT("Bold"),.5);
    DrawLabel(DistanceText(Game.WideMinimap?600.:250.),Chip+FVector2D(7,-6.9),12.5,S,Ivory,TEXT("Bold"),.5);
    if(Guidance || RallyTag) {
        const float Height=(Guidance?26:0)+(RallyTag?18:0);
        const auto Cue=Center-FVector2D(90,Bezel+14+Height);
        DrawScrim(Cue,{180,Height},S,Soft,Back);
        DrawRect(RouteInk,Cue.X*S,Cue.Y*S,2*S,Height*S);
        if(RallyTag)
            DrawLabel(SquadGoal?TEXT("SQUAD RALLY"):TEXT("SUPPLY RALLY"),Cue+FVector2D(90,2),12,S,SquadGoal?Mint:Gold,TEXT("Bold"),.5);
        if(Guidance) {
            const FString Order=Route.Instruction(Car,Fwd,Velocity.Size());
            const double Turn=Order.StartsWith(TEXT("Turn left"))?-90.:Order.StartsWith(TEXT("Turn right"))?90.:Order.StartsWith(TEXT("Turn around"))?180.:0.;
            // Off the road, point at where to join it. On the road, show the coming turn.
            const bool Seek=Order.StartsWith(TEXT("Join road")) || Order.StartsWith(TEXT("Approach"));
            const auto Toward=(V.Project(Route.Points[0])-Player).GetSafeNormal();
            Paint.Arrow(Cue+FVector2D(16,(RallyTag?18:0)+13.5),Seek && !Toward.IsNearlyZero()?Toward:ClockHand(Turn),7.,RouteInk,1.2);
            DrawLabel(Order,Cue+FVector2D(30,(RallyTag?18:0)+4),15.5,S,Ivory,TEXT("Bold"));
        }
    }
    const bool Overtime=Game.Zone.Radius<=0;
    const FString Title=Overtime ? TEXT("Overtime") : Outside>0 ? TEXT("Safe zone") : (Goal ? Goal->Name : (Nearest ? Nearest->Name : Game.VenueName(Game.Venue)));
    const FString Value=Overtime ? FString::Printf(TEXT("-%.0f/s"),Game.Zone.Damage) :
        Outside>0 ? DistanceText(FMath::CeilToDouble(Outside*.01)) : (Goal ? (Arrived ? TEXT("Arrived") : DistanceText(Route.Metres)) : (Nearest ? DistanceText(FMath::Sqrt(Distance)*.01) : FString()));
    const auto Accent=Overtime ? Coral : Outside>0 ? Mint : (Goal ? RouteInk : Gold);
    const auto L=Center+FVector2D(-126,Bezel+8);
    DrawScrim(L,{252,30},S,Back,Soft,true);
    DrawRect(Accent,L.X*S,L.Y*S,2*S,30*S);
    if(Overtime) DrawLabel(TEXT("!"),L+FVector2D(16,5),17,S,Accent,TEXT("Bold"),.5);
    else if(Outside>0) {
        const auto Delta=Game.Zone.Center-Car;
        const double Heading=FMath::RadiansToDegrees(FMath::Atan2(Delta.Y,Delta.X));
        Paint.Arrow(L+FVector2D(16,15.5),ClockHand(Heading-Yaw),7.2,Accent,1.2);
    }
    else Paint.Pin(L+FVector2D(16,23.5),5.,Accent);
    Paint.Flush();
    DrawLabel(Title,L+FVector2D(29,6),Title.Len()>15?14:16,S,Ivory,TEXT("Bold"));
    DrawLabel(Value,L+FVector2D(243,6),15,S,Accent,TEXT("Bold"),1);
}
