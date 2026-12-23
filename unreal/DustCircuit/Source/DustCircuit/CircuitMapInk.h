#pragma once

#include "CircuitRoadRoute.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "GlobalRenderResources.h"
#include "TextureResource.h"

// Antialiased drawing shared by the minimap, the full map and the match replay.
namespace CircuitMapInk
{
inline FLinearColor Ink(uint8 R,uint8 G,uint8 B,float A=1.f) { return FLinearColor::FromSRGBColor(FColor(R,G,B)).CopyWithNewOpacity(A); }
inline const FLinearColor Coal=Ink(9,17,22);
inline const FLinearColor Ivory=Ink(255,248,233);
inline const FLinearColor Gold=Ink(255,189,86);
inline const FLinearColor Cyan=Ink(64,208,255);
inline const FLinearColor Mint=Ink(119,240,204);
inline const FLinearColor Coral=Ink(255,92,72);

// Land beyond the surveyed chart, and the road surface. Match STYLE in bake_minimap_charts.py.
inline FLinearColor Beyond(int32 Venue)
{
    const FColor C[]={{74,52,41},{70,88,103},{22,50,66},{50,42,46},{58,63,48},{44,60,53},{60,69,46},{47,66,52}};
    return FLinearColor::FromSRGBColor(C[FMath::Clamp(Venue,0,7)]);
}
inline FLinearColor RoadInk(int32 Venue)
{
    const FColor C[]={{196,176,144},{208,217,222},{178,186,180},{178,165,158},{202,190,158},{196,196,176},{196,182,148},{150,156,156}};
    return FLinearColor::FromSRGBColor(C[FMath::Clamp(Venue,0,7)]);
}

inline FVector2D ClockHand(double Degrees)
{
    double Sin,Cos;
    FMath::SinCos(&Sin,&Cos,FMath::DegreesToRadians(Degrees));
    return {Sin,-Cos};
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

struct FInkPoint { FVector2D At; FLinearColor Color; };
using FInkPolygon=TArray<FInkPoint,TInlineAllocator<16>>;

// Collects the whole dial into one triangle list. Every edge carries a one-pixel
// transparent feather, because canvas geometry has no antialiasing of its own.
class FDialInk
{
public:
    FDialInk(UCanvas* InCanvas,double InScale,FVector2D InCenter,double InRadius)
        : Canvas(InCanvas),Scale(InScale),Center(InCenter),Radius(InRadius),Feather(1./InScale) { Mesh.Reserve(2600); }

    // While set, everything is trimmed to the round window, or to this box if it has one.
    bool Masked=false;
    FBox2D Window=FBox2D(ForceInit);

    void Polygon(FInkPolygon Shape)
    {
        if(Masked) Trim(Shape);
        for(int32 I=1;I+1<Shape.Num();++I) {
            FCanvasUVTri T{};
            T.V0_Pos=Shape[0].At*Scale; T.V1_Pos=Shape[I].At*Scale; T.V2_Pos=Shape[I+1].At*Scale;
            T.V0_Color=Shape[0].Color; T.V1_Color=Shape[I].Color; T.V2_Color=Shape[I+1].Color;
            Mesh.Add(T);
        }
    }
    void Quad(FVector2D A,FVector2D B,FVector2D C,FVector2D D,FLinearColor AB,FLinearColor CD)
    {
        Polygon({{A,AB},{B,AB},{C,CD},{D,CD}});
    }
    void Line(FVector2D A,FVector2D B,double Width,FLinearColor Color)
    {
        const auto D=(B-A).GetSafeNormal();
        if(D.IsNearlyZero()) return;
        const FVector2D N(-D.Y,D.X);
        const auto In=N*FMath::Max(0.,Width*.5-Feather*.5),Out=N*(Width*.5+Feather*.5);
        const auto Clear=Color.CopyWithNewOpacity(0.f);
        Quad(A-In,B-In,B+In,A+In,Color,Color);
        Quad(A+In,B+In,B+Out,A+Out,Color,Clear);
        Quad(A-In,B-In,B-Out,A-Out,Color,Clear);
    }
    void Disk(FVector2D P,double R,FLinearColor Color) { Disk(P,R,Color,Color); }
    void Disk(FVector2D P,double R,FLinearColor Middle,FLinearColor Edge)
    {
        // Every ring of one shape needs the same number of sides, or hairline gaps show.
        const int32 Steps=Arc(R);
        const double In=FMath::Max(0.,R-Feather*.5);
        auto Last=ClockHand(0);
        for(int32 I=1;I<=Steps;++I) {
            const auto Next=ClockHand(360.*I/Steps);
            Polygon({{P,Middle},{P+Last*In,Edge},{P+Next*In,Edge}});
            Last=Next;
        }
        Band(P,In,R+Feather*.5,Edge,Edge.CopyWithNewOpacity(0.f),Steps);
    }
    // A ring whose colour runs from its inner to its outer edge, with no feather.
    void Band(FVector2D P,double Inner,double Outer,FLinearColor From,FLinearColor To,int32 Steps=0)
    {
        if(!Steps) Steps=Arc(Outer);
        auto Last=ClockHand(0);
        for(int32 I=1;I<=Steps;++I) {
            const auto Next=ClockHand(360.*I/Steps);
            Quad(P+Last*Inner,P+Next*Inner,P+Next*Outer,P+Last*Outer,From,To);
            Last=Next;
        }
    }
    void Ring(FVector2D P,double R,double Width,FLinearColor Color)
    {
        const auto Clear=Color.CopyWithNewOpacity(0.f);
        const double In=R-FMath::Max(0.,Width*.5-Feather*.5),Out=R+FMath::Max(0.,Width*.5-Feather*.5);
        const int32 Steps=Arc(R);
        Band(P,In-Feather,In,Clear,Color,Steps);
        Band(P,In,Out,Color,Color,Steps);
        Band(P,Out,Out+Feather,Color,Clear,Steps);
    }
    void Path(TConstArrayView<FVector2D> Points,double Width,FLinearColor Color,bool Closed=false)
    {
        for(int32 I=0;I<Points.Num();++I) {
            if(I+1<Points.Num()) Line(Points[I],Points[I+1],Width,Color);
            else if(Closed) Line(Points[I],Points[0],Width,Color);
            if(Width>1.5) Disk(Points[I],Width*.5,Color);
        }
    }
    // Convex shapes only. The stroke hides the fill's hard edge.
    void Badge(TConstArrayView<FVector2D> Points,FLinearColor Fill,FLinearColor Stroke,double Width)
    {
        FInkPolygon Shape;
        for(const auto& P:Points) Shape.Add({P,Fill});
        Polygon(MoveTemp(Shape));
        Path(Points,Width,Stroke,true);
    }
    void Box(FVector2D P,FVector2D Half,FLinearColor Fill,FLinearColor Stroke,double Width)
    {
        Badge({P-Half,P+FVector2D(Half.X,-Half.Y),P+Half,P+FVector2D(-Half.X,Half.Y)},Fill,Stroke,Width);
    }
    // A navigation arrow, lit from one side so it reads as a solid marker.
    void Arrow(FVector2D P,FVector2D D,double Size,FLinearColor Color,double Stroke=2.)
    {
        const FVector2D Side(-D.Y,D.X);
        const auto Tip=P+D*Size,Notch=P-D*.34*Size,Left=P-Side*.70*Size-D*.72*Size,Right=P+Side*.70*Size-D*.72*Size;
        Path({Tip,Right,Notch,Left},Stroke*2,Coal,true);
        const FLinearColor Dark(Color.R*.62f,Color.G*.62f,Color.B*.62f,Color.A);
        Polygon({{Tip,Color},{Notch,Color},{Left,Color}});
        Polygon({{Tip,Dark},{Right,Dark},{Notch,Dark}});
        Path({Tip,Right,Notch,Left},.7,Color,true);
    }
    // Marks something off the map: a solid head that points outwards.
    void Pointer(FVector2D P,FVector2D D,double Size,FLinearColor Color)
    {
        const FVector2D Side(-D.Y,D.X);
        const FVector2D Points[]={P+D*Size*.8,P+Side*Size*.72-D*Size*.5,P-Side*Size*.72-D*Size*.5};
        Path(Points,3.8,Coal,true);
        Badge(Points,Color,Color,.9);
    }
    void Pin(FVector2D P,double Size,FLinearColor Color)
    {
        const auto Head=P-FVector2D(0,Size*1.55);
        for(int32 Pass=0;Pass<2;++Pass) {
            const double Grow=Pass?0.:1.7;
            const auto Fill=Pass?Color:Coal;
            Disk(Head,Size+Grow,Fill);
            const FVector2D Points[]={P+FVector2D(0,Grow*1.25),Head+FVector2D(-Size*.86-Grow*.9,Size*.5),Head+FVector2D(Size*.86+Grow*.9,Size*.5)};
            Badge(Points,Fill,Fill,.6);
        }
        Disk(Head,Size*.42,Coal);
    }
    // The same pin laid against the rim, its tip pointing at a goal off the map.
    void RimPin(FVector2D P,FVector2D D,double Size,FLinearColor Color)
    {
        const FVector2D Side(-D.Y,D.X);
        for(int32 Pass=0;Pass<2;++Pass) {
            const double Grow=Pass?0.:1.7;
            const auto Fill=Pass?Color:Coal;
            const FVector2D Points[]={P+D*(Size*1.75+Grow*1.4),P+Side*(Size*.88+Grow)+D*Size*.42,P-Side*(Size*.88+Grow)+D*Size*.42};
            Badge(Points,Fill,Fill,.6);
            Disk(P,Size+Grow,Fill);
        }
        Disk(P,Size*.42,Coal);
    }
    void Crate(FVector2D P,double Size,FLinearColor Color)
    {
        Box(P,FVector2D(Size,Size*.88),Color,Coal,1.8);
        Line(P+FVector2D(-Size+.6,-Size*.22),P+FVector2D(Size-.6,-Size*.22),1.2,Coal);
        Line(P+FVector2D(0,-Size*.22),P+FVector2D(0,Size*.26),1.8,Coal);
    }
    // Every road at once, dark casing first, so junctions stay clean.
    template<class TProject>
    void Roads(int32 Venue,double Width,double Casing,TProject&& Project)
    {
        const auto Nodes=FCircuitRoadPlanner::Nodes(Venue);
        for(int32 Pass=0;Pass<2;++Pass) for(const auto& Edge:FCircuitRoadPlanner::Edges(Venue)) {
            const FVector2D Points[]={Project(Nodes[Edge.X]),Project(Nodes[Edge.Y])};
            Path(Points,Pass?Width:Width+Casing,Pass?RoadInk(Venue):Coal);
        }
    }
    // The wash between a safe circle and the edges of the window.
    void Storm(FVector2D Safe,double SafeRadius,FLinearColor Wash,FLinearColor Glow)
    {
        const double Far=Window.GetSize().Size()+FVector2D::Distance(Safe,Window.GetCenter())+SafeRadius;
        Band(Safe,SafeRadius,FMath::Max(SafeRadius+1.,Far),Wash,Wash);
        Band(Safe,SafeRadius,SafeRadius+12.,Glow,Glow.CopyWithNewOpacity(0.f));
    }
    void Cross(FVector2D P,double Size,double Width,FLinearColor Color)
    {
        for(int32 Pass=0;Pass<2;++Pass) for(int32 Sign:{-1,1})
            Line(P+FVector2D(-Size,Sign*-Size),P+FVector2D(Size,Sign*Size),Pass?Width:Width+2.4,Pass?Color:Coal);
    }
    void Chart(const FMapView& View,UTexture2D* Texture)
    {
        Flush();
        if(!Texture || !Texture->GetResource()) return;
        FInkPolygon Hull;
        for(int32 I=0;I<96;++I) Hull.Add({View.Center+ClockHand(I*3.75)*(View.Radius+1.5),FLinearColor::White});
        // Trim to the surveyed square so its edge pixels never smear outwards.
        for(int32 Side=0;Side<4;++Side)
            Cut(Hull,[&](FVector2D P) {
                const auto UV=View.UV(P);
                const double V=Side<2?UV.X:UV.Y;
                return (Side%2)?1.-V:V;
            });
        TArray<FCanvasUVTri> Fan;
        for(int32 I=1;I+1<Hull.Num();++I) {
            FCanvasUVTri T{};
            T.V0_Pos=Hull[0].At*Scale; T.V1_Pos=Hull[I].At*Scale; T.V2_Pos=Hull[I+1].At*Scale;
            T.V0_UV=View.UV(Hull[0].At); T.V1_UV=View.UV(Hull[I].At); T.V2_UV=View.UV(Hull[I+1].At);
            T.V0_Color=T.V1_Color=T.V2_Color=FLinearColor::White;
            Fan.Add(T);
        }
        if(Fan.IsEmpty()) return;
        FCanvasTriangleItem Item(Fan,Texture->GetResource());
        Item.BlendMode=SE_BLEND_Translucent;
        Canvas->DrawItem(Item);
    }
    void Flush()
    {
        if(Mesh.IsEmpty()) return;
        FCanvasTriangleItem Item(Mesh,GWhiteTexture);
        Item.BlendMode=SE_BLEND_Translucent;
        Canvas->DrawItem(Item);
        Mesh.Reset();
    }

private:
    UCanvas* Canvas;
    double Scale;
    FVector2D Center;
    double Radius,Feather;
    TArray<FCanvasUVTri> Mesh;

    int32 Arc(double R) const { return FMath::Clamp(FMath::CeilToInt(4.2*FMath::Sqrt(R*Scale)),10,120); }

    template<class TDistance>
    static void Cut(FInkPolygon& Shape,TDistance&& Distance)
    {
        if(Shape.IsEmpty()) return;
        FInkPolygon Kept;
        auto A=Shape.Last();
        double DA=Distance(A.At);
        for(const auto& B:Shape) {
            const double DB=Distance(B.At);
            if((DA>=0)!=(DB>=0)) {
                const double T=DA/(DA-DB);
                Kept.Add({A.At+(B.At-A.At)*T,FMath::Lerp(A.Color,B.Color,float(T))});
            }
            if(DB>=0) Kept.Add(B);
            A=B; DA=DB;
        }
        Shape=MoveTemp(Kept);
    }
    void Trim(FInkPolygon& Shape) const
    {
        if(Window.bIsValid) {
            bool Outside=false;
            for(const auto& P:Shape) Outside|=!Window.IsInside(P.At);
            if(!Outside) return;
            Cut(Shape,[&](FVector2D P){ return P.X-Window.Min.X; });
            Cut(Shape,[&](FVector2D P){ return Window.Max.X-P.X; });
            Cut(Shape,[&](FVector2D P){ return P.Y-Window.Min.Y; });
            Cut(Shape,[&](FVector2D P){ return Window.Max.Y-P.Y; });
            return;
        }
        bool Crosses=false;
        for(const auto& P:Shape) Crosses|=FVector2D::DistSquared(P.At,Center)>Radius*Radius;
        for(int32 I=0;Crosses && I<48;++I) {
            const auto N=ClockHand(I*7.5);
            Cut(Shape,[&](FVector2D P){ return Radius-FVector2D::DotProduct(P-Center,N); });
        }
    }
};
}
