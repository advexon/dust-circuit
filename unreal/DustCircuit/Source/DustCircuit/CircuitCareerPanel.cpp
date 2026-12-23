#include "CircuitHUD.h"
#include "CircuitInterface.h"
#include "CircuitOnline.h"
#include "Engine/Canvas.h"

void ACircuitHUD::DrawCareerBadge(FVector2D P,float Width,float S)
{
    using namespace CircuitInterface;
    const auto* Session=GetGameInstance<UCircuitSession>();
    if(!Session) return;
    int32 Into=0,Span=1;
    const int32 Level=FCircuitCareer::LevelAt(Session->Career.Xp(),&Into,&Span);
    DrawRect(Amber,P.X*S,P.Y*S,38*S,36*S);
    DrawRect(Carbon,(P.X+2)*S,(P.Y+2)*S,34*S,32*S);
    DrawLabel(FString::FromInt(Level),P+FVector2D(19,6),23,S,Amber,TEXT("Bold"),.5f);
    DrawLabel(FString(FCircuitCareer::Title(Level)).ToUpper(),P+FVector2D(50,1),17,S,Paper,TEXT("Bold"));
    DrawLabel(Level>=FCircuitCareer::MaxLevel?FString(TEXT("Top level")):FString::Printf(TEXT("%d / %d XP"),Into,Span),
        P+FVector2D(Width,3),14,S,Muted,TEXT("Regular"),1);
    DrawRect(Rail,(P.X+50)*S,(P.Y+27)*S,(Width-50)*S,4*S);
    DrawRect(Amber,(P.X+50)*S,(P.Y+27)*S,(Width-50)*S*FMath::Clamp(float(Into)/Span,0.f,1.f),4*S);
}

void ACircuitHUD::DrawContracts(FVector2D P,float Width,float S)
{
    using namespace CircuitInterface;
    const auto* Session=GetGameInstance<UCircuitSession>();
    if(!Session) return;
    constexpr float Gap=8.f;
    const float Cell=(Width-Gap*(FCircuitCareer::Slots-1))/FCircuitCareer::Slots;
    for(int32 I=0;I<FCircuitCareer::Slots;++I) {
        const auto& Contract=Session->Career.Contract(I);
        const int32 Goal=FCircuitCareer::Goal(Contract);
        const FVector2D C=P+FVector2D(I*(Cell+Gap),0);
        DrawRect(Color(0x0c1116,.86f),C.X*S,C.Y*S,Cell*S,38*S);
        DrawLabel(FCircuitCareer::Describe(Contract),C+FVector2D(9,4),14,S,Paper,TEXT("Bold"));
        DrawLabel(FCircuitCareer::Count(Contract),C+FVector2D(9,20),12,S,Muted,TEXT("Bold"));
        DrawLabel(FString::Printf(TEXT("+%d XP"),FCircuitCareer::Reward(Contract)),C+FVector2D(Cell-9,20),12,S,Amber,TEXT("Bold"),1);
        DrawRect(Rail,C.X*S,(C.Y+36)*S,Cell*S,2*S);
        DrawRect(Mint,C.X*S,(C.Y+36)*S,Cell*S*FMath::Clamp(float(Contract.Progress)/Goal,0.f,1.f),2*S);
    }
}
