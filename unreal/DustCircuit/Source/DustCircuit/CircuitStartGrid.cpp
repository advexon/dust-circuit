#include "CircuitRoyale.h"
#include "CircuitOnline.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonSerializer.h"

namespace
{
constexpr const TCHAR* StartSection=TEXT("DustCircuit.Starts");
FString StartKey(int32 Venue) { return FString::Printf(TEXT("District%d"),Venue+1); }
}

const TArray<FVector2D>& UCircuitSession::RecentStarts(int32 Venue)
{
    if(const auto* Known=Starts.Find(Venue)) return *Known;
    auto& Loaded=Starts.Add(Venue);
    FString Saved;
    GConfig->GetString(StartSection,*StartKey(Venue),Saved,GGameUserSettingsIni);
    TArray<FString> Points;
    Saved.ParseIntoArray(Points,TEXT("/"));
    for(const auto& Point:Points) {
        FString X,Y;
        if(Point.Split(TEXT(" "),&X,&Y) && X.IsNumeric() && Y.IsNumeric() && Loaded.Num()<StartMemory)
            Loaded.Add(FVector2D(FCString::Atod(*X),FCString::Atod(*Y))*100.);
    }
    return Loaded;
}

void UCircuitSession::RememberStart(int32 Venue,FVector2D Spot,bool Save)
{
    RecentStarts(Venue);
    auto& Known=Starts[Venue];
    Known.Insert(Spot,0);
    Known.SetNum(FMath::Min(Known.Num(),StartMemory));
    if(!Save) return;
    TArray<FString> Points;
    for(const auto& P:Known) Points.Add(FString::Printf(TEXT("%d %d"),FMath::RoundToInt(P.X*.01),FMath::RoundToInt(P.Y*.01)));
    GConfig->SetString(StartSection,*StartKey(Venue),*FString::Join(Points,TEXT("/")),GGameUserSettingsIni);
    GConfig->Flush(false,GGameUserSettingsIni);
}

// Vehicle trials measure one known surface, so they keep the authored start.
bool ACircuitRoyale::AuthoredStart() const
{
    return CheckArmory || CheckHandling || CheckBoost || CheckLoot || CheckDriveAudio || CheckCrashes || CheckScenery;
}

double ACircuitRoyale::RecentStartGap(FVector2D Spot,int32 Memory) const
{
    double Gap=DBL_MAX;
    if(auto* Session=GetGameInstance<UCircuitSession>()) {
        const auto& Recent=Session->RecentStarts(Venue);
        for(int32 I=0;I<FMath::Min(Memory,Recent.Num());++I) Gap=FMath::Min(Gap,FVector2D::Distance(Spot,Recent[I]));
    }
    return Gap;
}

void ACircuitRoyale::ChooseDestination()
{
    SupplySite=INDEX_NONE;
    if(Mountain()) {
        // The interior named junctions connect multiple incoming roads on both mountains.
        TArray<int32> Junctions;
        for(int I=0;I<Sites.Num();++I)
            if(FVector2D(Sites[I].Position).Size()<75000.) Junctions.Add(I);
        if(!Junctions.IsEmpty()) SupplySite=Junctions[Rand.RandRange(0,Junctions.Num()-1)];
    }
    if(SupplySite!=INDEX_NONE) {Destination=FVector2D(Sites[SupplySite].Position);return;}
    // The final circle can close anywhere drivable in the middle of the field,
    // not only around the seven named landmarks.
    TArray<FCircuitRoadSpot> Roads;
    if(Venue>=6) FCircuitRoadPlanner::SampleRoads(Venue,900.,Roads);
    for(int32 Attempt=0;Attempt<40;++Attempt) {
        FVector2D XY;
        if(!Roads.IsEmpty()) XY=Roads[Rand.RandRange(0,Roads.Num()-1)].At;
        else {
            const double Angle=Rand.FRandRange(0.f,2.f*PI);
            XY=FVector2D(FMath::Cos(Angle),FMath::Sin(Angle))*(33000.*FMath::Sqrt(Rand.FRand()));
        }
        if(XY.Size()>OpeningRadius()*.72) continue;
        FVector Ground;
        bool Open=true;
        for(int32 I=0;I<5 && Open;++I)
            Open=BareRoad(XY+(I?FVector2D(450,0).GetRotated(I*90.):FVector2D::ZeroVector),Ground);
        if(!Open) continue;
        Destination=XY;
        return;
    }
    Destination=FVector2D(Sites[Rand.RandRange(0,Sites.Num()-1)].Position)*(Venue>=6?1.:.44);
}

