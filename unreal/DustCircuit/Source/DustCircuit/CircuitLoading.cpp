#include "CircuitLoading.h"

#if !WITH_EDITOR
#include "MoviePlayer.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SLeafWidget.h"
#include <atomic>

namespace CircuitLoad
{
// The movie player joins its Slate thread before broadcasting completion.
static std::atomic<int32> Paints{0};

// Only Slate primitives and the engine's packaged font are safe here. Map
// travel can destroy the old world and collect game objects during OnPaint.
class SCircuitTravel final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SCircuitTravel) {}
    SLATE_END_ARGS()

    void Construct(const FArguments&)
    {
        WhiteBrush=FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
        Title=FCoreStyle::GetDefaultFontStyle(TEXT("BoldItalic"),79);
        Caption=FCoreStyle::GetDefaultFontStyle(TEXT("Bold"),14);
        ForceVolatile(true);
    }
private:
    const FSlateBrush* WhiteBrush=nullptr;
    FSlateFontInfo Title,Caption;
    FVector2D ComputeDesiredSize(float) const override {return FVector2D(1280,720);}

    int32 OnPaint(const FPaintArgs&,const FGeometry& Geometry,const FSlateRect&,
        FSlateWindowElementList& Elements,int32 Layer,const FWidgetStyle&,bool) const override
    {
        using namespace CircuitInterface;
        const FVector2f Extent(Geometry.GetLocalSize());
        const float Scale=FMath::Min(Extent.X/1280.f,Extent.Y/720.f);
        if(Scale<=0) return Layer;
        const double Now=FPlatformTime::Seconds();
        const FVector2f Offset=(Extent-FVector2f(1280,720)*Scale)*.5f;
        constexpr auto FX=ESlateDrawEffect::None;
        FSlateDrawElement::MakeBox(Elements,Layer,Geometry.ToPaintGeometry(),WhiteBrush,FX,Carbon);
        const auto Space=[&](float X,float Y,float W,float H){
            return Geometry.ToPaintGeometry(FVector2f(W,H),FSlateLayoutTransform(Scale,Offset+FVector2f(X,Y)*Scale));
        };
        const auto Box=[&](float X,float Y,float W,float H,FLinearColor Tint){
            FSlateDrawElement::MakeBox(Elements,Layer+4,Space(X,Y,W,H),WhiteBrush,FX,Tint);
        };
        const auto Label=[&](float X,float Y,const TCHAR* Value,const FSlateFontInfo& Font,FLinearColor Tint){
            FSlateDrawElement::MakeText(Elements,Layer+5,Space(X,Y,600,140),FString(Value),Font,FX,Tint);
        };
        const auto Stroke=[&](TArray<FVector2f> Points,FLinearColor Tint,float Width,int32 Depth){
            FSlateDrawElement::MakeLines(Elements,Layer+Depth,Space(0,0,1280,720),MoveTemp(Points),FX,Tint,true,Width);
        };
        // A short amber lead and mint wake race along a contour.
        const FVector2f Centre(914,333);
        const auto Route=[&](float Angle,float Radius){
            const float Warp=1.f+.049f*FMath::Cos(3.f*Angle)+.038f*FMath::Sin(5.f*Angle)+.016f*FMath::Sin(9.f*Angle);
            return Centre+FVector2f(FMath::Cos(Angle),FMath::Sin(Angle))*Radius*Warp;
        };
        for(int32 Band=0;Band<23;++Band){
            TArray<FVector2f> Loop;
            Loop.Reserve(129);
            for(int32 I=0;I<=128;++I)
                Loop.Add(Route(I*(2.f*PI/128.f),36.f+Band*14.f));
            const float Opacity=FMath::Max(0.f,.73f-.06f*FMath::Abs(Band-11));
            Stroke(MoveTemp(Loop),Band==11 ? Mint.CopyWithNewOpacity(.45f) : Rail.CopyWithNewOpacity(Opacity),Band==11?3.f:1.f,1);
        }
        const float Theta=float(FMath::Fmod(Now,3.6)/3.6)*2.f*PI;
        const FVector2f Tip=Route(Theta,190.f);
        for(int32 I=0;I<26;++I){
            const float At=Theta-I*.038f;
            Stroke({Route(At,190.f),Route(At-.038f,190.f)},Mint.CopyWithNewOpacity(1.f-I/26.f),5.f,2);
        }
        Box(Tip.X-10,Tip.Y-10,20,20,Carbon);
        Box(Tip.X-6,Tip.Y-6,12,12,Amber);
        for(int32 I=0;I<3;++I){
            const float X=104.f+I*16.f;
            Stroke({{X,226},{X+11,198}},Amber,10.f,3);
        }
        Label(171,201,TEXT("DISTRICT ROYALE"),Caption,Mint);
        Label(92,227,TEXT("DUST"),Title,Paper);
        Label(92,325,TEXT("CIRCUIT"),Title,Amber);
        Label(100,596,TEXT("LOADING"),Caption,Paper);
        FCircuitLoading::Trail(100,634,1080,Now,Box);
        ++Paints;
        return Layer+5;
    }
};

static void Prepare()
{
    Paints=0;
    FLoadingScreenAttributes Attributes;
    Attributes.WidgetLoadingScreen=SNew(SCircuitTravel);
    Attributes.bAutoCompleteWhenLoadingCompletes=true;
    Attributes.bMoviesAreSkippable=false;
    GetMoviePlayer()->SetupLoadingScreen(Attributes);
}

static void ReportPaints()
{
    const auto Count=FString::Printf(TEXT("%d\n"),Paints.load());
    FFileHelper::SaveStringToFile(Count,*FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("LoadingFrames.txt")),
        FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM,&IFileManager::Get(),FILEWRITE_Append);
}
}

void FCircuitLoading::Startup()
{
    if(!IsMoviePlayerEnabled()) return;
    auto* Player=GetMoviePlayer();
    if(!Player || !Player->IsInitialized()) return;
    PrepareHandle=Player->OnPrepareLoadingScreen().AddStatic(&CircuitLoad::Prepare);
    if(FParse::Param(FCommandLine::Get(),TEXT("CircuitLoadingCheck")) || FCString::Strifind(FCommandLine::Get(),TEXT("CircuitPlaytest=")))
        FinishedHandle=Player->OnMoviePlaybackFinished().AddStatic(&CircuitLoad::ReportPaints);
    // The default module phase follows the engine's first PlayMovie call.
    // Pick up the rest of boot now. The engine handles all subsequent loads.
    if(!Player->IsMovieCurrentlyPlaying()) Player->PlayMovie();
}

void FCircuitLoading::Shutdown()
{
    if(PrepareHandle.IsValid())
        if(auto* Player=GetMoviePlayer()){
            Player->OnPrepareLoadingScreen().Remove(PrepareHandle);
            if(FinishedHandle.IsValid()) Player->OnMoviePlaybackFinished().Remove(FinishedHandle);
        }
}
#endif
