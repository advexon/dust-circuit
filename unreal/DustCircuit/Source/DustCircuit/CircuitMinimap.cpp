#include "CircuitHUD.h"
#include "CircuitRaceView.h"
#include "Engine/Canvas.h"
#include "CanvasItem.h"
#include "GlobalRenderResources.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "WheeledVehiclePawn.h"

namespace
{
// Crop ring segments before submitting them to the HUD so they never cross the map frame.
bool ClipAxis(double Start, double Delta, double Low, double High, double& Enter, double& Leave)
{
    if (FMath::IsNearlyZero(Delta)) return Start >= Low && Start <= High;
    const double A = (Low - Start) / Delta;
    const double B = (High - Start) / Delta;
    Enter = FMath::Max(Enter, FMath::Min(A, B));
    Leave = FMath::Min(Leave, FMath::Max(A, B));
    return Enter <= Leave;
}
}

void ACircuitHUD::RefreshEnemyContacts(const FCircuitRaceView& Game)
{
    const auto* Viewer=Game.Rigs[Game.Watched].Car.Get();
    const double Now=GetWorld()->GetTimeSeconds();
    if(ContactViewer.Get()==Viewer && Now<NextSightCheck) return;
    NextSightCheck=Now+.10;
    ContactViewer=Game.Rigs[Game.Watched].Car.Get();
    EnemyContacts.Reset();
    int32 W=0,H=0;
    PlayerOwner->GetViewportSize(W,H);
    FVector Eye;
    FRotator Rotation;
    PlayerOwner->GetPlayerViewPoint(Eye,Rotation);
    for(int32 I=0;I<Game.Rigs.Num();++I) {
        const auto& Rival=Game.Rigs[I];
        if(!Rival.Alive() || Game.Allied(Game.Watched,I)) continue;
        FCollisionQueryParams Query(SCENE_QUERY_STAT(SpotBuggy),true,Viewer);
        Query.AddIgnoredActor(Rival.Car.Get());
        bool InFrame=false;
        // Sample the roll cage and shoulders so a low barrier can hide the wheels without hiding the buggy.
        for(const FVector Local : {FVector(0,0,85),FVector(60,55,52),FVector(-60,-55,52)}) {
            const FVector Point=Rival.Car->GetActorTransform().TransformPositionNoScale(Local);
            FVector2D Pixel;
            if(!PlayerOwner->ProjectWorldLocationToScreen(Point,Pixel,true) || Pixel.X<0 || Pixel.Y<0 || Pixel.X>=W || Pixel.Y>=H) continue;
            InFrame=true;
            if(!GetWorld()->LineTraceTestByChannel(Eye,Point,ECC_Visibility,Query)) {
                EnemyContacts.Add(I);
                ++SpottedSamples;
                break;
            }
        }
        if(!InFrame) ++OutsideViewSamples;
        else if(!EnemyContacts.Contains(I)) ++CoveredSamples;
    }
}