bool ACircuitRoyale::ClearLaunch(FVector2D XY,FVector2D Toward,FVector& Spot) const
{
    FVector Edge;
    if(!BareRoad(XY,Spot)) return false;
    for(int32 I=0;I<4;++I)
        if(!BareRoad(XY+FVector2D(300,0).GetRotated(I*90.),Edge) || FMath::Abs(Edge.Z-Spot.Z)>130.) return false;
    // Clear ground samples can still straddle a gap between containers. Check
    // the full chassis and first 14 m of travel against physics collision.
    FVector Exit;
    if(!BareRoad(XY+Toward*1400.,Exit) || FMath::Abs(Exit.Z-Spot.Z)>350.) return false;
    TArray<AActor*> Ground;
    UGameplayStatics::GetAllActorsWithTag(this,TEXT("DistrictGround"),Ground);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(CircuitLaunch),false);
    Query.AddIgnoredActors(Ground);
    const FVector Lift(0,0,118);
    return !GetWorld()->SweepTestByObjectType(Spot+Lift,Exit+Lift,FVector(Toward,0).Rotation().Quaternion(),
        FCollisionObjectQueryParams(ECC_WorldStatic),FCollisionShape::MakeBox(FVector(255,195,118)),Query);
}

// Deal every driver a new place on the outer field. The teams stay evenly
// spread around the district, but where that ring begins, which way it runs and
// where each car stands inside its sector all change from match to match.
bool ACircuitRoyale::BuildOpenGrid(TArray<FVector>& Slots,TArray<float>& Heading)
{
    const bool Track=Venue>=6;
    const int32 Size=TeamSize();
    const int32 Sectors=Track ? Entrants : Entrants/Size;
    const float Sector=2.f*PI/Sectors;
    const double Inner=Track ? 0. : 42000., Outer=OpeningRadius()*(Track ? .93 : .897);
    TArray<FCircuitRoadSpot> Roads;
    FCircuitRoadPlanner::SampleRoads(Venue,Track?350.:900.,Roads);
    Roads.RemoveAll([&](const FCircuitRoadSpot& P){return P.At.Size()<Inner || P.At.Size()>Outer;});
    if(Track && Roads.IsEmpty()) return false;

    for(int32 Layout=0;Layout<14;++Layout) {
        // Keep the local driver away from the last few places they started here.
        float Phase=Rand.FRandRange(-PI,PI);
        for(int32 Draw=0;Draw<24;++Draw) {
            const FVector2D Guess=FVector2D(FMath::Cos(Phase),FMath::Sin(Phase))*(OpeningRadius()*.68);
            if(RecentStartGap(Guess,Draw<16 ? UCircuitSession::StartMemory : 1)>OpeningRadius()*.42) break;
            Phase=Rand.FRandRange(-PI,PI);
        }
        // Circuits fold back on themselves, so space their grid along the lap itself.
        int32 Pole=Track ? Rand.RandRange(0,Roads.Num()-1) : 0;
        for(int32 Draw=0;Track && Draw<24;++Draw) {
            if(RecentStartGap(Roads[Pole].At,Draw<16 ? UCircuitSession::StartMemory : 1)>OpeningRadius()*.42) break;
            Pole=Rand.RandRange(0,Roads.Num()-1);
        }
        const double Spin=Rand.FRand()<.5f ? -1. : 1.;
        TArray<FVector> Spots;
        TArray<float> Yaws;
        bool Filled=true;
        for(int32 I=0;I<Entrants && Filled;++I) {
            const int32 Member=Track ? 0 : I%Size;
            const float Middle=Phase+Sector*(Track ? I : I/Size);
            bool Found=false;
            for(int32 Try=0;Try<220 && !Found;++Try) {
                FVector2D XY,Toward;
                if(Member) {
                    const FVector2D Leader(Spots[I-Member]);
                    const float Arc=2*PI*(Member-1)/FMath::Max(1,Size-1)+Middle+Rand.FRandRange(-.65f,.65f);
                    XY=Leader+FVector2D(FMath::Cos(Arc),FMath::Sin(Arc))*Rand.FRandRange(3200,7600+FMath::Min(Try,150)*130);
                    Toward=FVector2D(1,0).GetRotated(Yaws[I-Member]);
                } else {
                    const float Angle=Middle+Rand.FRandRange(-.32f,.32f)*FMath::Min(Sector,1.3f);
                    // Mix road starts with starts out on the open ground.
                    if(Track) {
                        const float Loose=Rand.FRandRange(-1.f,1.f)*(Try>120 ? .05f : .032f);
                        const int32 Lap=Roads.Num();
                        const auto& Road=Roads[((Pole+FMath::RoundToInt((float(I)/Entrants+Loose)*Lap))%Lap+Lap)%Lap];
                        Toward=Road.Along*Spin;
                        XY=Road.At+FVector2D(-Toward.Y,Toward.X)*Rand.FRandRange(-120.f,120.f);
                    } else if(!Roads.IsEmpty() && Rand.FRand()<.62f) {
                        const auto& Road=Roads[Rand.RandRange(0,Roads.Num()-1)];
                        const double Off=FMath::Abs(FMath::FindDeltaAngleRadians(FMath::Atan2(Road.At.Y,Road.At.X),double(Middle)));
                        if(Off>Sector*.32) continue;
                        const FVector2D Out=Road.At.GetSafeNormal();
                        const double Turn=FVector2D::CrossProduct(Out,Road.Along);
                        // Follow the ring in one direction. Radial roads lead inward.
                        const double Sign=FMath::Abs(Turn)>.4 ? FMath::Sign(Turn)*Spin : -FMath::Sign(FVector2D::DotProduct(Out,Road.Along));
                        Toward=Road.Along*(Sign==0. ? 1. : Sign);
                        XY=Road.At+FVector2D(-Toward.Y,Toward.X)*Rand.FRandRange(-260.f,260.f);
                    } else {
                        const double R=FMath::Sqrt(Rand.FRandRange(FMath::Square(Inner),FMath::Square(Outer)));
                        XY=FVector2D(FMath::Cos(Angle),FMath::Sin(Angle))*R;
                        Toward=(-XY).GetSafeNormal().GetRotated(Rand.FRandRange(-28.f,28.f));
                    }
                }
                const double Rivals=Track ? (Try<140 ? 6000. : 4200.) : Try<90 ? 17000. : 9000.;
                bool Free=true;
                for(int32 K=0;K<Spots.Num() && Free;++K) {
                    const bool Friend=!Track && K/Size==I/Size;
                    Free=FVector2D::Distance(FVector2D(Spots[K]),XY)>(Friend ? 2200. : Member ? 9000. : Rivals);
                }
                FVector Ground;
                if(!Free || !ClearLaunch(XY,Toward,Ground)) continue;
                Spots.Add(Ground+FVector(0,0,125));
                Yaws.Add(FMath::RadiansToDegrees(FMath::Atan2(Toward.Y,Toward.X)));
                Found=true;
            }
            Filled=Found;
        }
        if(!Filled) continue;
        // The place inside the sector varies too, so check the spot actually dealt.
        if(Layout<10 && RecentStartGap(FVector2D(Spots[0]),1)<OpeningRadius()*.34) continue;
        Slots=MoveTemp(Spots);
        Heading=MoveTemp(Yaws);
        return true;
    }
    return false;
}

