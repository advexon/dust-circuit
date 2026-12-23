#include "CircuitRoadRoute.h"
#include "CircuitRoyale.h"

namespace
{
struct FRoadNetwork
{
    TArray<FVector2D> Nodes;
    TArray<FIntPoint> Edges;
};
#include "DistrictRoads.inl"
}

TConstArrayView<FVector2D> FCircuitRoadPlanner::Nodes(int32 Venue)
{
    return Venue>=0 && Venue<UE_ARRAY_COUNT(Networks) ? TConstArrayView<FVector2D>(Networks[Venue].Nodes) : TConstArrayView<FVector2D>();
}

TConstArrayView<FIntPoint> FCircuitRoadPlanner::Edges(int32 Venue)
{
    return Venue>=0 && Venue<UE_ARRAY_COUNT(Networks) ? TConstArrayView<FIntPoint>(Networks[Venue].Edges) : TConstArrayView<FIntPoint>();
}

void FCircuitRoadPlanner::SampleRoads(int32 Venue,double Spacing,TArray<FCircuitRoadSpot>& Out)
{
    Out.Reset();
    double Carry=Spacing*.5;
    for(const auto& Edge:Edges(Venue)) {
        const FVector2D A=Nodes(Venue)[Edge.X], Delta=Nodes(Venue)[Edge.Y]-A;
        const double Length=Delta.Size();
        for(;Carry<Length;Carry+=Spacing) Out.Add({A+Delta*(Carry/Length),Delta/Length});
        Carry-=Length;
    }
}

float FCircuitRoadPlanner::RoadCoverage(int32 Venue, FVector2D Contact)
{
    if (Venue<0 || Venue>=UE_ARRAY_COUNT(Networks)) return 0.f;
    // The district terrain uses a 7 m packed lane, a 15 m shoulder and 56 m landmark yards.
    if(Venue<4) for (const auto& Site : ACircuitRoyale::PreviewSites(Venue))
        if (FVector2D::DistSquared(Contact,FVector2D(Site.Position)) < FMath::Square(5600.)) return 185.f/255.f;
    const auto& Graph=Networks[Venue];
    const double Lane=LaneHalfWidth(Venue);
    const double Shoulder=Lane+(Venue<4?800.:430.);
    double Best=FMath::Square(Shoulder);
    for (const auto& Edge : Graph.Edges)
    {
        const FVector2D A=Graph.Nodes[Edge.X], AB=Graph.Nodes[Edge.Y]-A;
        const double Along=FMath::Clamp(FVector2D::DotProduct(Contact-A,AB)/AB.SizeSquared(),0.,1.);
        Best=FMath::Min(Best,FVector2D::DistSquared(Contact,A+Along*AB));
    }
    return FMath::Clamp((Shoulder-FMath::Sqrt(Best))/(Shoulder-Lane),0.,1.);
}

