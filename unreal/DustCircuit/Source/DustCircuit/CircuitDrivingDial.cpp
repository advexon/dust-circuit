#include "CircuitHUD.h"
#include "CircuitRaceView.h"
#include "CircuitMapGlyph.h"
#include "Camera/PlayerCameraManager.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GlobalRenderResources.h"
#include "TextureResource.h"
#include "WheeledVehiclePawn.h"

namespace
{
constexpr int RimSteps=96;
const FLinearColor Coal=FLinearColor::FromSRGBColor(FColor(9,17,22));
const FLinearColor Trim=FLinearColor::FromSRGBColor(FColor(106,123,130));
const FLinearColor Ivory=FLinearColor::FromSRGBColor(FColor(255,248,233));
const FLinearColor Gold=FLinearColor::FromSRGBColor(FColor(255,189,86));
const FLinearColor Cyan=FLinearColor::FromSRGBColor(FColor(92,224,255));
const FLinearColor Mint=FLinearColor::FromSRGBColor(FColor(119,228,197));
const FLinearColor Coral=FLinearColor::FromSRGBColor(FColor(255,108,84));

FVector2D ClockHand(double Degrees)
{
    double Sin,Cos;
    FMath::SinCos(&Sin,&Cos,FMath::DegreesToRadians(Degrees));
    return {Sin,-Cos};
}

const TArray<FVector2D>& Rim()
{
    static const TArray<FVector2D> Points=[]{
        TArray<FVector2D> V;
        for(int I=0;I<RimSteps;++I) V.Add(ClockHand(360.*I/RimSteps));
        return V;
    }();
    return Points;
}

struct FMapView
{
    FVector2D Center,Player,World,Forward,Right;
    double Radius,PixelsPerCm,ChartWidth;

    FVector2D Project(FVector2D P) const
    {
        const auto D=P-World;
        return Player+FVector2D(FVector2D::DotProduct(D,Right),-FVector2D::DotProduct(D,Forward))*PixelsPerCm;
    }
    FVector2D UV(FVector2D P) const
    {
        const auto D=(P-Player)/PixelsPerCm;
        const auto W=World+Right*D.X-Forward*D.Y;
        return {.5+W.Y/ChartWidth,.5-W.X/ChartWidth};
    }
    bool Contains(FVector2D P,double Padding) const
    {
        return FVector2D::DistSquared(P,Center)<=FMath::Square(Radius-Padding);
    }
    bool Clip(FVector2D& A,FVector2D& B,double Padding=2.) const
    {
        const auto D=B-A,From=A-Center;
        const double Length2=D.SizeSquared();
        if(Length2<.00001) return false;
        const double T=-FVector2D::DotProduct(From,D)/Length2;
        const double Inside=FMath::Square(Radius-Padding)-(From+D*T).SizeSquared();
        if(Inside<=0) return false;
        const double Half=FMath::Sqrt(Inside/Length2);
        const double Start=FMath::Max(0.,T-Half),End=FMath::Min(1.,T+Half);
        if(Start>=End) return false;
        B=A+D*End; A+=D*Start;
        return true;
    }
};

struct FDialPaint
{
    UCanvas* Canvas;
    double Scale;

