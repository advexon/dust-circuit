#pragma once

#include "CoreMinimal.h"

struct FCircuitRoadRoute
{
    // First point is the point where the buggy joins a road. The last point is the destination.
    TArray<FVector2D,TInlineAllocator<24>> Points;
    double Metres=0;
    FString Instruction(FVector2D Car,FVector2D Facing,double Speed) const;
};

class FCircuitRoadPlanner
{
public:
    FCircuitRoadRoute Route(int32 Venue,FVector2D Car,FVector2D Goal);
    static FVector2D GridExit(int32 Venue,FVector2D Car,FVector2D Facing);
    static FVector2D SafeRoadPoint(int32 Venue,FVector2D Car,FVector2D Center,double Radius);
    bool DrivingAim(int32 Venue,FVector2D Car,FVector2D Goal,float Speed,FVector2D& Out);
    static float RoadCoverage(int32 Venue, FVector2D Contact);

private:
    int32 CachedVenue=INDEX_NONE;
    FVector2D CachedGoal=FVector2D::ZeroVector;
    TArray<double> Cost;
    TArray<int32> Next;
};
