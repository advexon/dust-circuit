#include "CircuitHUD.h"
#include "CircuitInterface.h"
#include "CircuitCanvasPainter.h"
#include "CircuitRoyale.h"
#include "CircuitPractice.h"
#include "CircuitSoundscape.h"
#include "CircuitShowroom.h"
#include "CircuitLivery.h"
#include "Engine/TextureRenderTarget2D.h"
#include "CircuitOnline.h"
#include "CanvasItem.h"
#include "GlobalRenderResources.h"
#include "EngineFontServices.h"
#include "Fonts/FontMeasure.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Engine/Font.h"

namespace
{
FLinearColor Ink(uint32 RGB)
{
    return FLinearColor::FromSRGBColor(FColor((RGB>>16)&255,(RGB>>8)&255,RGB&255));
}

float LabelWidth(const FString& Text,const FSlateFontInfo& Font)
{
    const auto Measure=FEngineFontServices::Get().GetFontMeasure();
    return Measure ? Measure->Measure(Text,Font).X : 0.f;
}

FName MapButton(int32 Index) { return FName(*FString::Printf(TEXT("Landmark_%d"),Index)); }
FName DistrictButton(int32 Index) { return FName(*FString::Printf(TEXT("District_%d"),Index)); }
FName BotDifficultyButton(int32 Index) { return FName(*FString::Printf(TEXT("BotDifficulty_%d"),Index)); }
FName LiveryButton(int32 Index) { return FName(*FString::Printf(TEXT("Livery_%d"),Index)); }
}

float ACircuitHUD::DrawLabel(const FString& Text, FVector2D Position, float Height, float Scale, FLinearColor Color,
                             FName Face, float Anchor, bool Shadow)
{
    const auto* Driver=Cast<ACircuitDriver>(PlayerOwner);
    if(Driver && Driver->HighContrast() && Color.GetLuminance()>.16f) Shadow=true;
    const FSlateFontInfo Font(ChartFont,FMath::Max(6,FMath::RoundToInt(Height*Scale*.70f)),Face);
    FCanvasTextItem Label(Position*Scale,FText::FromString(Text),Font,Color);
    const float Width=Anchor!=0 ? LabelWidth(Text,Font) : 0;
    Label.Position.X=FMath::RoundToFloat(Label.Position.X-Width*Anchor);
    Label.Position.Y=FMath::RoundToFloat(Label.Position.Y);
    if (Shadow) {
        Label.bOutlined=true;
        Label.OutlineColor=FLinearColor(.008,.014,.015,.94);
        Label.EnableShadow(FLinearColor(0,0,0,.82),FVector2D(Scale,Scale));
    }
    Label.bDontCorrectStereoscopic=true;
    Canvas->DrawItem(Label);
    return Label.DrawnSize.X/Scale;
}

void ACircuitHUD::DrawFlag(FVector2D P, float S, FLinearColor Color)
{
    DrawRect(FLinearColor(.008,.018,.025,1),(P.X-2)*S,(P.Y-12)*S,4*S,14*S);
    DrawRect(Color,(P.X-1)*S,(P.Y-11)*S,2*S,12*S);
    DrawRect(Color,P.X*S,(P.Y-11)*S,10*S,6*S);
    DrawRect(FLinearColor(.01,.025,.033,1),(P.X+2)*S,(P.Y-9)*S,5*S,1*S);
}

void ACircuitHUD::DrawLandmark(FVector2D Point,const FString& Name,int32 Index,bool Pinned,float S)
{
    const FName Button=MapButton(Index);
    const bool Hover=HitBoxesOver.Contains(Button) && !PlayerOwner->IsPaused();
    const FLinearColor Color=Pinned?Ink(0x70dbff):(Hover?Ink(0xffc363):Ink(0xf9f6e6));
    const FSlateFontInfo Font(ChartFont,FMath::Max(6,FMath::RoundToInt(13*S*.70f)),TEXT("Bold"));
    const double Half=LabelWidth(Name,Font)/(2*S)+5;
    DrawLabel(Name,Point+FVector2D(0,5),13,S,Color,TEXT("Bold"),.5f,true);
    if (Pinned) DrawFlag(Point,S,Color);
    else {
        const FVector2D Upper=Point+FVector2D(0,-4),Left=Point+FVector2D(-4,0);
        const FVector2D Lower=Point+FVector2D(0,4),Right=Point+FVector2D(4,0);
        for (int Pass=0;Pass<2;++Pass) {
            const auto C=Pass ? Color : Ink(0x28342f);
            const float Width=(Pass ? 1.3f : 3.4f)*S;
            DrawLine(Upper.X*S,Upper.Y*S,Right.X*S,Right.Y*S,C,Width);
            DrawLine(Right.X*S,Right.Y*S,Lower.X*S,Lower.Y*S,C,Width);
            DrawLine(Lower.X*S,Lower.Y*S,Left.X*S,Left.Y*S,C,Width);
            DrawLine(Left.X*S,Left.Y*S,Upper.X*S,Upper.Y*S,C,Width);
        }
    }
    if (!PlayerOwner->IsPaused())
        AddHitBox((Point-FVector2D(Half,9))*S,FVector2D(2*Half,30)*S,Button,true);
}