    FCanvasUVTri Tri(FVector2D A,FVector2D B,FVector2D C,FLinearColor Color) const
    {
        FCanvasUVTri T{};
        T.V0_Pos=A*Scale; T.V1_Pos=B*Scale; T.V2_Pos=C*Scale;
        T.V0_Color=T.V1_Color=T.V2_Color=Color;
        return T;
    }
    void Fill(const TArray<FCanvasUVTri>& Shapes,const FTexture* Tex=GWhiteTexture) const
    {
        if(Shapes.IsEmpty()) return;
        FCanvasTriangleItem Item(Shapes,Tex);
        Item.BlendMode=SE_BLEND_Translucent;
        Canvas->DrawItem(Item);
    }
    void Line(FVector2D A,FVector2D B,FLinearColor Color,float Width) const
    {
        FCanvasLineItem Item(A*Scale,B*Scale);
        Item.SetColor(Color); Item.LineThickness=Width*Scale;
        Canvas->DrawItem(Item);
    }
    void Disk(FVector2D P,double Radius,FLinearColor Color,int Steps=RimSteps) const
    {
        TArray<FCanvasUVTri> Fan;
        Fan.Reserve(Steps);
        for(int I=0;I<Steps;++I)
            Fan.Add(Tri(P,P+Rim()[I*RimSteps/Steps]*Radius,P+Rim()[((I+1)%Steps)*RimSteps/Steps]*Radius,Color));
        Fill(Fan);
    }
    void Arrow(FVector2D P,FVector2D D,double Size,FLinearColor Color) const
    {
        const FVector2D Side(-D.Y,D.X);
        for(int Pass=0;Pass<2;++Pass) {
            const auto Ink=Pass ? Color : Coal;
            const double S=Size*(Pass ? 1.:1.36);
            const auto Tip=P+D*S,Tail=P-D*.26*S;
            Fill({Tri(Tip,Tail,P+Side*.72*S-D*.75*S,Ink),Tri(Tip,P-Side*.72*S-D*.75*S,Tail,Ink)});
        }
    }
    // Ground-locked ticks make speed and distance legible across empty stretches.
    // Draw the grid and its survey crosses in one batch, behind every live icon.
    void Grid(const FMapView& V,double Step) const
    {
        const auto Tile=FVector2D(FMath::RoundToDouble(V.World.X/Step),FMath::RoundToDouble(V.World.Y/Step))*Step;
        const FLinearColor Fine(.008,.035,.053,.26),Pin(.82,.93,1.,.46);
        const int Count=FMath::CeilToInt((V.Radius+(V.Center-V.Player).Size())/(Step*V.PixelsPerCm)+.5);
        TArray<FCanvasUVTri> Mesh;
        Mesh.Reserve(124);
        auto Strip=[&](FVector2D A,FVector2D B,FVector2D Half,FLinearColor Color) {
            Mesh.Add(Tri(A-Half,B-Half,B+Half,Color));
            Mesh.Add(Tri(B+Half,A+Half,A-Half,Color));
        };
        const FVector2D North(V.Right.X,-V.Forward.X),East(V.Right.Y,-V.Forward.Y);
        for(int I=-Count;I<=Count;++I) {
            for(const auto Axis:{FVector2D(1,0),FVector2D(0,1)}) {
                const auto Other=FVector2D(-Axis.Y,Axis.X);
                const auto P=Tile+Axis*(Step*I);
                auto A=V.Project(P-Other*(Step*Count)),B=V.Project(P+Other*(Step*Count));
                if(!V.Clip(A,B,1.)) continue;
                const auto T=(B-A).GetSafeNormal();
                Strip(A,B,FVector2D(T.Y,-T.X)*.46,Fine);
            }
            for(int J=-Count;J<=Count;++J) {
                const auto P=V.Project(Tile+FVector2D(I,J)*Step);
                if(!V.Contains(P,4)) continue;
                Strip(P-North*2.,P+North*2.,East*.44,Pin);
                Strip(P-East*2.,P+East*2.,North*.44,Pin);
            }
        }
        Fill(Mesh);
    }
    void Chevron(FVector2D P,FVector2D D,FLinearColor Color) const
    {
        const FVector2D Side(-D.Y,D.X);
        for(int Pass=0;Pass<2;++Pass) {
            const auto Ink=Pass?Color:Coal;
            const double Width=Pass?3.9:5.1;
            const auto Tip=P+D*(Pass?3.1:4.7),Cut=P-D*(Pass?.1:1.7);
            const auto Tail=P-D*(Pass?.95:1.55);
            Fill({Tri(Tip,Cut,Tail+Side*Width,Ink),Tri(Tip,Tail-Side*Width,Cut,Ink)});
        }
    }
    void Map(const FMapView& View,UTexture2D* Texture) const
    {
        if(!Texture || !Texture->GetResource()) return;
        TArray<FVector2D,TInlineAllocator<104>> Hull;
        for(const auto& D:Rim()) Hull.Add(View.Center+D*View.Radius);
        const auto Mid=View.UV(View.Center);
        const double Span=View.Radius/(View.PixelsPerCm*View.ChartWidth);
        // Only clip the geographic footprint when our view straddles the district border.
        if(Mid.X<Span || Mid.Y<Span || Mid.X>1-Span || Mid.Y>1-Span) {
            for(int Side=0;Side<4 && !Hull.IsEmpty();++Side) {
                auto Distance=[&](FVector2D P) {
                    const auto UV=View.UV(P);
                    const double V=Side<2 ? UV.X : UV.Y;
                    return (Side%2) ? 1.-V : V;
                };
                decltype(Hull) Clipped;
                auto A=Hull.Last();
                double DA=Distance(A);
                for(const auto& B:Hull) {
                    const double DB=Distance(B);
                    if((DA>=0)!=(DB>=0)) Clipped.Add(A+(B-A)*(DA/(DA-DB)));
                    if(DB>=0) Clipped.Add(B);
                    A=B; DA=DB;
                }
                Hull=MoveTemp(Clipped);
            }
        }
        if(Hull.Num()<3) return;
        TArray<FCanvasUVTri> Fan;
        Fan.Reserve(Hull.Num()-2);
        for(int I=1;I+1<Hull.Num();++I) {
            auto T=Tri(Hull[0],Hull[I],Hull[I+1],FLinearColor::White);
            T.V0_UV=View.UV(Hull[0]); T.V1_UV=View.UV(Hull[I]); T.V2_UV=View.UV(Hull[I+1]);
            Fan.Add(T);
        }
        Fill(Fan,Texture->GetResource());
    }
    void StormTint(const FMapView& View,FVector2D Safe,double SafeRadius) const
    {
        const auto Center=View.Center;
        const double R=View.Radius,D=FVector2D::Distance(Center,Safe);
        if(D+R<=SafeRadius) return;
        const FLinearColor Shade(.33,.051,.04,.28);
        if(D>=SafeRadius+R) {Disk(Center,R,Shade); return;}
        // Integrate the two outside intervals in each column, clipped to the dial.
        TArray<FCanvasUVTri> Mesh;
        Mesh.Reserve(4*RimSteps);
        FVector2D Last[4];
        for(int I=0;I<=RimSteps/2;++I) {
            const double A=PI*I/(RimSteps/2);
            const double X=Center.X-R*FMath::Cos(A), H=R*FMath::Sin(A);
            const double Inside=SafeRadius*SafeRadius-FMath::Square(X-Safe.X);
            const double Half=FMath::Sqrt(FMath::Max(0.,Inside));
            const double Top=Center.Y-H,Bottom=Center.Y+H;
            const FVector2D P[]={{X,Top},{X,FMath::Clamp(Safe.Y-Half,Top,Bottom)},
                                 {X,FMath::Clamp(Safe.Y+Half,Top,Bottom)},{X,Bottom}};
            for(int J:{0,2}) if(I>0 && (P[J+1].Y>P[J].Y || Last[J+1].Y>Last[J].Y)) {
                Mesh.Add(Tri(Last[J],P[J],P[J+1],Shade));
                Mesh.Add(Tri(Last[J],P[J+1],Last[J+1],Shade));
            }
            for(int J=0;J<4;++J) Last[J]=P[J];
        }
        Fill(Mesh);
    }
    void Ring(const FMapView& V,FVector2D World,double MetresCm,FLinearColor Ink,bool Dashed) const
    {
        const auto O=V.Project(World);
        const double R=MetresCm*V.PixelsPerCm,D=FVector2D::Distance(V.Center,O);
        if(R<.5 || FMath::Abs(D-R)>V.Radius) return;
        // Restrict the arc to the onscreen part of even the opening 900 m circle.
        const double Facing=FMath::Atan2(V.Center.Y-O.Y,V.Center.X-O.X);
        const double Half=D+R<=V.Radius || D<.01 ? PI :
            FMath::Acos(FMath::Clamp((D*D+R*R-V.Radius*V.Radius)/(2*D*R),-1.,1.));
        const int Count=FMath::Max(12,FMath::CeilToInt(2*PI*R/(Dashed?5.5:9.)));
        const double Step=2*PI/Count;
        const int First=FMath::FloorToInt((Facing-Half)/Step),Last=FMath::CeilToInt((Facing+Half)/Step);
        auto At=[&](int I){return O+FVector2D(FMath::Cos(I*Step),FMath::Sin(I*Step))*R;};
        TArray<TPair<FVector2D,FVector2D>,TInlineAllocator<96>> Segments;
        for(int I=First;I<Last;++I) {
            if(Dashed && (I&1)) continue;
            auto A=At(I),B=At(I+1);
            if(V.Clip(A,B)) Segments.Emplace(A,B);
        }
        for(auto& Segment:Segments) Line(Segment.Key,Segment.Value,Coal,2.8f);
        for(auto& Segment:Segments) Line(Segment.Key,Segment.Value,Ink,1.4f);
    }
};

FString DistanceText(double Metres)
{
    return Metres>=1000 ? FString::Printf(TEXT("%.1f km"),Metres*.001) : FString::Printf(TEXT("%d m"),FMath::RoundToInt(Metres));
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
    if(DialWatched!=Game.Watched) { DialYaw=Yaw; DialWatched=Game.Watched; }
    else DialYaw=FRotator::NormalizeAxis(DialYaw+FMath::FindDeltaAngleDegrees(DialYaw,Yaw)*(1.-FMath::Exp(-14.*Dt)));
    const double A=FMath::DegreesToRadians(DialYaw);
    const FVector2D Fwd(FMath::Cos(A),FMath::Sin(A)),Right(-Fwd.Y,Fwd.X);
    const FVector2D Screen(Canvas->SizeX/S,Canvas->SizeY/S);
    const FVector2D Center(Screen.X-150,Screen.Y-185);
    constexpr double R=110,Bezel=126;
    const auto* Driver=Cast<ACircuitDriver>(PlayerOwner);
    const bool Contrast=Driver && Driver->HighContrast();
    const double ScaleM=Game.WideMinimap?100.:50.;
    const double K=2*R/(Game.WideMinimap?60000.:25000.);
    const auto Velocity=FVector2D(Rig.Car->GetVelocity());
    const double Bias=FMath::Clamp(FVector2D::DotProduct(Velocity,Fwd)*K*.9,-13.,23.);
    const auto Player=Center+FVector2D(0,6+Bias);
    const FMapView V{Center,Player,Car,Fwd,Right,R,K,ACircuitRoyale::ChartWidth(Game.Venue)};
    const FDialPaint Paint{Canvas,S};
    Paint.Disk(Center+FVector2D(0,1.4),Bezel+1.8,FLinearColor(0,0,0,.60));
    Paint.Disk(Center,Bezel,Trim);
    Paint.Disk(Center,Bezel-1.,Coal);
    Paint.Disk(Center,R+1.,Trim);
    Paint.Disk(Center,R,FLinearColor(.024,.037,.038,1));
    Paint.Map(V,Atlases[Game.Venue]);
    Paint.Disk(Center,R,FLinearColor(.005,.026,.044,Contrast?.40:.23));
    Paint.Grid(V,ScaleM*100.);
    // Show where the camera looks while preserving the buggy's steering reference.
    // A soft edge falloff keeps the map readable without tinting its center.
    {
        TArray<FCanvasUVTri> Overlay;
        Overlay.Reserve(RimSteps*2+36);
        const FLinearColor Clear(0,0,0,0),Edge(.002,.009,.014,.56);
        for(int I=0;I<RimSteps;++I) {
            const auto& D=Rim()[I];
            const auto& E=Rim()[(I+1)%RimSteps];
            const auto Inner=Center+D*(R*.72),Outer=Center+D*R;
            const auto NextInner=Center+E*(R*.72),NextOuter=Center+E*R;
            auto First=Paint.Tri(Inner,Outer,NextOuter,Edge);
            First.V0_Color=Clear;
            auto Second=Paint.Tri(NextOuter,NextInner,Inner,Clear);
            Second.V0_Color=Edge;
            Overlay.Add(First);
            Overlay.Add(Second);
        }
        if(const auto* Camera=PlayerOwner->PlayerCameraManager.Get()) {
            const double Look=FRotator::NormalizeAxis(Camera->GetCameraRotation().Yaw-DialYaw);
            const double Sweep=FMath::Clamp(double(Camera->GetFOVAngle()),25.,130.);
            const FLinearColor Ink(.62,.88,1.,.42),Fade(.39,.73,1.,.03);
            constexpr double Reach=75.; // Inside even at maximum forward bias.
            auto Previous=Player+ClockHand(Look-.5*Sweep)*Reach;
            for(int I=1;I<=22;++I) {
                const auto Next=Player+ClockHand(Look+Sweep*(I/22.-.5))*Reach;
                auto& Fan=Overlay.Add_GetRef(Paint.Tri(Player,Previous,Next,Fade));
                Fan.V0_Color=Ink;
                Previous=Next;
            }
            for(const int Sign:{-1,1}) {
                const auto Arm=ClockHand(Look+Sign*Sweep*.5);
                const FVector2D Side(-Arm.Y,Arm.X);
                const auto Start=Player+Arm*11.;
                auto& Guide=Overlay.Add_GetRef(Paint.Tri(Start-Side*1.5,Start+Side*1.5,Player+Arm*Reach,Ivory));
                Guide.V2_Color=Fade;
            }
        }
        Paint.Fill(Overlay);
    }
    Paint.StormTint(V,V.Project(Game.Zone.Center),Game.Zone.Radius*K);
    Paint.Ring(V,Game.Zone.Center,Game.Zone.Radius,Mint,false);
    if((FVector2D::Distance(Game.Zone.Center,Game.Zone.Forecast)+FMath::Abs(Game.Zone.Radius-Game.Zone.NextRadius))*K>2)
        Paint.Ring(V,Game.Zone.Forecast,Game.Zone.NextRadius,Gold,true);

    const bool Rally=Game.Sites.IsValidIndex(Game.SupplySite);
    const int32 RouteSite=Game.RouteSite();
    const bool SquadGoal=RouteSite!=INDEX_NONE && RouteSite==Game.SquadSite;
    const auto RouteInk=SquadGoal?Mint:Cyan;
    const double Outside=FVector2D::Distance(Car,Game.Zone.Center)-Game.Zone.Radius;
    const auto* Goal=Game.Sites.IsValidIndex(RouteSite)?&Game.Sites[RouteSite]:nullptr;
    FCircuitRoadRoute Route;
    if(Goal && Outside<=0) {
        Route=RoadPlanner.Route(Game.Venue,Car,FVector2D(Goal->Position));
        auto Segment=[&](FVector2D A0,FVector2D B0,FLinearColor C,float Width,bool Dotted) {
            if(!V.Clip(A0,B0,1.5)) return;
            if(!Dotted) {Paint.Line(A0,B0,C,Width);return;}
            const auto D=(B0-A0).GetSafeNormal();
            const double Length=FVector2D::Distance(A0,B0);
            for(double T=0;T<Length;T+=8.) Paint.Line(A0+D*T,A0+D*FMath::Min(T+4.,Length),C,Width);
        };
        if(!Route.Points.IsEmpty() && FVector2D::Distance(Car,FVector2D(Goal->Position))>2500) {
            for(int Pass=0;Pass<2;++Pass) {
                auto Last=Player;
                for(int I=0;I<Route.Points.Num();++I) {
                    const auto P=V.Project(Route.Points[I]);
                    Segment(Last,P,Pass ? RouteInk : Coal,Pass ? 3.5f : 6.2f,I==0);
                    Last=P;
                }
            }
            // Place arrows along the actual road path. Keep the off-road join dotted.
            double Next=25.;
            for(int I=1;I<Route.Points.Num();++I) {
                auto Start=V.Project(Route.Points[I-1]),End=V.Project(Route.Points[I]);
                if(!V.Clip(Start,End,9.)) continue;
                const auto Direction=(End-Start).GetSafeNormal();
                const double Length=FVector2D::Distance(End,Start);
                for(;Next<Length;Next+=33.) {
                    const auto P=Start+Direction*Next;
                    if(FVector2D::DistSquared(P,Player)>20*20) Paint.Chevron(P,Direction,Ivory);
                }
                Next-=Length;
            }
        }
    }
    if(Outside>0 && Game.Zone.Radius>0) {
        // Only mark the shortest line to safety, never imply this is a road.
        const auto Direction=(V.Project(Game.Zone.Center)-Player).GetSafeNormal();
        for(double T=24.;T<Outside*K && T<R*2;T+=21.) {
            const auto P=Player+Direction*T;
            if(!V.Contains(P,16.)) break;
            Paint.Chevron(P,Direction,Mint);
        }
    }
    auto Diamond=[&](FVector2D P,double Size,FLinearColor Color) {
        const FVector2D X(Size,0),Y(0,Size);
        Paint.Fill({Paint.Tri(P-Y,P+X,P+Y,Color),Paint.Tri(P-Y,P+Y,P-X,Color)});
    };
    if(Game.Sites.IsValidIndex(Game.SquadSite) && Game.SquadSite!=RouteSite) {
        const auto P=V.Project(FVector2D(Game.Sites[Game.SquadSite].Position));
        if(V.Contains(P,10)) DrawFlag(P,S,Mint);
    }
    if(Rally && Game.SupplySite!=RouteSite && Game.SupplySite!=Game.SquadSite) {
        const auto P=V.Project(FVector2D(Game.Sites[Game.SupplySite].Position));
        if(V.Contains(P,10)){Diamond(P,8,Coal);Diamond(P,6,Gold);Diamond(P,2.5,Coal);}
    }
    // Preserve bearings at bumper range without hiding pickups and rivals
    // beneath the player's icon, including in the 600 m view.
    auto ClearPlayer=[&](FVector2D P) {
        const auto Delta=P-Player;
        return Delta.SizeSquared()<20.*20. ? Player+Delta.GetSafeNormal()*20. : P;
    };
    auto Box=[&](FVector2D P,FVector2D Size,FLinearColor Ink) {
        DrawRect(Ink,P.X*S,P.Y*S,Size.X*S,Size.Y*S);
    };
    // A rack can leave three salvage boxes a few metres apart. At wide
    // zoom, draw a stack instead of superimposing their seams and outlines.
    // Group in screen space after applying the near-player exclusion zone.
    struct FParcelMark {
        FVector2D Anchor;
        bool Fresh,Salvage,Nearby,Stacked;
    };
    TArray<FParcelMark,TInlineAllocator<32>> Parcels;
    for(const auto& Cache:Game.Caches) {
        if(!Cache.Available) continue;
        const FVector2D W(Cache.Position);
        const bool Nearby=FVector2D::DistSquared(Car,W)<=5000.*5000.;
        if(Cache.IsSalvage && !Nearby) continue;
        const auto P=V.Project(W);
        if(!V.Contains(P,11)) continue;
        auto Anchor=ClearPlayer(P);
        if(FVector2D::DistSquared(Anchor,Player)<24.*24.)
            Anchor=Player+(Anchor-Player).GetSafeNormal()*24.;
        if(auto* Group=Parcels.FindByPredicate([&](const FParcelMark& Other){
            return FVector2D::DistSquared(Anchor,Other.Anchor)<16.*16.;
        })) {
            Group->Stacked=true;
            Group->Fresh|=!Cache.IsSalvage;
            Group->Salvage|=Cache.IsSalvage;
            Group->Nearby|=Nearby;
        } else Parcels.Add(FParcelMark{Anchor,!Cache.IsSalvage,Cache.IsSalvage,Nearby,false});
    }
    for(const auto& Mark:Parcels) {
        const double Size=Mark.Nearby?1.:.80;
        const FVector2D Step=Mark.Stacked ? FVector2D(2.3,-2.3)*Size : FVector2D::ZeroVector;
        if(Mark.Stacked)
            CircuitMapGlyph::Parcel(Mark.Anchor+Step,Size,Mark.Fresh?Gold:Ivory,Coal,Box);
        CircuitMapGlyph::Parcel(Mark.Anchor-Step,Size,Mark.Salvage?Ivory:Gold,Coal,Box);
    }
    // Speed offsets the car from the centre. Intersect the ray from the
    // car with the bezel so off-map targets keep their on-map bearings.
    auto EdgeArrow=[&](FVector2D Target,double Padding,double Size,FLinearColor Color) {
        const auto D=(Target-Player).GetSafeNormal();
        if(D.IsNearlyZero()) return;
        const auto Inset=Player-Center;
        const double Along=FVector2D::DotProduct(Inset,D);
        const double Len=-Along+FMath::Sqrt(FMath::Max(0.,Along*Along+FMath::Square(R-Padding)-Inset.SizeSquared()));
        Paint.Arrow(Player+D*Len,D,Size,Color);
    };
    for(int I=0;I<Game.Rigs.Num();++I) {
        const auto& Other=Game.Rigs[I];
        if(I==Game.Watched || !Other.Alive()) continue;
        const auto W=FVector2D(Other.Position());
        const auto P=V.Project(W);
        if(Game.Allied(Game.Watched,I)) {
            if(V.Contains(P,11)) Paint.Arrow(ClearPlayer(P),ClockHand(Other.Car->GetActorRotation().Yaw-DialYaw),7.7,Mint);
            else EdgeArrow(P,10.,6.8,Mint);
        } else if(EnemyContacts.Contains(I)) {
            if(V.Contains(P,10)) {
                const auto Dot=ClearPlayer(P);
                const double Pulse=.5+.5*FMath::Sin(Game.Clock*5.);
                Paint.Disk(Dot,7.+2.8*Pulse,FLinearColor(1.,.045,.018,.36-.15*Pulse),24);
                Paint.Disk(Dot,6.1,Coal,24);
                Paint.Disk(Dot,4.4,Coral,24);
            } else {
                EdgeArrow(P,10.,7.1,Coral);
            }
        }
    }
    if(Goal && Outside<=0) {
        const auto Target=V.Project(FVector2D(Goal->Position));
        if(!V.Contains(Target,16)) EdgeArrow(Target,14.,8.5,RouteInk);
        else if(FVector2D::DistSquared(Target,Player)>20*20) DrawFlag(Target,S,RouteInk);
    }
    if(Outside>0 && Game.Zone.Radius>0) {
        const auto Safe=V.Project(Game.Zone.Center);
        if(!V.Contains(Safe,12)) EdgeArrow(Safe,13.,9.,Mint);
        else if(FVector2D::DistSquared(Safe,Player)>20*20) {
            Paint.Disk(Safe,5.8,Coal,24);
            Paint.Disk(Safe,4.1,Mint,24);
            Paint.Disk(Safe,2.2,Coal,16);
        }
    }
    const auto Nose=ClockHand(FMath::FindDeltaAngleDegrees(DialYaw,Yaw));
    Paint.Disk(Player,14.,FLinearColor(.006,.012,.016,.68),32);
    Paint.Arrow(Player,Nose,11.8,Ivory);

    const TCHAR* Cardinal[]={TEXT("N"),TEXT("E"),TEXT("S"),TEXT("W")};
    for(int Deg=0;Deg<360;Deg+=5) {
        const auto D=ClockHand(Deg-DialYaw);
        if(Deg%90==0) {
            const auto P=Center+D*(R+8.);
            if(!Deg) Paint.Disk(P,8.1,Gold,24);
            DrawLabel(Cardinal[Deg/90],P-FVector2D(0,7.6),14,S,Deg==0 ? Coal : Ivory,TEXT("Bold"),.5);
        } else {
            const double Length=Deg%30==0 ? 6.6 : (Deg%15==0 ? 4.2 : 2.1);
            Paint.Line(Center+D*(R+2),Center+D*(R+2+Length),Deg%15==0?Ivory:Trim,1);
        }
    }
    // The tape shows the exact heading. Move the bezel pointer with the nose
    // as the rotating map eases into a turn so both instruments agree.
    const auto Index=Center+Nose*(Bezel+1);
    const FVector2D Tangent(-Nose.Y,Nose.X);
    Paint.Fill({Paint.Tri(Index+Nose*4-Tangent*4,Index+Nose*4+Tangent*4,Index-Nose*1.3,Gold)});
    const double ScaleWidth=ScaleM*100.*K;
    // Use the two spare corners for scale and input. Nothing covers traffic
    // behind the buggy, particularly when reversing or watching a teammate.
    const auto Bar=Center+FVector2D(-102,122);
    Box(Bar-FVector2D(24,20),{48,24},FLinearColor(.004,.009,.015,.87));
    Paint.Line(Bar-FVector2D(ScaleWidth*.5,0),Bar+FVector2D(ScaleWidth*.5,0),Coal,3.3);
    Paint.Line(Bar-FVector2D(ScaleWidth*.5,0),Bar+FVector2D(ScaleWidth*.5,0),Ivory,1.1);
    for(int Sign:{-1,1}) {
        const auto Tip=Bar+FVector2D(Sign*ScaleWidth*.5,0);
        Paint.Line(Tip-FVector2D(0,4),Tip+FVector2D(0,1),Coal,3.3);
        Paint.Line(Tip-FVector2D(0,3),Tip,Ivory,1.1);
    }
    DrawLabel(DistanceText(ScaleM),Bar-FVector2D(0,19),12.7,S,Ivory,TEXT("Bold"),.5);
    const auto Key=Center+FVector2D(102,114);
    Box(Key-FVector2D(24,12),{48,24},FLinearColor(.004,.009,.015,.87));
    Box(Key-FVector2D(20,8.5),{17,17},Ivory);
    DrawLabel(Driver && Driver->UsingGamepad()?TEXT("Y"):TEXT("Z"),Key-FVector2D(11.5,7.3),13,S,Coal,TEXT("Bold"),.5);
    const auto Lens=Key+FVector2D(9,-1.6);
    Paint.Line(Lens,Lens+FVector2D(9,9),Ivory,2.6);
    Paint.Disk(Lens,6.8,Ivory,24);
    Paint.Disk(Lens,5.1,Coal,24);
    Paint.Line(Lens-FVector2D(3.,0),Lens+FVector2D(3.,0),Ivory,1.3);
    if(Game.WideMinimap) Paint.Line(Lens-FVector2D(0,3.),Lens+FVector2D(0,3.),Ivory,1.3);

    const ACircuitRoyale::FSite* Nearest=nullptr;
    double Distance=MAX_dbl;
    for(const auto& Site:Game.Sites) {
        const double Gap=FVector2D::DistSquared(Car,FVector2D(Site.Position));
        if(Gap<Distance) {Nearest=&Site; Distance=Gap;}
    }
    const bool Arrived=Goal && FVector2D::Distance(Car,FVector2D(Goal->Position))<=2500.;
    const FLinearColor Back(Coal.R,Coal.G,Coal.B,Contrast?.98f:.88f);
    const FLinearColor Soft(Coal.R,Coal.G,Coal.B,Contrast?.95f:.73f);
    const bool Guidance=Goal && Outside<=0 && !Arrived && !Route.Points.IsEmpty();
    const bool RallyTag=(SquadGoal || (Rally && RouteSite==Game.SupplySite)) && Outside<=0;
    if(Guidance || RallyTag) {
        const auto Cue=Center-FVector2D(86,Bezel+12+(Guidance?24:0)+(RallyTag?18:0));
        const float Height=(Guidance?24:0)+(RallyTag?18:0);
        DrawScrim(Cue,{172,Height},S,Soft,Back);
        DrawRect(RouteInk,Cue.X*S,Cue.Y*S,2*S,Height*S);
        if(RallyTag)
            DrawLabel(SquadGoal?TEXT("SQUAD RALLY"):TEXT("SUPPLY RALLY"),Cue+FVector2D(86,2),12,S,SquadGoal?Mint:Gold,TEXT("Bold"),.5);
        if(Guidance)
            DrawLabel(Route.Instruction(Car,Fwd,Velocity.Size()),Cue+FVector2D(86,RallyTag?19:3),15,S,RouteInk,TEXT("Bold"),.5);
    }
    const bool Overtime=Game.Zone.Radius<=0;
    const FString Title=Overtime ? TEXT("Overtime") : Outside>0 ? TEXT("Safe zone") : (Goal ? Goal->Name : (Nearest ? Nearest->Name : Game.VenueName(Game.Venue)));
    const FString Value=Overtime ? FString::Printf(TEXT("-%.0f/s"),Game.Zone.Damage) :
        Outside>0 ? DistanceText(FMath::CeilToDouble(Outside*.01)) : (Goal ? (Arrived ? TEXT("Arrived") : DistanceText(Route.Metres)) : (Nearest ? DistanceText(FMath::Sqrt(Distance)*.01) : FString()));
    const auto Accent=Overtime ? Coral : Outside>0 ? Mint : (Goal ? RouteInk : Gold);
    const auto L=Center+FVector2D(-126,Bezel+6);
    DrawScrim(L,{252,30},S,Back,Soft,true);
    DrawRect(Accent,L.X*S,L.Y*S,2*S,30*S);
    if(Overtime) DrawLabel(TEXT("!"),L+FVector2D(14,5),17,S,Accent,TEXT("Bold"),.5);
    else if(Outside>0) {
        const auto Delta=Game.Zone.Center-Car;
        const double Heading=FMath::RadiansToDegrees(FMath::Atan2(Delta.Y,Delta.X));
        Paint.Arrow(L+FVector2D(14,15),ClockHand(Heading-Yaw),6.8,Accent);
    }
    else if(Goal) DrawFlag(L+FVector2D(12,21),S,Accent);
    else {Diamond(L+FVector2D(14,15),4.6,Accent);Diamond(L+FVector2D(14,15),2.2,Coal);}
    DrawLabel(Title,L+FVector2D(26,6),Title.Len()>15?14:16,S,Ivory,TEXT("Bold"));
    DrawLabel(Value,L+FVector2D(243,6),15,S,Accent,TEXT("Bold"),1);
}
