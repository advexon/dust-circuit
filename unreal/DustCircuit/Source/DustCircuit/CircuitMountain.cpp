#include "CircuitRoyale.h"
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
    for(const AActor* Stop:Stops) {
        const FVector Pos=Stop->GetActorLocation();
        const auto Path=Planner.Route(Venue,FVector2D(Pos),Destination);
        if(Path.Metres<130. || Path.Metres>720. || FVector2D::Distance(FVector2D(Pos),Destination)<12000.) continue;
        for(const auto& Next:Path.Points) {
            const auto Delta=Next-FVector2D(Pos);
            if(Delta.Size()<1500.) continue;
            Options.Add({Pos,Delta.GetSafeNormal(),Path.Metres});
            break;
        }
    }
    // Choose five different inbound lanes. Keep the source map's surface and exact
    // depot position, then check the clearance of each pair before accepting it.
    TArray<FVector> StartPositions; StartPositions.SetNum(Entrants);
    TArray<float> StartHeadings; StartHeadings.SetNum(Entrants);
    TArray<FVector> Selected;
    for(int Pair=0;Pair<Entrants/2;++Pair) {
        bool Placed=false;
        while(!Options.IsEmpty() && !Placed) {
            int BestIndex=INDEX_NONE;double BestScore=-DBL_MAX;
            for(int I=0;I<Options.Num();++I) {
                const auto& P=Options[I];
                double Gap=46000.;
                for(const auto& Chosen:Selected) Gap=FMath::Min(Gap,FVector::Dist2D(Chosen,P.Spot));
                if(Gap<12500.) continue;
                const double Score=Gap*.01-FMath::Abs(P.Metres-375.)*.60;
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
                if(!BareRoad(XY+FVector2D(Facing)*800.,Exit) ||
                   GetWorld()->SweepTestByObjectType(Positions[Lane],Exit+FVector(0,0,125),Facing.Rotation().Quaternion(),
                        FCollisionObjectQueryParams(ECC_WorldStatic),FCollisionShape::MakeBox(FVector(220,125,125)),Launch)){
                    Clear=false;break;
                }
            }
            if(!Clear) continue;
            for(int Lane=0;Lane<2;++Lane) {
                const int Slot=Format==ECircuitFormat::FiveVsFive?Pair+Lane*5:2*Pair+Lane;
                StartPositions[Slot]=Positions[Lane];StartHeadings[Slot]=Yaws[Lane];
            }
            Selected.Add(P.Spot);Placed=true;
        }
        if(!Placed) return false;
    }
    Slots=MoveTemp(StartPositions);Heading=MoveTemp(StartHeadings);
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