FCircuitRoadRoute FCircuitRoadPlanner::Route(int32 Venue,FVector2D Car,FVector2D Goal)
{
    FCircuitRoadRoute Result;
    if(Venue<0 || Venue>=UE_ARRAY_COUNT(Networks)) return Result;
    const auto& Graph=Networks[Venue];
    if(Venue!=CachedVenue || Goal!=CachedGoal) {
        CachedVenue=Venue;
        CachedGoal=Goal;
        Next.Init(INDEX_NONE,Graph.Nodes.Num());
        Cost.Init(TNumericLimits<double>::Max(),Graph.Nodes.Num());
        const int32 End=Graph.Nodes.IndexOfByPredicate([&](FVector2D P){ return P.Equals(Goal,2.); });
        if(End!=INDEX_NONE) {
            // Relax toward the destination once per pin. Every edge is drivable in either direction.
            Cost[End]=0.;
            for(int32 Pass=1;Pass<Graph.Nodes.Num();++Pass) {
                bool Changed=false;
                for(const auto& Edge:Graph.Edges) {
                    const double Length=FVector2D::Distance(Graph.Nodes[Edge.X],Graph.Nodes[Edge.Y]);
                    int32 From=Edge.X, To=Edge.Y;
                    if(Cost[From]<Cost[To]) Swap(From,To);
                    const double Via=Cost[To]+Length;
                    if(Via < Cost[From]-.01) { Next[From]=To; Cost[From]=Via; Changed=true; }
                }
                if(!Changed) break;
            }
        }
    }

    FVector2D Entry=Goal;
    int32 Toward=INDEX_NONE;
    double BestGap=TNumericLimits<double>::Max(),BestLength=TNumericLimits<double>::Max();
    for(const auto& Edge:Graph.Edges) {
        const auto A=Graph.Nodes[Edge.X], B=Graph.Nodes[Edge.Y], AB=B-A;
        const auto Foot=A+AB*FMath::Clamp(FVector2D::DotProduct(Car-A,AB)/AB.SizeSquared(),0.,1.);
        const double Gap=FVector2D::Distance(Car,Foot);
        const double ViaA=Cost[Edge.X]+FVector2D::Distance(Foot,A);
        const double ViaB=Cost[Edge.Y]+FVector2D::Distance(Foot,B);
        const double Remaining=Gap+FMath::Min(ViaA,ViaB);
        // At junctions multiple segments can be equally close. Choose the shortest continuation.
        if(Gap>BestGap+1. || (FMath::Abs(Gap-BestGap)<=1. && Remaining>=BestLength)) continue;
        BestGap=Gap; BestLength=Remaining; Entry=Foot;
        Toward=ViaA<ViaB ? Edge.X : Edge.Y;
    }
    const double Direct=FVector2D::Distance(Car,Goal);
    if(Direct<=2500. || Direct<=BestGap || Toward==INDEX_NONE || Cost[Toward]==TNumericLimits<double>::Max()) {
        Result.Points.Add(Goal);
        Result.Metres=Direct*.01;
        return Result;
    }
    Result.Points.Add(Entry);
    for(int32 Node=Toward;Node!=INDEX_NONE;Node=Next[Node])
        if(!Result.Points.Last().Equals(Graph.Nodes[Node],1.)) Result.Points.Add(Graph.Nodes[Node]);
    Result.Metres=BestLength*.01;
    return Result;
}

FString FCircuitRoadRoute::Instruction(FVector2D Car,FVector2D Facing,double Speed) const
{
    if(Points.IsEmpty()) return {};
    auto WithDistance=[](const TCHAR* Action,double Cm) {
        const int32 M=5*FMath::Max(1,FMath::RoundToInt(Cm/500.));
        return FString::Printf(TEXT("%s  %d m"),Action,M);
    };
    if(Points.Num()==1) return TEXT("Approach destination");
    const double EntryGap=FVector2D::Distance(Car,Points[0]);
    if(EntryGap>1800.) return WithDistance(TEXT("Join road"),EntryGap);
    FVector2D Last=Points[0],Inbound=Facing.GetSafeNormal();
    double Travel=EntryGap;
    bool First=true;
    // Ignore tiny segments at a junction so a noisy tangent cannot reverse the instruction.
    for(int32 I=1;I<Points.Num();++I) {
        const FVector2D Segment=Points[I]-Last;
        const double Length=Segment.Size();
        if(Length<250.) continue;
        const FVector2D Heading=Segment/Length;
        const double Dot=FVector2D::DotProduct(Inbound,Heading);
        if(First && Dot<-.72) return TEXT("Turn around");
        if(!First && Dot<.84) {
            const bool Right=FVector2D::CrossProduct(Inbound,Heading)>0;
            return WithDistance(Right?TEXT("Turn right"):TEXT("Turn left"),Travel);
        }
        First=false;
        Inbound=Heading; Last=Points[I]; Travel+=Length;
        if(Travel>FMath::Clamp(Speed*6.,9000.,22000.)) break;
    }
    return TEXT("Follow road");
}

FVector2D FCircuitRoadPlanner::GridExit(int32 Venue,FVector2D Car,FVector2D Facing)
{
    if(Venue<0 || Venue>=UE_ARRAY_COUNT(Networks)) return Car;
    const auto& Graph=Networks[Venue];
    double Best=DBL_MAX;
    FVector2D Exit=Car;
    for(const auto& E:Graph.Edges) {
        const auto A=Graph.Nodes[E.X], B=Graph.Nodes[E.Y], AB=B-A;
        const auto P=A+AB*FMath::Clamp(FVector2D::DotProduct(Car-A,AB)/AB.SizeSquared(),0.,1.);
        const double Gap=FVector2D::DistSquared(Car,P);
        if(Gap>=Best) continue;
        Best=Gap;
        Exit=FVector2D::DotProduct(AB,Facing)>=0?B:A;
    }
    return Exit;
}

