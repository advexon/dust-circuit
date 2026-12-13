#if WITH_EDITOR
#include "Engine/StaticMesh.h"
#include "HAL/IConsoleManager.h"
#include "MeshDescription.h"
#include "PhysicsEngine/BodySetup.h"

namespace
{
// Pull the actual extremal vertices rather than building a bounding box. In
// particular this preserves the taper on the shoulder of a rounded boulder.
bool RockHull(UStaticMesh& Mesh,FKConvexElem& Hull)
{
    const FMeshDescription* Source=Mesh.GetMeshDescription(0);
    if(!Source || Source->Vertices().Num()<4) return false;
    const auto Points=Source->GetVertexPositions();
    for(int X=-2;X<=2;++X) for(int Y=-2;Y<=2;++Y) for(int Z=-2;Z<=2;++Z)
    {
        if(FMath::Max3(FMath::Abs(X),FMath::Abs(Y),FMath::Abs(Z))!=2) continue;
        const FVector Direction(X,Y,Z);
        double Max=-DBL_MAX;
        FVector Best=FVector::ZeroVector;
        for(const FVertexID Id:Source->Vertices().GetElementIDs())
        {
            const FVector P(Points[Id]);
            const double D=FVector::DotProduct(Direction,P);
            if(D>Max) { Max=D; Best=P; }
        }
        Hull.VertexData.AddUnique(Best);
    }
    Hull.UpdateElemBox();
    return Hull.VertexData.Num()>=4;
}

// The Python editor API cannot edit individual aggregate collision primitives.
// Bake them into the mesh so instanced and hand-placed versions share one shape.
FAutoConsoleCommand FitCircuitScenery(TEXT("Circuit.FitScenery"),
    TEXT("Fit a rock hull or a trunk capsule to the loaded district mesh."),
    FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& Args)
    {
        if(Args.Num()!=1 && Args.Num()!=5) return;
        auto* Mesh=FindObject<UStaticMesh>(nullptr,*Args[0]);
        if(!Mesh || !Mesh->GetPathName().StartsWith(TEXT("/Game/"))) return;
        FKAggregateGeom Shapes;
        if(Args.Num()==1) {
            if(!RockHull(*Mesh,Shapes.ConvexElems.AddDefaulted_GetRef())) return;
        } else {
            auto& Capsule=Shapes.SphylElems.AddDefaulted_GetRef();
            const FVector Base(0,0,-34);
            const FVector Top(FCString::Atof(*Args[3]),FCString::Atof(*Args[4]),FCString::Atof(*Args[2]));
            Capsule.Radius=FCString::Atof(*Args[1]);
            Capsule.Center=(Base+Top)*.5;
            Capsule.Length=(Top-Base).Size();
            Capsule.Rotation=FQuat::FindBetweenNormals(FVector::UpVector,(Top-Base).GetSafeNormal()).Rotator();
        }
        Mesh->Modify();
        Mesh->CreateBodySetup();
        auto* Body=Mesh->GetBodySetup();
        Body->Modify();
        Body->AggGeom=Shapes;
        Body->CollisionTraceFlag=CTF_UseSimpleAsComplex;
        Body->InvalidatePhysicsData();
        Body->CreatePhysicsMeshes();
        Mesh->PostEditChange();
        Mesh->MarkPackageDirty();
        UE_LOG(LogTemp,Display,TEXT("SCENERY_SHAPE %s %d"),*Mesh->GetName(),
            Body->AggGeom.ConvexElems.IsEmpty()?0:Body->AggGeom.ConvexElems[0].VertexData.Num());
    }));
}
#endif