void ACircuitHUD::DrawBriefing(const ACircuitRoyale& Game,float S)
{
    using namespace CircuitInterface;
    const float W=Canvas->SizeX/S,H=Canvas->SizeY/S;
    const float X=(W-1192)*.5f,Y=(H-720)*.5f;
    const int Selected=Game.SelectedVenue;
    const auto& Sites=Game.PreviewSites(Selected);
    const bool Pinned=Sites.IsValidIndex(Game.Waypoint);
    const bool Interactive=!PlayerOwner->IsPaused();
    auto Box=[&](float L,float T,float A,float B,FLinearColor C){DrawRect(C,L*S,T*S,A*S,B*S);};
    auto Text=[&](const FString& Value,float L,float T,float Size,FLinearColor C,FName Face=TEXT("Regular"),float Anchor=0.f){
        DrawLabel(Value,{L,T},Size,S,C,Face,Anchor);
    };
    auto Cover=[&](UTexture2D* Texture,float L,float T,float A,float B) {
        if(!Texture) return;
        // The illustrated plates have a 16:9 authoring aspect, independent of their texture storage.
        const float U=FMath::Min(1.f,(A/B)/(16.f/9.f)),V=FMath::Min(1.f,(16.f/9.f)/(A/B));
        DrawTexture(Texture,L*S,T*S,A*S,B*S,(1-U)*.5f,(1-V)*.5f,U,V,FLinearColor::White,BLEND_Opaque);
    };
    auto Hit=[&](FName Id,float L,float T,float A,float B){
        if(Interactive) AddHitBox({L*S,T*S},{A*S,B*S},Id,true);
    };

    const auto* PlayerDriver=Cast<ACircuitDriver>(PlayerOwner);
    const bool Pad=PlayerDriver && PlayerDriver->UsingGamepad();
    const FLinearColor Stage=Carbon,Hairline=Color(0x36404b),Clear=Stage.CopyWithNewOpacity(0.f);
    const auto Hover=[&](FName Id){return Interactive && HitBoxesOver.Contains(Id);};
    auto Keycap=[&](const FString& Key,float Right,float Top,bool Bright=false){
        const float Width=FMath::Max(20.f,10.f+Key.Len()*8.f);
        Box(Right-Width,Top,Width,20,Bright?Stage:Color(0x424c56));
        if(!Bright) Box(Right-Width+1,Top+1,Width-2,18,Stage);
        Text(Key,Right-Width*.5f,Top+2,13,Bright?Paper:Muted,TEXT("Bold"),.5f);
    };
    auto Slashes=[&](float Left,float Top,float Length,float Weight,FLinearColor Tint){
        for(int32 I=0;I<3;++I) {
            const float At=Left+I*Weight*2;
            DrawLine(At*S,(Top+Length)*S,(At+Length*.36f)*S,Top*S,Tint,Weight*S);
        }
    };

    // Reserve the centre of the service bay for the actual player vehicle.
    // The district horizon bleeds into the left edge of the bay, while the
    // control strips remain anchored to a safe 1280 x 720 frame.
    Box(0,0,W,H,Stage);
    const double Now=FPlatformTime::Seconds();
    FCircuitCanvasPainter Painter(*this,S);
    const float Motion=PlayerDriver ? PlayerDriver->ImpactScale() : 1.f;
    const bool Animate=Motion>.01f;
    if(MenuMotion.Opened<0.) {
        FCircuitDeployment::ReachMenu();
        FCircuitDeployment::SetMotion(Motion);
        MenuMotion.Opened=MenuMotion.Last=Now;
        MenuMotion.Format=float(Game.Format);
        MenuMotion.Bots=float(Game.GetSelectedBotDifficulty());
        for(int32 I=0;I<UE_ARRAY_COUNT(MenuMotion.Cards);++I) MenuMotion.Cards[I]=I==Selected;
    }
    const float Frame=float(FMath::Clamp(Now-MenuMotion.Last,0.,.1));
    MenuMotion.Last=Now;
    auto Chase=[&](float& Value,float Goal,float Rate) { Value=Animate ? FMath::FInterpTo(Value,Goal,Frame,Rate) : Goal; };
    if(MenuMotion.Venue!=Selected) {
        MenuMotion.Previous=MenuMotion.Venue;
        MenuMotion.Venue=Selected;
        MenuMotion.VenueAt=Now;
    }
    // Every district change runs one short sequence from this age.
    const float VenueAge=Animate ? float(Now-MenuMotion.VenueAt) : 10.f;
    auto Arrive=[&](float Delay,float Seconds) { return 1.f-FMath::Cube(1.f-FMath::Clamp((VenueAge-Delay)/Seconds,0.f,1.f)); };
    const float Swap=Arrive(0.f,.42f);
    Cover(VenueArt[Swap<1.f && VenueArt.IsValidIndex(MenuMotion.Previous) ? MenuMotion.Previous : Selected],0,Y+60,X+307,395);
    if(Swap<1.f && VenueArt.IsValidIndex(MenuMotion.Previous) && VenueArt[Selected]) {
        const float A=X+307,B=395,U=FMath::Min(1.f,(A/B)/(16.f/9.f)),V=FMath::Min(1.f,(16.f/9.f)/(A/B));
        DrawTexture(VenueArt[Selected],0,(Y+60)*S,A*S,B*S,(1-U)*.5f,(1-V)*.5f,U,V,FLinearColor(1,1,1,Swap),BLEND_Translucent);
    }
    DrawScrim({0,Y+60},{X+307,395},S,Color(0x070b10,.63f),Stage);
    DrawScrim({0,Y+60},{X+157,395},S,Clear,Stage,true);
    Box(X+157,Y+60,200,395,Stage);
    const int32 Livery=Game.GetSelectedLivery();
    if(!Showroom && FApp::CanEverRender()){
        FActorSpawnParameters Params;
        Params.Owner=this;
        Params.ObjectFlags|=RF_Transient;
        Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        Showroom=GetWorld()->SpawnActor<ACircuitShowroom>(FVector(400000,330000,-150000),FRotator::ZeroRotator,Params);
    }
    UTexture* Portrait=GaragePlates[Livery].Get();
    const auto* Online=Cast<ACircuitOnlineDriver>(PlayerOwner);
    const bool CanInspect=Interactive && !(Online && Online->JoinOpen());
    if(Showroom){
        const FBox2D Bounds(FVector2D(X+237,Y+65)*S,FVector2D(X+846,Y+437)*S);
        Showroom->Inspect(*PlayerOwner,Bounds,Now,CanInspect);
        if(auto* LivePortrait=Showroom->Portrait(Now,!Interactive,Livery)) Portrait=LivePortrait;
    }
    if(Portrait){
        constexpr float PortraitWidth=750,PortraitHeight=PortraitWidth*528/960;
        const float Left=X+141,Top=Y+47;
        DrawTexture(Portrait,Left*S,Top*S,PortraitWidth*S,PortraitHeight*S,0,0,1,1,FLinearColor::White,BLEND_Opaque);
        DrawScrim({Left,Top},{123,PortraitHeight},S,Stage,Clear,true);
        DrawScrim({Left+PortraitWidth-90,Top},{90,PortraitHeight},S,Clear,Stage,true);
        DrawScrim({Left,Top},{PortraitWidth,48},S,Stage,Clear);
        DrawScrim({Left,Top+PortraitHeight-57},{PortraitWidth,57},S,Clear,Stage);
    }
    if(CanInspect && Showroom && Showroom->IsShowingLivery(Livery)){
        DrawLabel(Pad?TEXT("Right stick to rotate"):TEXT("Drag to rotate"),{X+852,Y+69},15,S,Muted,TEXT("Regular"),1,true);
    }
    DrawContracts({X+252,Y+413},600,S);

    Box(0,0,W,Y+60,Stage);
    Box(0,Y+59,W,1,Hairline);
    Slashes(X+3,Y+19,22,4,Amber);
    Text(TEXT("DUST CIRCUIT"),X+38,Y+13,29,Paper,TEXT("Bold Italic"));
    if(const auto* Session=GetGameInstance<UCircuitSession>()){
        const auto& Record=Session->DriverRecords[int32(Game.Format)];
        Box(X+242,Y+15,1,30,Hairline);
        DrawCareerBadge({X+260,Y+12},300,S);
        if(Record.Finishes>0)
            Text(FString::Printf(TEXT("Wins %d  /  Starts %d  /  Best %d"),Record.Wins,Record.Finishes,Record.BestEliminations),
                X+385,Y+535,14,Muted,TEXT("Regular"),1);
    }
    auto TopLink=[&](FName Id,const TCHAR* Label,const TCHAR* Key,float Left,float Width){
        const bool Focused=Hover(Id);
        if(Focused) {
            DrawScrim({Left,Y+5},{Width,53},S,Clear,Panel);
            Box(Left,Y+58,Width,2,Amber);
        }
        Text(Label,Left+8,Y+20,16,Focused?Amber:Paper,TEXT("Bold"));
        Keycap(Key,Left+Width-8,Y+20);
        Hit(Id,Left,Y+5,Width,53);
    };
    TopLink(TEXT("Practice"),TEXT("Driving school"),Pad?TEXT("LB"):TEXT("K"),X+605,165);
    TopLink(TEXT("HostOnline"),TEXT("Host game"),TEXT("H"),X+791,123);
    TopLink(TEXT("JoinOnline"),TEXT("Join game"),TEXT("J"),X+935,115);
    Box(X+1069,Y+20,1,20,Hairline);
    TopLink(TEXT("Options"),TEXT("Options"),Pad?TEXT("Menu"):TEXT("ESC"),X+1080,120);

    const int32 ChoiceCode=((Selected*3+int32(Game.Format))*3+int32(Game.GetSelectedBotDifficulty()))*CircuitLivery::Count+Livery;
    if(auto* Audio=GetWorld()->GetSubsystem<UCircuitSoundscape>()){
        Audio->SetDistrict(Selected);
        if(PreviousBriefingChoice!=INDEX_NONE && PreviousBriefingChoice!=ChoiceCode) Audio->Panel(false);
    }
    PreviousBriefingChoice=ChoiceCode;
    FString Head,Tail;
    FString(Game.VenueName(Selected)).Split(TEXT(" "),&Head,&Tail);
    const float Heading=Arrive(.04f,.38f),Second=Arrive(.10f,.38f),Body=Arrive(.18f,.4f);
    Box(X,Y+96,21*Heading,2,Amber);
    Text(FString::Printf(TEXT("DISTRICT   %02d    /    %02d"),Selected+1,Game.VenueCount()),X+32,Y+88,14,Amber,TEXT("Bold"));
    Text(Head.ToUpper(),X-2-(1-Heading)*34,Y+110,42,Paper.CopyWithNewOpacity(Heading),TEXT("Bold Italic"));
    Text(Tail.ToUpper(),X-2-(1-Second)*34,Y+152,42,Paper.CopyWithNewOpacity(Second),TEXT("Bold Italic"));
    const FString Caption=Game.VenueDescription(Selected);
    const FSlateFontInfo CaptionFont(ChartFont,FMath::RoundToInt(16*S*.70f),TEXT("Regular"));
    FString Line;
    TArray<FString> Words;
    Caption.ParseIntoArrayWS(Words);
    float Baseline=Y+212;
    for(const FString& Word:Words){
        const FString Candidate=Line.IsEmpty()?Word:Line+TEXT(" ")+Word;
        if(!Line.IsEmpty() && LabelWidth(Candidate,CaptionFont)>202*S){
            Text(Line,X,Baseline,16,Muted.CopyWithNewOpacity(Body));
            Baseline+=20;
            Line=Word;
        } else Line=Candidate;
    }
    Text(Line,X,Baseline,16,Muted.CopyWithNewOpacity(Body));

    // Paint chips sit beneath the vehicle nameplate. The narrow exposed
    // stripe is a second cue for distinguishing similar base colours.
    Text(TEXT("LIVERY"),X,Y+319,14,Muted,TEXT("Bold"));
    Text(CircuitLivery::Name(Livery),X,Y+340,25,Paper,TEXT("Bold Italic"));
    Keycap(Pad?TEXT("X"):TEXT("C"),X+173,Y+320);
    Text(TEXT("Cycle"),X+219,Y+321,14,Muted,TEXT("Regular"),1);
    const FLinearColor Stripe[]={Color(0xdce4ef),Color(0xffedc8),Color(0x12426b),Color(0x183960),Color(0xd1ff39)};
    static_assert(UE_ARRAY_COUNT(Stripe)==CircuitLivery::Count);
    for(int32 I=0;I<CircuitLivery::Count;++I){
        const FName Id=LiveryButton(I);
        const float L=X+I*45.f,T=Y+385;
        const bool Equipped=I==Livery;
        Box(L,T,39,28,CircuitLivery::Swatch(I));
        DrawLine((L+23)*S,(T+27)*S,(L+33)*S,(T+1)*S,Stripe[I],4*S);
        DrawScrim({L,T},{39,28},S,Color(0xffffff,.15f),Color(0x030709,.42f));
        Box(L,T,39,1,Color(0xffffff,.35f));
        if(Equipped || Hover(Id)) Box(L,T+32,39,3,Equipped?Amber:Paper);
        Hit(Id,L-2,T-6,43,44);
    }

    constexpr float Side=304;
    const float MapX=X+1192-Side,MapY=Y+102;
    Text(TEXT("DISTRICT MAP"),MapX,Y+72,15,Paper,TEXT("Bold"));
    const float Width=Game.ChartWidth(Selected);
    const FString Extent=Width>=100000?FString::Printf(TEXT("%.0f × %.0f km"),Width/100000,Width/100000):FString::Printf(TEXT("%.0f × %.0f m"),Width/100,Width/100);
    Text(Extent,MapX+Side,Y+72,15,Muted,TEXT("Regular"),1);
    Box(MapX-1,MapY-1,Side+2,Side+2,Hairline);
    if(Overviews[Selected]) DrawTexture(Overviews[Selected],MapX*S,MapY*S,Side*S,Side*S,0,0,1,1,FLinearColor::White,BLEND_Opaque);
    Box(MapX,MapY,Side,Side,Color(0x0b1820,.16f));
    // Survey the district: a scan line, the road network, then light traffic.
    FCircuitDeployment::Roads(Painter,Selected,FVector2f(MapX,MapY),Side,VenueAge-.05f,Now,Color(0xf0eee8,.62f),1.8f,Motion);
    if(VenueAge<.7f) {
        const float Scan=FMath::Clamp(VenueAge/.7f,0.f,1.f);
        DrawScrim({MapX,MapY+FMath::Max(0.f,Side*Scan-46.f)},{Side,FMath::Min(46.f,Side*Scan)},S,Color(0x77c9bd,0.f),Color(0x77c9bd,.34f*(1.f-Scan)));
        Box(MapX,MapY+Side*Scan,Side,1.5f,Mint.CopyWithNewOpacity(1.f-Scan));
    }
    for(int I=0;I<=8;++I){
        const float Step=Side*I/8,MarkLength=I%4==0?5.f:2.f;
        const auto Shade=I%4==0?Muted:Hairline;
        Box(MapX+Step,MapY-MarkLength,1,MarkLength,Shade);
        Box(MapX+Step,MapY+Side,1,MarkLength,Shade);
        Box(MapX-MarkLength,MapY+Step,MarkLength,1,Shade);
        Box(MapX+Side,MapY+Step,MarkLength,1,Shade);
    }
    for(int I=0;I<Sites.Num();++I){
        const FVector World=Sites[I].Position;
        DrawLandmark({MapX+Side*(.5+World.Y/Width),MapY+Side*(.5-World.X/Width)},Sites[I].Name,I,Game.Waypoint==I,S);
    }
    Box(MapX+5,MapY+5,20,20,Stage);
    Text(TEXT("N"),MapX+15,MapY+6,15,Paper,TEXT("Bold"),.5f);
    Box(MapX+Side-56,MapY+Side-26,51,21,Stage);
    Box(MapX+Side-50,MapY+Side-9,Side/8,2,Paper);
    Text(FString::Printf(TEXT("%.0f m"),Width/800),MapX+Side-31,MapY+Side-24,12,Paper,TEXT("Bold"),.5f);
    DrawFlag({MapX+2,Y+436},S,Pinned?Ice:Muted);
    const TCHAR* PinHint=Pad?TEXT("In a match, press View then A to pin"):TEXT("Click a landmark or press P to pin it");
    Text(Pinned?Sites[Game.Waypoint].Name:PinHint,MapX+21,Y+420,Pinned?17:15,Pinned?Ice:Muted,TEXT("Regular"));
    if(Pinned && !Pad) PanelButton(TEXT("ClearPin"),TEXT("Clear"),TEXT("X"),{MapX+Side-94,Y+414},{94,31},S,false,Interactive);
    if(const auto* Session=GetGameInstance<UCircuitSession>();Session && !Session->Message.IsEmpty()){
        Box(X+252,Y+67,600,30,Panel);
        Text(Session->Message.Left(68),X+552,Y+73,15,Amber,TEXT("Bold"),.5f);
    }

    // Keep all match settings in a single horizontal scan before launch.
    Box(0,Y+456,W,H-Y-456,Stage);
    Box(0,Y+456,W,1,Hairline);
    DrawScrim({0,Y+457},{W,101},S,Color(0x181f26),Stage);
    constexpr float Group=385;
    const float SecondGroup=X+442;
    auto Choice=[&](FName Id,const TCHAR* Label,float Origin,int Index,bool Active){
        const float Left=Origin+Index*Group/3;
        const bool Focus=Hover(Id);
        const float Top=Y+491,Span=Group/3;
        if(Focus) Box(Left,Top,Span,34,Hairline);
        Box(Left,Top+34,Span,1.f,Focus?Paper:Hairline);
        Text(Label,Left+Span*.5f,Top+4,20,Active?Amber:Focus?Paper:Muted,TEXT("Bold"),.5f);
        Hit(Id,Left,Top-1,Span,39);
    };
    // One highlight slides between the options instead of jumping.
    auto Slider=[&](float& Position,int32 Goal,float Origin) {
        Chase(Position,float(Goal),16.f);
        const float Left=Origin+Position*Group/3;
        DrawScrim({Left,Y+491},{Group/3,34},S,Clear,Color(0xeda94d,.14f));
        Box(Left,Y+525,Group/3,2.f,Amber);
    };
    Text(TEXT("MATCH FORMAT"),X,Y+466,14,Paper,TEXT("Bold"));
    Keycap(Pad?TEXT("Y"):TEXT("T"),X+Group,Y+465);
    const TCHAR* Modes[]={TEXT("Solo"),TEXT("Duos"),TEXT("5 vs 5")};
    for(int I=0;I<3;++I){
        const FName Id(*FString::Printf(TEXT("Format_%d"),I));
        Choice(Id,Modes[I],X,I,I==int32(Game.Format));
    }
    Slider(MenuMotion.Format,int32(Game.Format),X);
    Text(Game.TeamSize()==1?TEXT("10 drivers   /   Last buggy wins"):Game.TeamSize()==2?
        TEXT("5 pairs   /   Last team wins"):TEXT("2 teams of 5   /   Last team wins"),X,Y+534,15,Muted);
    Box(X+413,Y+470,1,70,Hairline);
    if(Game.Format==ECircuitFormat::Solo){
        const auto Difficulty=Game.GetSelectedBotDifficulty();
        Text(TEXT("BOT DIFFICULTY"),SecondGroup,Y+466,14,Paper,TEXT("Bold"));
        Keycap(Pad?TEXT("RB"):TEXT("F"),SecondGroup+Group,Y+465);
        for(int32 I=0;I<3;++I){
            const auto Level=ECircuitBotDifficulty(I);
            Choice(BotDifficultyButton(I),Game.BotDifficultyName(Level),SecondGroup,I,Level==Difficulty);
        }
        Slider(MenuMotion.Bots,int32(Difficulty),SecondGroup);
        const TCHAR* Description=Difficulty==ECircuitBotDifficulty::Easy?TEXT("Slower reactions and shorter range"):
            Difficulty==ECircuitBotDifficulty::Hard?TEXT("Fast reactions and pursuit cutoffs"):TEXT("Balanced pursuit and reaction time");
        Text(Description,SecondGroup,Y+534,15,Muted);
    }else{
        Text(TEXT("SQUAD RALLY"),SecondGroup,Y+466,14,Paper,TEXT("Bold"));
        DrawFlag({SecondGroup+3,Y+514},S,Mint);
        Text(Pad?TEXT("D-pad down  /  Call squad"):TEXT("G  /  Call squad"),SecondGroup+24,Y+494,21,Mint,TEXT("Bold"));
        Box(SecondGroup,Y+525,Group,1,Hairline);
        Text(TEXT("Mark a landmark to rally your team after deployment."),SecondGroup,Y+534,15,Muted);
    }
    const bool LaunchHover=Hover(TEXT("Deploy"));
    const float LaunchY=Y+476;
    Chase(MenuMotion.Deploy,LaunchHover?1.f:0.f,14.f);
    Box(MapX,LaunchY,Side,62,FMath::Lerp(Amber,Paper,MenuMotion.Deploy));
    if(Animate) {
        // A slow glint keeps the main action findable without flashing.
        const float Glint=float(FMath::Fmod(Now-MenuMotion.Opened,3.8)/.8);
        if(Glint<1.f) for(int32 I=0;I<12;++I) {
            const float At=MapX-60+Glint*(Side+80)+(12-I)*1.75f,L=FMath::Clamp(At,MapX,MapX+Side),R=FMath::Clamp(At+34,MapX,MapX+Side);
            if(R>L) Box(L,LaunchY+I*62.f/12.f,R-L,62.f/12.f+.5f,Color(0xffffff,.22f*FMath::Sin(Glint*PI)));
        }
    }
    Box(MapX,LaunchY,Side,1,Color(0xffffff,.4f));
    Slashes(MapX+14+MenuMotion.Deploy*5,LaunchY+21,20,3,Stage);
    const FString DeployCaption=FString::Printf(TEXT("Deploy %s"),Game.FormatName(Game.Format));
    Text(DeployCaption.ToUpper(),MapX+44,LaunchY+16,25,Stage,TEXT("Bold Italic"));
    Keycap(Pad?TEXT("A"):TEXT("ENTER"),MapX+Side-14,LaunchY+21,true);
    Hit(TEXT("Deploy"),MapX,LaunchY,Side,62);

    DrawLabel(TEXT("New random starting point every match"),{MapX+Side*.5f,Y+541},13,S,Muted,TEXT("Regular"),.5f);

    const float RailTop=Y+561;
    Box(0,RailTop,W,1,Hairline);
    Text(TEXT("DISTRICTS"),X,RailTop+12,15,Paper,TEXT("Bold"));
    {
        const FName Id(TEXT("RollDistrict"));
        const bool Focus=Hover(Id),Busy=Game.Rolling();
        const float L=X+100,T=RailTop+7;
        Box(L,T,Pad?164:146,27,Busy?Color(0xeda94d,.22f):Focus?Hairline:Panel);
        Box(L,T+26,Pad?164:146,1.5f,Busy||Focus?Amber:Hairline);
        Text(Busy?TEXT("Choosing..."):TEXT("Surprise me"),L+11,T+4,16,Busy||Focus?Amber:Paper,TEXT("Bold"));
        Keycap(Pad?TEXT("View"):TEXT("R"),L+(Pad?157:139),T+3);
        Hit(Id,L,T,Pad?164:146,27);
    }
    Text(Pad?TEXT("D-pad    Select district"):TEXT("1–8    Select district"),X+1192,RailTop+12,15,Muted,TEXT("Regular"),1);
    if(Selected==6) Text(TEXT("Race Track by Ville Seppanen"),X+596,RailTop+12,14,Muted,TEXT("Regular"),.5f);
    else if(Selected==7) Text(TEXT("Small Race Track by Lucian Pavel"),X+596,RailTop+12,14,Muted,TEXT("Regular"),.5f);
    else if(Selected>=4) Text(TEXT("Terrain by ambientCG"),X+596,RailTop+12,14,Muted,TEXT("Regular"),.5f);
    constexpr float CardW=145,CardH=94,Gap=4.5f;
    for(int I=0;I<Game.VenueCount();++I){
        const float T=RailTop+42,L=X+I*(CardW+Gap);
        const FName Id=DistrictButton(I);
        const bool Active=I==Selected,Focus=Hover(Id);
        // The chosen card lifts and its photograph pushes in.
        Chase(MenuMotion.Cards[I],Active?1.f:Focus?.55f:0.f,13.f);
        const float Lit=MenuMotion.Cards[I],Rise=Lit*5.f*(Animate?1.f:0.f);
        const float Intro=Animate ? 1.f-FMath::Cube(1.f-FMath::Clamp(float(Now-MenuMotion.Opened-.12-I*.035)/.35f,0.f,1.f)) : 1.f;
        const float Top=T-Rise+(1.f-Intro)*26.f,Tall=CardH+Rise;
        if(VenueArt[I]) {
            const float Zoom=1.f+.10f*Lit,Ratio=(CardW/Tall)/(16.f/9.f);
            const float U=FMath::Min(1.f,Ratio)/Zoom,V=FMath::Min(1.f,1.f/Ratio)/Zoom;
            DrawTexture(VenueArt[I],L*S,Top*S,CardW*S,Tall*S,(1-U)*.5f,(1-V)*.5f,U,V,FLinearColor::White,BLEND_Opaque);
        }
        Box(L,Top,CardW,Tall,Color(0x0b151f,FMath::Lerp(.46f,.02f,Lit)));
        DrawScrim({L,Top},{CardW,Tall},S,Color(0x070c10,.28f),Color(0x070c10,0));
        DrawScrim({L,Top+26},{CardW,Tall-26},S,Color(0x070c10,0),Color(0x070c10,.98f));
        DrawLabel(FString::Printf(TEXT("%02d"),I+1),{L+10,Top+8},15,S,FMath::Lerp(Paper,Amber,Active?Lit:0.f),TEXT("Bold"),0,true);
        Text(Game.VenueName(I),L+10,Top+Tall-30,16,Paper,TEXT("Bold"));
        Box(L,Top+Tall-2,CardW*FMath::Clamp(Lit*(Active?1.f:1.8f),0.f,1.f),Active?3.f:2.f,Active?Amber:Paper);
        if(Intro<1.f) Box(L,Top-1,CardW,Tall+3,Stage.CopyWithNewOpacity(1.f-Intro));
        Hit(Id,L,T,CardW,CardH);
    }
    // The menu opens with the same slanted wipe that ends every loading card.
    if(Animate) FCircuitDeployment::Wipe(Painter,float(Now-MenuMotion.Opened)/.55f,Carbon);
    if (Interactive) ACircuitPractice::ObserveBriefing(*this,Game);
}