FVector2D FCircuitRoadPlanner::SafeRoadPoint(int32 Venue,FVector2D Car,FVector2D Center,double Radius)
{
    if(Venue<0 || Venue>=UE_ARRAY_COUNT(Networks)) return Center;
    const auto& Graph=Networks[Venue];
    FVector2D Best=Center;
    double Score=DBL_MAX;
    const double Inner=FMath::Max(0.,Radius-1000.)*.82;
    for(const auto& Edge:Graph.Edges) {
        const auto A=Graph.Nodes[Edge.X], AB=Graph.Nodes[Edge.Y]-A;
        const double Len=AB.Size(),Along=FVector2D::DotProduct(Center-A,AB)/Len;
        const auto Axis=AB/Len;
        const double Offset=FVector2D::DistSquared(Center,A+Along*Axis);
        const double Spread=FMath::Sqrt(FMath::Max(0.,Inner*Inner-Offset));
        const double Lo=FMath::Clamp(Along-Spread,0.,Len),Hi=FMath::Clamp(Along+Spread,0.,Len);
        const auto Candidate=A+Axis*FMath::Clamp(FVector2D::DotProduct(Car-A,Axis),Lo,Hi);
        const double Cost=8.*FMath::Max(0.,FVector2D::Distance(Center,Candidate)-Inner)+FVector2D::Distance(Car,Candidate);
        if(Cost<Score){Best=Candidate;Score=Cost;}
    }
    return Best;
}

bool FCircuitRoadPlanner::DrivingAim(int32 Venue,FVector2D Car,FVector2D Goal,float Speed,FVector2D& Out)
{
    if(Venue<0 || Venue>=UE_ARRAY_COUNT(Networks)) return false;
    const auto& Graph=Networks[Venue];
    const double Direct=FVector2D::Distance(Car,Goal);
    if(Direct<(Venue>=6?1700.:4000.)) return false;
    // A moving opponent or a crate can be between graph nodes. Follow its nearest
    // road segment, then leave the racing line for the final approach.
    double Best=DBL_MAX, CarGap=DBL_MAX;
    const FIntPoint* DestinationEdge=nullptr;
    const FIntPoint* CurrentEdge=nullptr;
    FVector2D Foot=Goal;
    for(const auto& Edge:Graph.Edges) {
        const auto A=Graph.Nodes[Edge.X],B=Graph.Nodes[Edge.Y],AB=B-A;
        const auto P=A+AB*FMath::Clamp(FVector2D::DotProduct(Goal-A,AB)/AB.SizeSquared(),0.,1.);
        const auto CarFoot=A+AB*FMath::Clamp(FVector2D::DotProduct(Car-A,AB)/AB.SizeSquared(),0.,1.);
        const double FromRoad=FVector2D::DistSquared(Car,CarFoot);
        if(FromRoad<CarGap){CarGap=FromRoad;CurrentEdge=&Edge;}
        const double Gap=FVector2D::DistSquared(P,Goal);
        if(Gap>=Best) continue;
        Best=Gap; Foot=P; DestinationEdge=&Edge;
    }
    if(!DestinationEdge || FVector2D::Distance(Car,Foot)<1700.) return false;
    if(CurrentEdge==DestinationEdge){Out=Foot;return true;}
    // The endpoint nearest in a straight line may be a whole switchback away.
    // Compare complete road distances including the last stretch to the target.
    const FVector2D A=Graph.Nodes[DestinationEdge->X], B=Graph.Nodes[DestinationEdge->Y];
    const bool AtA=Foot.Equals(A,2.), AtB=Foot.Equals(B,2.);
    auto Path=Route(Venue,Car,AtB?B:A);
    if(!AtA && !AtB) {
        auto Other=Route(Venue,Car,B);
        if(Other.Metres*100.+FVector2D::Distance(B,Foot)<Path.Metres*100.+FVector2D::Distance(A,Foot))
            Path=MoveTemp(Other);
        Path.Points.Add(Foot);
    }
    const double Ahead=FMath::Clamp(650.+Speed*.48,720.,1750.);
    FVector2D Start=Car;
    double Remaining=Ahead;
    for(const auto& P:Path.Points) {
        const double Gap=FVector2D::Distance(Start,P);
        if(Gap>=Remaining){Out=Start+(P-Start)*(Remaining/Gap);return true;}
        Remaining-=Gap;Start=P;
    }
    Out=Foot;
    return true;
}
