#include "CircuitRoyale.h"
#include "CircuitOnline.h"
#include "Kismet/GameplayStatics.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"

bool ACircuitRoyale::BuildMountainGrid(TArray<FVector>& Slots,TArray<float>& Heading)
{
    struct FApproach { FVector Spot; FVector2D Toward; double Metres; };
    TArray<FApproach> Options;
    TArray<AActor*> Stops;
    UGameplayStatics::GetAllActorsWithTag(this,TEXT("SurveyedDepot"),Stops);
    TArray<AActor*> Terrain;
    UGameplayStatics::GetAllActorsWithTag(this,TEXT("DistrictGround"),Terrain);
    FCollisionQueryParams Launch(SCENE_QUERY_STAT(RallyGridClearance),false);
    Launch.AddIgnoredActors(Terrain);
    FCircuitRoadPlanner Planner;
    // Any stretch of the surveyed roads can be a starting approach, not only the depots.
    TArray<FVector> Places;
    for(const AActor* Stop:Stops) Places.Add(Stop->GetActorLocation());
    if(!AuthoredStart()) {
        TArray<FCircuitRoadSpot> Roads;
        FCircuitRoadPlanner::SampleRoads(Venue,2600.,Roads);
        for(const auto& Road:Roads) Places.Add(FVector(Road.At,0));
    }
    for(const FVector& Pos:Places) {
        const auto Path=Planner.Route(Venue,FVector2D(Pos),Destination);
        if(Path.Metres<130. || Path.Metres>720. || FVector2D::Distance(FVector2D(Pos),Destination)<12000.) continue;
        for(const auto& Next:Path.Points) {
            const auto Delta=Next-FVector2D(Pos);
            if(Delta.Size()<1500.) continue;
            Options.Add({Pos,Delta.GetSafeNormal(),Path.Metres});
            break;
        }
    }
    // Choose five different inbound lanes at random, keeping them spread out and
    // at a fair distance. Keep the source map's surface and exact depot position,
    // then check the clearance of each pair before accepting it. The last layout
    // drops the randomness and takes the widest spacing available.
    struct FPair { FVector Spots[2]; float Yaws[2]; };
    TArray<FPair> Pairs;
    const auto Everything=Options;
    constexpr int32 Layouts=8;
    for(int32 Layout=0;Layout<Layouts && Pairs.Num()<Entrants/2;++Layout) {
        const float Luck=Layout+1<Layouts && !AuthoredStart() ? 210.f : 0.f;
        Options=Everything;
        Pairs.Reset();
        TArray<FVector> Selected;
        while(Pairs.Num()<Entrants/2) {
            bool Placed=false;
            while(!Options.IsEmpty() && !Placed) {
                int BestIndex=INDEX_NONE;double BestScore=-DBL_MAX;
                for(int I=0;I<Options.Num();++I) {
                    const auto& P=Options[I];
                    double Gap=46000.;
                    for(const auto& Chosen:Selected) Gap=FMath::Min(Gap,FVector::Dist2D(Chosen,P.Spot));
                    if(Gap<12500.) continue;
                    const double Score=(Luck>0.f ? FMath::Min(Gap,26000.) : Gap)*.01-FMath::Abs(P.Metres-375.)*(Luck>0.f?.38:.60)+Rand.FRand()*Luck;
                    if(Score>BestScore){BestScore=Score;BestIndex=I;}
                }
                if(BestIndex==INDEX_NONE) break;
                const FApproach P=Options[BestIndex];
                Options.RemoveAtSwap(BestIndex);
                const FVector2D Side(-P.Toward.Y,P.Toward.X);
                const bool Together=Format==ECircuitFormat::Duos;
                FVector Positions[2];float Yaws[2];
                bool Clear=true;
                for(int Lane=0;Lane<2;++Lane) {
                    const double Sign=Lane?1.:-1.;
                    const FVector2D XY=FVector2D(P.Spot)+P.Toward*(Together?-1200.+Sign*350.:Sign*4300.)+Side*Sign*230.;
                    if(!BareRoad(XY,Positions[Lane])) { Clear=false;break; }
                    Positions[Lane].Z+=125;
                    const FVector Facing(P.Toward*(Together || !Lane ? 1.:-1.),0.);
                    Yaws[Lane]=Facing.Rotation().Yaw;
                    // Check the full body from wheel height through the roof and the
                    // first eight metres of travel. Follow the grade on steep starts.
                    FVector Exit;
                    if(!BareRoad(XY+FVector2D(Facing)*800.,Exit) || FMath::Abs(Exit.Z+125.-Positions[Lane].Z)>210. ||
                       GetWorld()->SweepTestByObjectType(Positions[Lane],Exit+FVector(0,0,125),Facing.Rotation().Quaternion(),
                            FCollisionObjectQueryParams(ECC_WorldStatic),FCollisionShape::MakeBox(FVector(220,125,125)),Launch)){
                        Clear=false;break;
                    }
                }
                for(const auto& Other:Pairs) for(const auto& Theirs:Other.Spots) for(const auto& Ours:Positions)
                    Clear=Clear && FVector::Dist2D(Theirs,Ours)>8000.;
                if(!Clear) continue;
                Pairs.Add({{Positions[0],Positions[1]},{Yaws[0],Yaws[1]}});
                Selected.Add(P.Spot);Placed=true;
            }
            if(!Placed) break;
        }
    }
    if(Pairs.Num()<Entrants/2) return false;
    if(!AuthoredStart()) {
        for(int32 I=Pairs.Num()-1;I>0;--I) Pairs.Swap(I,Rand.RandRange(0,I));
        // Give the local driver an approach they have not used recently.
        // If every approach is familiar, take the one furthest from last time.
        int32 Furthest=0;
        for(int32 I=1;I<Pairs.Num();++I)
            if(RecentStartGap(FVector2D(Pairs[I].Spots[0]),1)>RecentStartGap(FVector2D(Pairs[Furthest].Spots[0]),1)) Furthest=I;
        Pairs.Swap(0,Furthest);
        for(int32 Memory=UCircuitSession::StartMemory;Memory>0;--Memory) {
            const int32 Fresh=Pairs.IndexOfByPredicate([&](const FPair& P){return RecentStartGap(FVector2D(P.Spots[0]),Memory)>22000.;});
            if(Fresh==INDEX_NONE) continue;
            Pairs.Swap(0,Fresh);
            break;
        }
    }
    Slots.SetNum(Entrants);Heading.SetNum(Entrants);
    for(int32 Pair=0;Pair<Pairs.Num();++Pair) for(int32 Lane=0;Lane<2;++Lane) {
        const int32 Slot=Format==ECircuitFormat::FiveVsFive?Pair+Lane*5:2*Pair+Lane;
        Slots[Slot]=Pairs[Pair].Spots[Lane];Heading[Slot]=Pairs[Pair].Yaws[Lane];
    }
    return true;
}