void ACircuitHUD::NotifyHitBoxClick(FName Name)
{
    Super::NotifyHitBoxClick(Name);
    auto* Game=GetWorld()->GetAuthGameMode<ACircuitRoyale>();
    auto* Driver=Cast<ACircuitDriver>(PlayerOwner);
    if(!Driver)return;
    auto* Online=Cast<ACircuitOnlineDriver>(Driver);
    if(Online && Online->JoinOpen()) return;
    if(Driver->MenuOpen()) {
        Driver->HandleOptionClick(Name);
        return;
    }
    if(HandleReplayClick(Name)) return;
    if(!Game){
        auto* Net=GetWorld()->GetGameState<ACircuitOnlineState>();
        if(Online && Net && ECircuitStage(Net->Stage)==ECircuitStage::Results){
            if(Name==TEXT("ResultDistricts")) Online->Leave();
            return;
        }
        if(Online && Net && Online->Chart)for(int I=0;I<ACircuitRoyale::PreviewSites(Net->Venue).Num();++I)
            if(Name==MapButton(I)) Online->Waypoint=Online->Waypoint==I?-1:I;
        return;
    }
    if(Online && Game->Stage==ECircuitStage::Selection){
        if(Name==TEXT("HostOnline")){Online->Host();return;}
        if(Name==TEXT("JoinOnline")){Online->AskAddress();return;}
    }
    if(Game->Stage==ECircuitStage::Results){
        if(Name==TEXT("ResultReplay")) Game->OpenDistrict(Game->Venue,true);
        else if(Name==TEXT("ResultDistricts")) Game->OpenDistrict(Game->Venue,false);
        else if(Name==TEXT("ResultQuit")) Driver->ExitToDesktop();
        return;
    }
    const bool Menu=Game->Stage==ECircuitStage::Selection;
    if (Menu) {
        for(int32 I=0;I<CircuitLivery::Count;++I)
            if(Name==LiveryButton(I)){Game->SetSelectedLivery(I);return;}
        if(Name==TEXT("Practice") || Name==TEXT("Deploy"))
            if(auto* Audio=GetWorld()->GetSubsystem<UCircuitSoundscape>()) Audio->Panel(true);
        for(int I=0;I<3;++I) if(Name==FName(*FString::Printf(TEXT("Format_%d"),I))){Game->Format=ECircuitFormat(I);return;}
        if(Game->Format==ECircuitFormat::Solo)
            for(int32 I=0;I<3;++I) if(Name==BotDifficultyButton(I)){Game->SetBotDifficulty(ECircuitBotDifficulty(I));return;}
        for (int32 I=0; I<Game->VenueCount(); ++I) if (Name==DistrictButton(I)) { Game->PickVenue(I); return; }
        if (Name==TEXT("RollDistrict")) { Game->RollVenue(); return; }
        if (Name==TEXT("ClearPin")) { Game->Waypoint=INDEX_NONE; return; }
        if (Name==TEXT("Practice")) { ACircuitPractice::Open(*Game); return; }
        if (Name==TEXT("Deploy")) { Game->FinishRoll(); Game->OpenDistrict(Game->SelectedVenue,true); return; }
        if (Name==TEXT("Options")) { Driver->TogglePauseMenu(); return; }
    }
    if (Menu || Game->ShowAtlas) {
        const auto& Sites=Menu ? Game->PreviewSites(Game->SelectedVenue) : Game->Sites;
        for (int32 I=0; I<Sites.Num(); ++I)
            if (Name==MapButton(I)) { Game->PickWaypoint(I); return; }
    }
}