void ACircuitHUD::DrawDistrictChart(const FCircuitRaceView& Game, float HudScale)
{
    const FCircuitRig& Rig = Game.Rigs[Game.Watched];
    if (!Rig.Car.IsValid()) return;

    const FVector2D Screen(Canvas->SizeX / HudScale, Canvas->SizeY / HudScale);
    const FVector2D Body(484,484);
    const double Header=33,Footer=69;
    const FVector2D PanelSize(Body.X+4,Body.Y+Header+Footer+4);
    const FVector2D Panel=(Screen-PanelSize)*.5;
    const FVector2D Min=Panel+FVector2D(2,Header+2),Max=Min+Body,Center=(Min+Max)*.5;
    const FVector2D Car(Rig.Position());
    const double PixelsPerCm=Body.X/ACircuitRoyale::ChartWidth(Game.Venue);
    auto Project=[&](FVector2D World){return Center+FVector2D(World.Y,-World.X)*PixelsPerCm;};
    auto Inside = [&](FVector2D P, double Pad) {
        return P.X >= Min.X + Pad && P.X <= Max.X - Pad && P.Y >= Min.Y + Pad && P.Y <= Max.Y - Pad;
    };

    const FLinearColor Ink(.022,.035,.041,.96), Edge(.14,.21,.22,1), Paper(.96,.97,.90,1), Muted(.68,.76,.73,1);
    const FLinearColor Mint(.21,.96,.77,1), Amber(1,.73,.25,1), Hostile(1,.25,.18,1), Shadow(.012,.022,.024,.96);
    auto Rect = [&](FVector2D Pos, FVector2D Size, FLinearColor Color) {
        DrawRect(Color, Pos.X*HudScale, Pos.Y*HudScale, Size.X*HudScale, Size.Y*HudScale);
    };
    auto Stroke = [&](FVector2D A, FVector2D B, FLinearColor Color, float Weight) {
        DrawLine(A.X*HudScale, A.Y*HudScale, B.X*HudScale, B.Y*HudScale, Color, Weight*HudScale);
    };
    auto Text = [&](const FString& Value, FVector2D P, float Height, FLinearColor Color, float Anchor = 0.f) {
        DrawLabel(Value,P,Height,HudScale,Color,TEXT("Bold"),Anchor);
    };
    auto Triangle = [&](FVector2D A, FVector2D B, FVector2D C, FLinearColor Color) {
        FCanvasUVTri Tri{};
        Tri.V0_Pos = A*HudScale; Tri.V1_Pos = B*HudScale; Tri.V2_Pos = C*HudScale;
        Tri.V0_Color = Tri.V1_Color = Tri.V2_Color = Color;
        FCanvasTriangleItem Item(Tri,GWhiteTexture);
        Item.BlendMode=SE_BLEND_Translucent;
        Canvas->DrawItem(Item);
    };
    auto Arrow = [&](FVector2D P, FVector2D Direction, FLinearColor Color, double Size) {
        const FVector2D Right(-Direction.Y, Direction.X);
        for (int Pass=0; Pass<2; ++Pass) {
            const double Length = Size * (Pass == 0 ? 1.32 : 1.);
            const auto Fill = Pass == 0 ? Shadow : Color;
            const auto Tip = P + Direction*Length;
            const auto Tail = P - Direction*(.34*Length);
            const auto Rear = P - Direction*(.68*Length);
            Triangle(Tip, Rear+Right*(.58*Length), Tail, Fill);
            Triangle(Tip, Tail, Rear-Right*(.58*Length), Fill);
        }
    };
    auto Supply = [&](FVector2D P, bool Gun) {
        if (Gun) {
            Rect(P-FVector2D(4.5,2),{9,4},Shadow); Rect(P-FVector2D(2,4.5),{4,9},Shadow);
            Rect(P-FVector2D(3.5,1),{7,2},Mint); Rect(P-FVector2D(1,3.5),{2,7},Mint);
        } else {
            const FVector2D Top(0,4.4), Side(3.6,0);
            Triangle(P-Top,P+Side,P+Top,Shadow); Triangle(P-Top,P+Top,P-Side,Shadow);
            Triangle(P-Top*.78,P+Side*.78,P+Top*.78,Amber); Triangle(P-Top*.78,P+Top*.78,P-Side*.78,Amber);
        }
    };
    auto Rival = [&](FVector2D P) {
        for(int Pass=0;Pass<2;++Pass) {
            const double Radius=Pass ? 3.3 : 4.8;
            auto Prev=P+FVector2D(Radius,0);
            for(int I=1;I<=12;++I) {
                const double A=I*2*PI/12;
                const auto Next=P+FVector2D(FMath::Cos(A),FMath::Sin(A))*Radius;
                Triangle(P,Prev,Next,Pass ? Hostile : Shadow);
                Prev=Next;
            }
        }
    };

    // Dim only the immediate surround, preserving the driver's peripheral view.
    const FLinearColor Fade(.001,.005,.008,0),Shade(.001,.005,.008,.56);
    DrawScrim({Panel.X-32,Panel.Y},{32,PanelSize.Y},HudScale,Fade,Shade,true);
    DrawScrim({Panel.X+PanelSize.X,Panel.Y},{32,PanelSize.Y},HudScale,Shade,Fade,true);
    Rect(Panel,PanelSize,Ink);
    Rect(Panel,{PanelSize.X,2},Edge);
    Rect(Panel,{58,2},Amber);
    Rect(Min, Body, FLinearColor(.052,.082,.086,1));
    if(Atlases.IsValidIndex(Game.Venue) && Atlases[Game.Venue])
        DrawTexture(Atlases[Game.Venue],Min.X*HudScale,Min.Y*HudScale,Body.X*HudScale,Body.Y*HudScale,0,0,1,1);
    // Shade the part of the chart that is outside the current safe circle.
    // Clip each vertical span at both map edges, then submit the strips together.
    const FVector2D Safe=Project(Game.Zone.Center);
    const double RadiusPixels=FMath::Max(0.,Game.Zone.Radius*PixelsPerCm);
    if(RadiusPixels<FVector2D::Distance(Safe,Center)+Body.Size()*.5) {
        constexpr int Spans=96;
        TArray<FCanvasUVTri> Mesh;
        Mesh.Reserve(4*Spans);
        const FLinearColor Wash(.33,.051,.04,.28);
        auto Add=[&](FVector2D A,FVector2D B,FVector2D C) {
            auto& Tri=Mesh.AddDefaulted_GetRef();
            Tri.V0_Pos=A*HudScale; Tri.V1_Pos=B*HudScale; Tri.V2_Pos=C*HudScale;
            Tri.V0_UV=Tri.V1_UV=Tri.V2_UV=FVector2D::ZeroVector;
            Tri.V0_Color=Tri.V1_Color=Tri.V2_Color=Wash;
        };
        FVector2D Prev[4];
        for(int I=0;I<=Spans;++I) {
            const double X=Min.X+Body.X*I/Spans;
            const double DeltaY=FMath::Sqrt(FMath::Max(0.,FMath::Square(RadiusPixels)-FMath::Square(X-Safe.X)));
            const FVector2D P[]={{X,Min.Y},{X,FMath::Clamp(Safe.Y-DeltaY,Min.Y,Max.Y)},
                                 {X,FMath::Clamp(Safe.Y+DeltaY,Min.Y,Max.Y)},{X,Max.Y}};
            for(int J : {0,2}) {
                if(I>0 && (Prev[J].Y<Prev[J+1].Y || P[J].Y<P[J+1].Y)) {
                    Add(Prev[J],P[J],P[J+1]);
                    Add(Prev[J],P[J+1],Prev[J+1]);
                }
                Prev[J]=P[J]; Prev[J+1]=P[J+1];
            }
        }
        if(!Mesh.IsEmpty()) {
            FCanvasTriangleItem Overlay(Mesh,GWhiteTexture);
            Overlay.BlendMode=SE_BLEND_Translucent;
            Canvas->DrawItem(Overlay);
        }
    }
    const int32 RouteSite=Game.RouteSite();
    const auto* Goal=Game.Sites.IsValidIndex(RouteSite)?&Game.Sites[RouteSite]:nullptr;
    const FLinearColor RouteColor=RouteSite!=INDEX_NONE && RouteSite==Game.SquadSite?Mint:FLinearColor(.11,.75,1,1);
    if(Goal && FVector2D::Distance(Car,FVector2D(Goal->Position))>2500.) {
        const auto Route=RoadPlanner.Route(Game.Venue,Car,FVector2D(Goal->Position));
        for(int Pass=0;Pass<2;++Pass) {
            FVector2D Previous=Project(Car);
            for(int I=0;I<Route.Points.Num();++I) {
                const auto P=Project(Route.Points[I]),Delta=P-Previous;
                double Enter=0,Leave=1;
                if(ClipAxis(Previous.X,Delta.X,Min.X+2,Max.X-2,Enter,Leave) && ClipAxis(Previous.Y,Delta.Y,Min.Y+2,Max.Y-2,Enter,Leave)) {
                    const auto A=Previous+Delta*Enter,B=Previous+Delta*Leave;
                    const auto C=Pass ? RouteColor : Shadow;
                    const float Width=Pass?2.5f:4.5f;
                    if(I) Stroke(A,B,C,Width);
                    else {
                        const auto D=(B-A).GetSafeNormal();
                        const double Len=FVector2D::Distance(A,B);
                        for(double T=0;T<Len;T+=7.) Stroke(A+D*T,A+D*FMath::Min(T+3.8,Len),C,Width);
                    }
                }
                Previous=P;
            }
        }
    }
    auto Ring = [&](FVector2D World, double WorldRadius, FLinearColor Color, bool Dashed) {
        const FVector2D Origin = Project(World);
        const double Radius = WorldRadius*PixelsPerCm;
        if (Radius < .5 || FMath::Abs(FVector2D::Distance(Origin,Center)-Radius) > Body.Size()*.5+2) return;
        const int32 Segments = 2*FMath::Clamp(FMath::CeilToInt(PI*Radius/(Dashed ? 7. : 14.)),12,512);
        TArray<TPair<FVector2D,FVector2D>, TInlineAllocator<96>> VisibleStrokes;
        FVector2D A = Origin + FVector2D(Radius,0);
        for (int32 I=1; I<=Segments; ++I) {
            const double Angle = 2.*PI*I/Segments;
            const FVector2D B = Origin + FVector2D(FMath::Cos(Angle),FMath::Sin(Angle))*Radius;
            if (!Dashed || (I%2)==1) {
                const FVector2D Delta = B-A;
                double Enter=0., Leave=1.;
                if (ClipAxis(A.X,Delta.X,Min.X+2,Max.X-2,Enter,Leave) &&
                    ClipAxis(A.Y,Delta.Y,Min.Y+2,Max.Y-2,Enter,Leave)) {
                    VisibleStrokes.Emplace(A+Delta*Enter,A+Delta*Leave);
                }
            }
            A=B;
        }
        for (const auto& Segment : VisibleStrokes) Stroke(Segment.Key,Segment.Value,Shadow,3.4);
        for (const auto& Segment : VisibleStrokes) Stroke(Segment.Key,Segment.Value,Color,1.6);
    };
    Ring(Game.Zone.Center,Game.Zone.Radius,Mint,false);
    if ((FVector2D::Distance(Game.Zone.Center,Game.Zone.Forecast) + FMath::Abs(Game.Zone.Radius-Game.Zone.NextRadius))*PixelsPerCm > 2.)
        Ring(Game.Zone.Forecast,Game.Zone.NextRadius,Amber,true);

    for(int32 I=0;I<Game.Sites.Num();++I) {
        const auto& Site=Game.Sites[I];
        const auto Spot=Project(FVector2D(Site.Position));
        DrawLandmark(Spot,Site.Name,I,Game.Waypoint==I,HudScale);
        if(I==Game.SupplySite || I==Game.SquadSite){
            const FVector2D Tag(FMath::Clamp(Spot.X+8,Min.X,Max.X-92),FMath::Clamp(Spot.Y+22,Min.Y,Max.Y-16));
            DrawRect(FLinearColor(.03,.04,.04,.92),Tag.X*HudScale,Tag.Y*HudScale,92*HudScale,16*HudScale);
            Text(I==Game.SquadSite?TEXT("SQUAD RALLY"):TEXT("SUPPLY RALLY"),Tag+FVector2D(4,0),12,I==Game.SquadSite?Mint:Amber);
        }
    }
    for (const auto& Cache : Game.Caches) {
        if (!Cache.Available) continue;
        const FVector2D Location(Cache.Position);
        // Avoid revealing opening loadouts and distant wrecks on the district overview.
        if (FVector2D::DistSquared(Location,Car)>5000.*5000.) continue;
        const auto P=Project(Location);
        if (Inside(P,5)) Supply(P,false);
    }
    for (int32 I=0; I<Game.Rigs.Num(); ++I) {
        const auto& Other=Game.Rigs[I];
        if (I==Game.Watched || !Other.Alive()) continue;
        const FVector2D Location(Other.Position());
        const bool Ally=Game.Allied(Game.Watched,I);
        if (!Ally && !EnemyContacts.Contains(I)) continue;
        const auto P=Project(Location);
        if (Inside(P,6)) { if(Ally){const double A=FMath::DegreesToRadians(Other.Car->GetActorRotation().Yaw);Arrow(P,{FMath::Sin(A),-FMath::Cos(A)},Mint,6);}else Rival(P); }
    }
    const double Yaw=FMath::DegreesToRadians(Rig.Car->GetActorRotation().Yaw);
    const FVector2D Direction(FMath::Sin(Yaw),-FMath::Cos(Yaw));
    Arrow(Project(Car),Direction,Paper,10);
    const FVector2D North=Min+FVector2D(15,5);
    Rect(Min+FVector2D(4,4),{22,39},Ink);
    DrawLabel(TEXT("N"),North,14,HudScale,Paper,TEXT("Bold"),.5,true);
    Arrow(North+FVector2D(0,25),{0,-1},Amber,8);
    Text(FString(Game.VenueName(Game.Venue)).ToUpper(),Panel+FVector2D(9,5),21,Paper);
    const auto* Driver=Cast<ACircuitDriver>(PlayerOwner);
    const bool UsePad=Driver && Driver->UsingGamepad();
    Text(UsePad?TEXT("B   CLOSE"):TEXT("V   CLOSE"),{Max.X-7,Panel.Y+9},14,Mint,1);
    const double BarMetres=ACircuitRoyale::ChartWidth(Game.Venue)/800.;
    const auto Bar=FVector2D(Min.X+8,Max.Y+16);
    const auto BarEnd=Bar+FVector2D(BarMetres*100.*PixelsPerCm,0);
    Stroke(Bar,BarEnd,Muted,1); Stroke(Bar,Bar-FVector2D(0,4),Muted,1); Stroke(BarEnd,BarEnd-FVector2D(0,4),Muted,1);
    Text(FString::Printf(TEXT("%.0f m"),BarMetres),{(Bar.X+BarEnd.X)*.5,Max.Y+1},11,Paper,.5f);
    {
        const double Y=Max.Y+12;
        Arrow({Min.X+96,Y},{0,-1},Paper,6); Text(Game.Watched==Game.LocalId?TEXT("You"):TEXT("Watched"),{Min.X+106,Y-8},14,Paper);
        Arrow({Min.X+185,Y},{0,-1},Mint,6); Text(TEXT("Ally"),{Min.X+194,Y-8},14,Paper);
        Supply({Min.X+278,Y},false); Text(TEXT("Crate"),{Min.X+287,Y-8},14,Paper);
        Rival({Min.X+375,Y}); Text(TEXT("Spotted rival"),{Min.X+384,Y-8},14,Paper);
        const double Y2=Max.Y+34;
        Stroke({Min.X+9,Y2},{Min.X+31,Y2},Mint,2);
        Text(TEXT("Current safe zone"),{Min.X+38,Y2-8},14,Muted);
        Stroke({Min.X+180,Y2},{Min.X+187,Y2},Amber,2); Stroke({Min.X+192,Y2},{Min.X+199,Y2},Amber,2);
        Text(TEXT("Next safe zone"),{Min.X+205,Y2-8},14,Muted);
        Stroke({Min.X+356,Y2},{Min.X+378,Y2},RouteColor,2.5);
        Text(TEXT("Route"),{Min.X+385,Y2-8},14,Muted);
        FString Actions=UsePad?TEXT("A   Mark landmark       X   Clear"):TEXT("Click or P   Mark landmark       X   Clear");
        if(Game.TeamSize()>1 && Game.Rigs[Game.LocalId].Alive())
            Actions+=UsePad?TEXT("       D-pad down   Rally squad"):TEXT("       G   Rally squad");
        Text(Actions,{Min.X+9,Max.Y+48},14,Paper);
    }
}