FString ACircuitRoyale::NearestLandmark(int32 Venue,FVector2D Spot)
{
    double Best=DBL_MAX;
    FString Name;
    for(const auto& Site:PreviewSites(Venue)) {
        const double Gap=FVector2D::Distance(FVector2D(Site.Position),Spot);
        if(Gap<Best) {Best=Gap;Name=Site.Name;}
    }
    return Name;
}

// Deals many grids in the loaded district without spawning cars, for the start test.
void ACircuitRoyale::WriteStartCheck()
{
    int32 Matches=60;
    FParse::Value(FCommandLine::Get(),TEXT("CircuitStartCheck="),Matches);
    auto* Session=GetGameInstance<UCircuitSession>();
    TArray<TSharedPtr<FJsonValue>> Rows;
    for(int32 Mode=0;Mode<3;++Mode) for(int32 I=0;I<Matches;++I) {
        Format=ECircuitFormat(Mode);
        Rand.Initialize(Seed+Mode*7919+I*104729);
        ChooseDestination();
        TArray<FVector> Slots;
        TArray<float> Heading;
        const double Began=FPlatformTime::Seconds();
        const bool Made=Mountain() ? BuildMountainGrid(Slots,Heading) : BuildOpenGrid(Slots,Heading);
        auto Row=MakeShared<FJsonObject>();
        Row->SetNumberField(TEXT("format"),Mode);
        Row->SetBoolField(TEXT("made"),Made);
        Row->SetNumberField(TEXT("ms"),(FPlatformTime::Seconds()-Began)*1000.);
        Row->SetNumberField(TEXT("finalX"),Destination.X*.01);
        Row->SetNumberField(TEXT("finalY"),Destination.Y*.01);
        TArray<TSharedPtr<FJsonValue>> Points;
        for(int32 K=0;K<Slots.Num();++K)
            for(double V:{Slots[K].X*.01,Slots[K].Y*.01,double(Heading[K])}) Points.Add(MakeShared<FJsonValueNumber>(V));
        Row->SetArrayField(TEXT("slots"),Points);
        Rows.Add(MakeShared<FJsonValueObject>(Row));
        if(Made) Session->RememberStart(Venue,FVector2D(Slots[0]),false);
    }
    auto Report=MakeShared<FJsonObject>();
    Report->SetNumberField(TEXT("radiusM"),OpeningRadius()*.01);
    Report->SetArrayField(TEXT("matches"),Rows);
    FString Json;
    FJsonSerializer::Serialize(Report,TJsonWriterFactory<>::Create(&Json));
    const FString Folder=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Playtests"),RunName);
    IFileManager::Get().MakeDirectory(*Folder,true);
    FFileHelper::SaveStringToFile(Json,*FPaths::Combine(Folder,TEXT("starts.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    FPlatformMisc::RequestExit(false);
}
