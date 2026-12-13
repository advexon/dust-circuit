#include "CircuitHUD.h"
#include "CircuitInterface.h"
#include "CircuitRoyale.h"
#include "CircuitPractice.h"
#include "CircuitSoundscape.h"
#include "CircuitShowroom.h"
#include "CircuitLivery.h"
#include "Engine/TextureRenderTarget2D.h"
#include "GameFramework/GameUserSettings.h"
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
    const FLinearColor Stage=Color(0x0a1014),Steel=Color(0x1a252b),Dim=Color(0xb1c3c9),Hairline=Color(0x3b494f);
    const auto Hover=[&](FName Id){return Interactive && HitBoxesOver.Contains(Id);};
    auto Keycap=[&](const FString& Key,float Right,float Top,bool Bright=false){
        const float Width=FMath::Max(20.f,10.f+Key.Len()*8.f);
        Box(Right-Width,Top,Width,20,Bright?Color(0x202628):Hairline);
        if(!Bright) Box(Right-Width+1,Top+1,Width-2,18,Stage);
        Text(Key,Right-Width*.5f,Top+2,13,Bright?Paper:Muted,TEXT("Bold"),.5f);
    };

    Box(0,0,W,H,Stage);
    const float RailTop=Y+520;
    Cover(VenueArt[Selected],0,0,W,RailTop);
    // Keep a strip of each district's sky behind the title. Settle to opaque
    // charcoal at the controls, independent of snow, forest or desert art.
    DrawScrim({0,0},{W,Y+289},S,Color(0x0a1014,.18f),Stage);
    Box(0,Y+289,W,RailTop-Y-289,Stage);
    DrawScrim({0,0},{X+272,Y+289},S,Color(0x070d13,.33f),Color(0x0a1014,.86f),true);
    Box(X+272,0,596,Y+289,Stage);
    DrawScrim({X+868,0},{W-X-868,Y+289},S,Stage,Color(0x0a1014,.6f),true);

    // Keep all non-match destinations on the top rail, separate from deployment.
    Box(0,0,W,Y+64,Color(0x0a1014,.98f));
    Box(0,Y+63,W,1,Hairline);
    DrawScrim({X,Y+63},{239,1.5f},S,Amber,Color(0xffbd56,0),true);
    for(int I=0;I<3;++I) DrawLine((X+3+I*8)*S,(Y+44)*S,(X+14+I*8)*S,(Y+20)*S,Amber,4*S);
    Text(TEXT("DUST CIRCUIT"),X+42,Y+13,32,Paper,TEXT("Bold Italic"));
    if(const auto* Session=GetGameInstance<UCircuitSession>()){
        const auto& Record=Session->DriverRecords[int32(Game.Format)];
        if(Record.Finishes>0){
            Box(X+265,Y+14,1,36,Hairline);
            Text(FString(Game.FormatName(Game.Format)).ToUpper()+TEXT(" RECORD"),X+286,Y+13,13,Dim,TEXT("Bold"));
            Text(FString::Printf(TEXT("Finishes  %d    Wins  %d    Best  %d"),Record.Finishes,Record.Wins,Record.BestEliminations),X+286,Y+31,15,Paper);
        }
    }
    auto TopLink=[&](FName Id,const TCHAR* Label,const TCHAR* Key,float Left,float Width){
        const bool Focused=Hover(Id);
        if(Focused){
            Box(Left,Y+6,Width,57,Steel);
            Box(Left,Y+61,Width,2,Amber);
        }
        Text(Label,Left+12,Y+22,17,Focused?Amber:Paper,TEXT("Bold"));
        Keycap(Key,Left+Width-10,Y+22);
        Hit(Id,Left,Y+6,Width,57);
    };
    TopLink(TEXT("Practice"),TEXT("Driving school"),Pad?TEXT("LB"):TEXT("K"),X+601,175);
    Box(X+781,Y+21,1,22,Hairline);
    TopLink(TEXT("HostOnline"),TEXT("Host game"),TEXT("H"),X+788,131);
    TopLink(TEXT("JoinOnline"),TEXT("Join game"),TEXT("J"),X+925,127);
    Box(X+1059,Y+21,1,22,Hairline);
    TopLink(TEXT("Options"),TEXT("Options"),Pad?TEXT("Menu"):TEXT("ESC"),X+1066,126);

    const auto* Settings=GEngine?GEngine->GetGameUserSettings():nullptr;
    const bool LiveStudio=!Settings || Settings->GetOverallScalabilityLevel()>=2 || ACircuitShowroom::Baking();
    if(!Showroom && LiveStudio && FApp::CanEverRender()){
        FActorSpawnParameters Params;
        Params.Owner=this;
        Params.ObjectFlags|=RF_Transient;
        Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        Showroom=GetWorld()->SpawnActor<ACircuitShowroom>(FVector(400000,330000,-150000),FRotator::ZeroRotator,Params);
    }
    const double Now=FPlatformTime::Seconds();
    const int32 Livery=Game.GetSelectedLivery();
    UTexture* Portrait=GaragePlates[Livery].Get();
    const auto* Online=Cast<ACircuitOnlineDriver>(PlayerOwner);
    const bool CanInspect=Interactive && !(Online && Online->JoinOpen());
    if(LiveStudio && Showroom){
        const FBox2D Bounds(FVector2D(X+320,Y+76)*S,FVector2D(X+828,Y+410)*S);
        Showroom->Inspect(*PlayerOwner,Bounds,Now,CanInspect);
        if(auto* LivePortrait=Showroom->Portrait(Now,!Interactive,Livery)) Portrait=LivePortrait;
    }
    // Feather only the studio margins. The chassis and its contact shadow stay at full contrast.
    if(Portrait){
        const float Left=X+255,Top=Y+66,Width=632,Height=Width*528/960;
        const auto Clear=Color(0x0a1014,0);
        DrawTexture(Portrait,Left*S,Top*S,Width*S,Height*S,0,0,1,1,FLinearColor::White,BLEND_Opaque);
        DrawScrim({Left,Top},{91,Height},S,Stage,Clear,true);
        DrawScrim({Left+Width-85,Top},{85,Height},S,Clear,Stage,true);
        DrawScrim({Left,Top},{Width,45},S,Stage,Clear);
        DrawScrim({Left,Top+Height-42},{Width,42},S,Clear,Stage);
    }
    if(CanInspect && LiveStudio && Showroom && Showroom->IsShowingLivery(Livery))
        DrawLabel(Pad?TEXT("Right stick to rotate"):TEXT("Drag to rotate"),{X+316,Y+86},14,S,Muted,TEXT("Regular"),0,true);
    const float StripX=X+316,StripY=Y+435;
    Box(StripX,Y+421,514,1,Hairline);
    Text(TEXT("LIVERY"),StripX,StripY,14,Dim,TEXT("Bold"));
    Text(CircuitLivery::Name(Livery),StripX,StripY+17,24,Paper,TEXT("Bold Italic"));
    const FLinearColor Stripe[]={Color(0xdce4ef),Color(0xffedc8),Color(0x12426b),Color(0x183960),Color(0xd1ff39)};
    static_assert(UE_ARRAY_COUNT(Stripe)==CircuitLivery::Count);
    for(int32 I=0;I<CircuitLivery::Count;++I){
        const FName Id=LiveryButton(I);
        const float L=StripX+154+I*57.f,T=StripY+3;
        const bool Equipped=I==Livery;
        Box(L,T,51,38,Equipped?Amber:Hover(Id)?Paper:Hairline);
        Box(L+2,T+2,47,34,Stage);
        Box(L+4,T+4,43,30,CircuitLivery::Swatch(I));
        DrawLine((L+24)*S,(T+33)*S,(L+38)*S,(T+5)*S,Stripe[I],5*S);
        DrawLine((L+30)*S,(T+33)*S,(L+44)*S,(T+5)*S,Stripe[I],1.5f*S);
        DrawScrim({L+4,T+4},{43,12},S,Color(0xffffff,.24f),Color(0xffffff,0));
        DrawScrim({L+4,T+16},{43,18},S,Color(0x030709,0),Color(0x030709,.37f));
        if(Equipped){
            Box(L+4,T+4,17,16,Stage);
            DrawLine((L+7)*S,(T+11)*S,(L+11)*S,(T+15)*S,Paper,2*S);
            DrawLine((L+11)*S,(T+15)*S,(L+17)*S,(T+8)*S,Paper,2*S);
        }
        Hit(Id,L-1,T-3,53,44);
    }
    Keycap(Pad?TEXT("X"):TEXT("C"),StripX+471,StripY+12);
    Text(TEXT("Cycle"),StripX+514,StripY+14,14,Muted,TEXT("Regular"),1);
    const int32 ChoiceCode=((Selected*3+int32(Game.Format))*3+int32(Game.GetSelectedBotDifficulty()))*CircuitLivery::Count+Livery;
    if(auto* Audio=GetWorld()->GetSubsystem<UCircuitSoundscape>()){
        Audio->SetDistrict(Selected);
        if(PreviousBriefingChoice!=INDEX_NONE && PreviousBriefingChoice!=ChoiceCode) Audio->Panel(false);
    }
    PreviousBriefingChoice=ChoiceCode;
    FString Head,Tail;
    FString(Game.VenueName(Selected)).Split(TEXT(" "),&Head,&Tail);
    Box(X,Y+84,24,2,Amber);
    Text(FString::Printf(TEXT("DISTRICT  %02d  /  %02d"),Selected+1,Game.VenueCount()),X+33,Y+77,13,Amber,TEXT("Bold"));
    Text(Head.ToUpper(),X-2,Y+93,40,Paper,TEXT("Bold Italic"));
    Text(Tail.ToUpper(),X-2,Y+131,40,Paper,TEXT("Bold Italic"));
    FString Caption=Game.VenueDescription(Selected);
    int32 LastSpace=INDEX_NONE;
    if(Caption.Len()>31 && Caption.Left(32).FindLastChar(' ',LastSpace)){
        Text(Caption.Left(LastSpace),X,Y+175,16,Paper);
        Text(Caption.Mid(LastSpace+1),X,Y+195,16,Paper);
    } else Text(Caption,X,Y+175,16,Paper);

    constexpr float SetupWidth=276;
    auto Choice=[&](FName Id,const TCHAR* Label,int Index,float Top,bool Active){
        const float Left=X+Index*93.f;
        const bool Focus=Hover(Id);
        Box(Left,Top,90,37,Active?Color(0x393127):Focus?Hairline:Steel);
        if(Active || Focus) Box(Left,Top+34,90,3,Active?Amber:Paper);
        Text(Label,Left+45,Top+7,18,Active?Amber:Paper,TEXT("Bold"),.5f);
        Hit(Id,Left,Top,90,37);
    };
    Text(TEXT("MATCH FORMAT"),X,Y+226,14,Dim,TEXT("Bold"));
    Keycap(Pad?TEXT("Y"):TEXT("T"),X+SetupWidth,Y+223);
    const TCHAR* Modes[]={TEXT("Solo"),TEXT("Duos"),TEXT("5 vs 5")};
    for(int I=0;I<3;++I){
        const FName Id(*FString::Printf(TEXT("Format_%d"),I));
        Choice(Id,Modes[I],I,Y+250,I==int32(Game.Format));
    }
    Text(Game.TeamSize()==1?TEXT("10 drivers   /   Last buggy wins"):Game.TeamSize()==2?
        TEXT("5 pairs   /   Last team wins"):TEXT("2 teams of 5   /   Last team wins"),X,Y+293,15,Muted);

    if(Game.Format==ECircuitFormat::Solo){
        const auto Difficulty=Game.GetSelectedBotDifficulty();
        Text(TEXT("BOT DIFFICULTY"),X,Y+327,14,Dim,TEXT("Bold"));
        Keycap(Pad?TEXT("RB"):TEXT("F"),X+SetupWidth,Y+324);
        for(int32 I=0;I<3;++I){
            const auto Level=ECircuitBotDifficulty(I);
            Choice(BotDifficultyButton(I),Game.BotDifficultyName(Level),I,Y+351,Level==Difficulty);
        }
        const TCHAR* Description=Difficulty==ECircuitBotDifficulty::Easy?TEXT("Slower reactions and shorter range"):
            Difficulty==ECircuitBotDifficulty::Hard?TEXT("Fast reactions and pursuit cutoffs"):TEXT("Balanced pursuit and reaction time");
        Text(Description,X,Y+394,15,Muted);
    }else{
        Text(TEXT("SQUAD RALLY"),X,Y+327,14,Dim,TEXT("Bold"));
        Text(Pad?TEXT("D-pad down  /  Call squad"):TEXT("G  /  Call squad"),X,Y+352,21,Mint,TEXT("Bold"));
        Text(TEXT("Call your squad to a pin after deployment."),X,Y+387,14,Muted);
    }
    const bool LaunchHover=Hover(TEXT("Deploy"));
    DrawScrim({X,Y+433},{SetupWidth,58},S,LaunchHover?Paper:Color(0xffcd75),LaunchHover?Color(0xffdfa1):Color(0xf1a63e),true);
    Box(X,Y+433,SetupWidth,1,Color(0xffe6b4,.8f));
    Box(X,Y+489,SetupWidth,2,Color(0x814512,.54f));
    const FString DeployCaption=FString::Printf(TEXT("Deploy %s"),Game.FormatName(Game.Format));
    Text(DeployCaption.ToUpper(),X+15,Y+446,26,Stage,TEXT("Bold Italic"));
    Keycap(Pad?TEXT("A"):TEXT("ENTER"),X+SetupWidth-15,Y+452,true);
    Hit(TEXT("Deploy"),X,Y+433,SetupWidth,58);

    constexpr float Side=322;
    const float MapX=X+1192-Side,MapY=Y+115;
    Text(TEXT("DISTRICT MAP"),MapX,Y+84,15,Paper,TEXT("Bold"));
    const float Width=Game.ChartWidth(Selected);
    const FString Extent=Width>=100000?FString::Printf(TEXT("%.0f × %.0f km"),Width/100000,Width/100000):FString::Printf(TEXT("%.0f × %.0f m"),Width/100,Width/100);
    Text(Extent,MapX+Side,Y+84,15,Muted,TEXT("Regular"),1);
    Box(MapX-1,MapY-1,Side+2,Side+2,Hairline);
    if(Atlases[Selected]) DrawTexture(Atlases[Selected],MapX*S,MapY*S,Side*S,Side*S,0,0,1,1,FLinearColor::White,BLEND_Opaque);
    // Survey marks are outside the map art, so they never cover a junction or label.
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
    Box(MapX+Side-51,MapY+Side-9,Side/8,2,Paper);
    Text(FString::Printf(TEXT("%.0f m"),Width/800),MapX+Side-31,MapY+Side-24,12,Paper,TEXT("Bold"),.5f);
    Text(TEXT("WAYPOINT"),MapX,Y+450,13,Dim,TEXT("Bold"));
    if(Pinned) DrawFlag({MapX+2,Y+484},S,Ice);
    const TCHAR* PinHint=Pad?TEXT("In a match, press View then A to pin"):TEXT("Click a landmark or press P to pin it");
    Text(Pinned?Sites[Game.Waypoint].Name:PinHint,MapX+(Pinned?20:0),Y+468,17,Pinned?Ice:Paper);
    if(Pinned && !Pad) PanelButton(TEXT("ClearPin"),TEXT("Clear"),TEXT("X"),{MapX+Side-94,Y+455},{94,33},S,false,Interactive);

    if(const auto* Session=GetGameInstance<UCircuitSession>();Session && !Session->Message.IsEmpty()){
        Box(X+279,Y+68,582,30,Steel);
        Text(Session->Message.Left(68),X+570,Y+74,15,Amber,TEXT("Bold"),.5f);
    }

    DrawScrim({0,RailTop-8},{W,H-RailTop+8},S,Color(0x142026),Color(0x080d10));
    Box(0,RailTop-8,W,1,Hairline);
    Text(TEXT("DISTRICTS"),X,RailTop+7,16,Paper,TEXT("Bold"));
    Text(Pad?TEXT("D-pad    Select district"):TEXT("1–8    Select district"),X+1192,RailTop+8,15,Muted,TEXT("Regular"),1);
    if(Selected==6) Text(TEXT("Race Track by Ville Seppanen"),X+596,RailTop+8,14,Muted,TEXT("Regular"),.5f);
    else if(Selected==7) Text(TEXT("Small Race Track by Lucian Pavel"),X+596,RailTop+8,14,Muted,TEXT("Regular"),.5f);
    else if(Selected>=4) Text(TEXT("Terrain by ambientCG"),X+596,RailTop+8,14,Muted,TEXT("Regular"),.5f);

    constexpr float CardW=142,CardH=143,Gap=8;
    for(int I=0;I<Game.VenueCount();++I){
        const float T=RailTop+36,L=X+I*(CardW+Gap);
        const FName Id=DistrictButton(I);
        const bool Active=I==Selected,Focus=Hover(Id);
        const float Border=Active?2:1;
        Box(L,T,CardW,CardH,Active?Amber:Focus?Paper:Hairline);
        Cover(VenueArt[I],L+Border,T+Border,CardW-2*Border,CardH-2*Border);
        DrawScrim({L+Border,T+Border},{CardW-2*Border,CardH-2*Border},S,
            Color(0x0a1117,Active||Focus?.0f:.09f),Color(0x0a1117,.44f));
        DrawScrim({L+Border,T+50},{CardW-2*Border,CardH-50-Border},S,Color(0x080e12,0),Color(0x080e12,.98f));
        Box(L+9,T+9,26,21,Active?Amber:Color(0x071118,.86f));
        Text(FString::Printf(TEXT("%02d"),I+1),L+22,T+11,14,Active?Stage:Paper,TEXT("Bold"),.5f);
        FString First,Second;
        FString(Game.VenueName(I)).Split(TEXT(" "),&First,&Second);
        Text(First,L+11,T+86,21,Paper,TEXT("Bold"));
        Text(Second,L+11,T+108,21,Paper,TEXT("Bold"));
        if(Active) Box(L,T+CardH-4,CardW,4,Amber);
        Hit(Id,L,T,CardW,CardH);
    }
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
    if(!Driver->IsPaused() && HandleReplayClick(Name)) return;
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
    if (Driver->IsPaused()) {
        if (Driver->HandleOptionClick(Name)) return;
        if (Name==TEXT("Resume")) Driver->TogglePauseMenu();
        else if (Name==TEXT("Quality")) Driver->CycleQuality();
        else if (Name==TEXT("Districts")) Driver->PauseDistricts();
        else if (Name==TEXT("Quit")) Driver->ExitToDesktop();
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
        for (int32 I=0; I<Game->VenueCount(); ++I) if (Name==DistrictButton(I)) { Game->SelectVenue(I); return; }
        if (Name==TEXT("ClearPin")) { Game->Waypoint=INDEX_NONE; return; }
        if (Name==TEXT("Practice")) { ACircuitPractice::Open(*Game); return; }
        if (Name==TEXT("Deploy")) { Game->OpenDistrict(Game->SelectedVenue,true); return; }
        if (Name==TEXT("Options")) { Driver->TogglePauseMenu(); return; }
    }
    if (Menu || Game->ShowAtlas) {
        const auto& Sites=Menu ? Game->PreviewSites(Game->SelectedVenue) : Game->Sites;
        for (int32 I=0; I<Sites.Num(); ++I)
            if (Name==MapButton(I)) { Game->Waypoint=Game->Waypoint==I ? INDEX_NONE : I; return; }
    }
}