void ACircuitRoyale::StockRally()
{
    FCircuitRoadPlanner Planner;
    TArray<FVector2D> Approaches;
    for(const auto& Site:Sites) {
        const auto Path=Planner.Route(Venue,FVector2D(Site.Position),Destination);
        if(Path.Points.Num()<2) continue;
        const auto Dir=(Path.Points[Path.Points.Num()-2]-Destination).GetSafeNormal();
        if(Dir.IsNearlyZero() || Approaches.ContainsByPredicate([&](FVector2D D){return FVector2D::DotProduct(Dir,D)>.97;})) continue;
        Approaches.Add(Dir);
    }
    auto CacheAt=[this](const FVector2D& XY) {
        for(int Attempt=0;Attempt<=8;++Attempt) {
            const FVector2D Offset=FVector2D(Attempt ? 350. : 0.,0.).GetRotated(45.*Attempt);
            FVector Ground;
            if(!BareRoad(XY+Offset,Ground) || !CacheClear(Ground)) continue;
            PlaceCache(Ground,ECacheGear::Repeater,0,false);
            Caches.Last().AtRally=true;Caches.Last().AtDepot=true;++RallyCrates;
            break;
        }
    };
    CacheAt(Destination);
    for(const auto& Dir:Approaches) {
        CacheAt(Destination+Dir*1500.);
        CacheAt(Destination+Dir*3100.);
    }
}

void ACircuitRoyale::SampleMountainContest(float Dt)
{
    int FirstTeam=INDEX_NONE;bool Contested=false;
    for(auto& R:Rigs) {
        if(!R.Alive() || FVector2D::DistSquared(FVector2D(R.Position()),Destination)>FMath::Square(11000.)) continue;
        R.ReachedRally=true;
        if(FirstTeam==INDEX_NONE) FirstTeam=R.Team;
        else if(R.Team!=FirstTeam) Contested=true;
    }
    if(Contested) RallyContestedSeconds+=Dt;
}

