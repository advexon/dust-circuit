#include "CircuitLoading.h"

#if !WITH_EDITOR
#include "MoviePlayer.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SLeafWidget.h"
#include "CircuitDeployment.h"
#include "Engine/Texture2D.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Styling/SlateBrush.h"
#include "UObject/StrongObjectPtr.h"
#include <atomic>

namespace CircuitLoad
{
// The movie player joins its Slate thread before broadcasting completion.
static std::atomic<int32> Paints{0};

// District photographs stay referenced here because travel collects the HUD that
// normally owns them while the movie player's thread is still drawing.
static TArray<TStrongObjectPtr<UTexture2D>> Photos;
static TArray<FSlateBrush> PhotoBrushes;

static void LoadPhotos()
{
    if(!Photos.IsEmpty()) return;
    static const TCHAR* Keys[]={TEXT("cinder"),TEXT("relay"),TEXT("port"),TEXT("caldera"),TEXT("Terrain001"),TEXT("Terrain002"),TEXT("OsmicRally"),TEXT("SmallCircuit")};
    PhotoBrushes.SetNum(UE_ARRAY_COUNT(Keys));
    for(int32 I=0;I<UE_ARRAY_COUNT(Keys);++I) {
        const FString Path=FString::Printf(TEXT("/Game/DustCircuit/Navigation/Briefing_%s.Briefing_%s"),Keys[I],Keys[I]);
        auto* Photo=LoadObject<UTexture2D>(nullptr,*Path);
        Photos.Emplace(Photo);
        if(!Photo) continue;
        Photo->SetForceMipLevelsToBeResident(1.e6f);
        PhotoBrushes[I].SetResourceObject(Photo);
        PhotoBrushes[I].ImageSize=FVector2D(1280,720);
        PhotoBrushes[I].DrawAs=ESlateBrushDrawType::Image;
    }
}

class FSlatePainter final : public FCircuitPainter
{
public:
    FSlatePainter(const FGeometry& InGeometry,FSlateWindowElementList& InElements,int32 InLayer,const FSlateBrush* InWhite,const FSlateFontInfo* InFonts)
        : Geometry(InGeometry),Elements(InElements),Layer(InLayer),White(InWhite),Fonts(InFonts)
    {
        const FVector2f Local(Geometry.GetLocalSize());
        Scale=FMath::Min(Local.X/1280.f,Local.Y/720.f);
        Extent=Scale>0.f ? Local/Scale : FVector2f(1280,720);
    }
    // Paint order is call order, so each primitive takes the next layer.
    int32 Layer1() const { return Layer; }
    virtual void Box(float X,float Y,float W,float H,FLinearColor Tint) override
    {
        if(Tint.A>0.f && W>0.f && H>0.f) FSlateDrawElement::MakeBox(Elements,++Layer,Space(X,Y,W,H),White,ESlateDrawEffect::None,Tint);
    }
    virtual void Line(FVector2f A,FVector2f B,FLinearColor Tint,float Width) override
    {
        if(Tint.A<=0.f || A.Equals(B,.01f)) return;
        FSlateDrawElement::MakeLines(Elements,++Layer,Space(0,0,Extent.X,Extent.Y),TArray<FVector2f>{A,B},ESlateDrawEffect::None,Tint,true,Width*Scale*Geometry.Scale);
    }
    virtual void Fade(float X,float Y,float W,float H,FLinearColor From,FLinearColor To,bool Horizontal) override
    {
        TArray<FSlateGradientStop> Stops{{FVector2f(0,0),From},{Horizontal?FVector2f(W,0):FVector2f(0,H),To}};
        FSlateDrawElement::MakeGradient(Elements,++Layer,Space(X,Y,W,H),MoveTemp(Stops),Horizontal?Orient_Vertical:Orient_Horizontal,ESlateDrawEffect::None);
    }
    virtual void Text(const FString& Value,float X,float Y,float Height,FLinearColor Tint,EFace Face,float Anchor=0.f) override
    {
        if(Tint.A<=.01f) return;
        FSlateFontInfo Font=Fonts[int32(Face)];
        Font.Size=Height*.70f;
        if(Anchor>0.f && FSlateApplication::IsInitialized())
            X-=Anchor*FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Value,Font).X;
        FSlateDrawElement::MakeText(Elements,++Layer,Space(X,Y,1200,170),Value,Font,ESlateDrawEffect::None,Tint);
    }
    virtual void Photo(int32 Venue,float X,float Y,float W,float H,FVector2f UV,FVector2f Span,float Alpha) override
    {
        if(!Photos.IsValidIndex(Venue) || !Photos[Venue].IsValid()) return;
        // Draw the whole photograph at the size that puts this crop on screen.
        const FVector2f Full(W/Span.X,H/Span.Y);
        FSlateDrawElement::MakeBox(Elements,++Layer,Space(X-UV.X*Full.X,Y-UV.Y*Full.Y,Full.X,Full.Y),&PhotoBrushes[Venue],ESlateDrawEffect::None,FLinearColor(1,1,1,Alpha));
    }
private:
    FPaintGeometry Space(float X,float Y,float W,float H) const
    {
        return Geometry.ToPaintGeometry(FVector2f(W,H),FSlateLayoutTransform(Scale,FVector2f(X,Y)*Scale));
    }
    const FGeometry& Geometry;
    FSlateWindowElementList& Elements;
    int32 Layer;
    float Scale=1.f;
    const FSlateBrush* White;
    const FSlateFontInfo* Fonts;
};

class SCircuitTravel final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SCircuitTravel) {}
    SLATE_END_ARGS()

    void Construct(const FArguments&)
    {
        WhiteBrush=FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
        Fonts[0]=FCoreStyle::GetDefaultFontStyle(TEXT("Regular"),14);
        Fonts[1]=FCoreStyle::GetDefaultFontStyle(TEXT("Bold"),14);
        Fonts[2]=FCoreStyle::GetDefaultFontStyle(TEXT("BoldItalic"),14);
        View.Card=FCircuitDeployment::Current();
        ForceVolatile(true);
    }
private:
    const FSlateBrush* WhiteBrush=nullptr;
    FSlateFontInfo Fonts[3];
    FCircuitDeployment::FView View;
    FVector2D ComputeDesiredSize(float) const override {return FVector2D(1280,720);}

    int32 OnPaint(const FPaintArgs&,const FGeometry& Geometry,const FSlateRect&,
        FSlateWindowElementList& Elements,int32 Layer,const FWidgetStyle&,bool) const override
    {
        if(Geometry.GetLocalSize().X<=0. || Geometry.GetLocalSize().Y<=0.) return Layer;
        FSlatePainter Painter(Geometry,Elements,Layer,WhiteBrush,Fonts);
        FCircuitDeployment::Paint(Painter,View,FPlatformTime::Seconds());
        ++Paints;
        return Painter.Layer1();
    }
};

static void Prepare()
{
    Paints=0;
    if(FCircuitDeployment::Current().Venue!=INDEX_NONE) LoadPhotos();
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
    FCircuitDeployment::Begin(FCircuitDeployment::EKind::Boot);
    // No driver exists yet, so read the saved camera motion setting directly.
    int32 Shake=2;
    if(GConfig && GConfig->GetInt(TEXT("DustCircuit.Player"),TEXT("CameraShake"),Shake,GGameUserSettingsIni))
        FCircuitDeployment::SetMotion(Shake*.5f);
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
    CircuitLoad::PhotoBrushes.Reset();
    CircuitLoad::Photos.Reset();
}
#endif
