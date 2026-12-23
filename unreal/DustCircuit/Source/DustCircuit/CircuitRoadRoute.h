#pragma once

#include "CoreMinimal.h"

struct FCircuitRoadRoute
{
    // First point is the point where the buggy joins a road. The last point is the destination.
    TArray<FVector2D,TInlineAllocator<24>> Points;
    double Metres=0;
    FString Instruction(FVector2D Car,FVector2D Facing,double Speed) const;
};

struct FCircuitRoadSpot { FVector2D At, Along; };

class FCircuitRoadPlanner
{
public:
    // Evenly spaced points along every drivable road, with the road's direction.
    static void SampleRoads(int32 Venue,double Spacing,TArray<FCircuitRoadSpot>& Out);
    // Static survey data. Safe to read from the loading screen's thread.
    static TConstArrayView<FVector2D> Nodes(int32 Venue);
    static TConstArrayView<FIntPoint> Edges(int32 Venue);
    FCircuitRoadRoute Route(int32 Venue,FVector2D Car,FVector2D Goal);
    static FVector2D GridExit(int32 Venue,FVector2D Car,FVector2D Facing);
    static FVector2D SafeRoadPoint(int32 Venue,FVector2D Car,FVector2D Center,double Radius);
    bool DrivingAim(int32 Venue,FVector2D Car,FVector2D Goal,float Speed,FVector2D& Out);
    // Half the packed lane, in centimetres. The minimap draws roads at this width.
    static double LaneHalfWidth(int32 Venue) { return Venue==7?1250.:Venue==6?550.:Venue>=4?500.:700.; }
    static float RoadCoverage(int32 Venue, FVector2D Contact);

private:
    int32 CachedVenue=INDEX_NONE;
    FVector2D CachedGoal=FVector2D::ZeroVector;
    TArray<double> Cost;
    TArray<int32> Next;
};
