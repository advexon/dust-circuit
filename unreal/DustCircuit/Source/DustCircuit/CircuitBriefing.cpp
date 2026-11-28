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

    Box(0,0,W,H,Carbon);
    const float Horizon=Y+534;
    Cover(VenueArt[Selected],0,0,W,Horizon);
    DrawScrim({0,0},{W*.72f,Horizon},S,Color(0x071012,.81f),Color(0x071012,0),true);
    DrawScrim({0,Y+180},{W,354},S,Color(0x080e10,0),Color(0x080e10,.94f));
    Box(0,0,W,Y+68,Color(0x101819,.94f));
    Box(0,Y+67,W,1,Rail);
    for(int I=0;I<3;++I) DrawLine((X+3+I*8)*S,(Y+45)*S,(X+14+I*8)*S,(Y+21)*S,Amber,4*S);
    Text(TEXT("DUST CIRCUIT"),X+42,Y+14,34,Paper,TEXT("Bold Italic"));
    if(const auto* Session=GetGameInstance<UCircuitSession>()) {
        const auto& Record=Session->DriverRecords[int32(Game.Format)];
        if(Record.Finishes>0){
            Text(FString(Game.FormatName(Game.Format)).ToUpper()+TEXT("  /  DRIVER RECORD"),X+330,Y+13,13,Muted,TEXT("Bold"));
            Text(FString::Printf(TEXT("%d finishes     %d wins     Best %d elims"),Record.Finishes,Record.Wins,Record.BestEliminations),X+330,Y+32,16,Paper);
        }
    }
    PanelButton(TEXT("HostOnline"),TEXT("Host game"),TEXT("H"),{X+700,Y+14},{147,40},S,false,Interactive);
    PanelButton(TEXT("JoinOnline"),TEXT("Join game"),TEXT("J"),{X+855,Y+14},{147,40},S,false,Interactive);
    PanelButton(TEXT("Options"),TEXT("Options"),TEXT("ESC"),{X+1020,Y+14},{172,40},S,false,Interactive);

    const auto* PlayerDriver=Cast<ACircuitDriver>(PlayerOwner);
    const bool Pad=PlayerDriver && PlayerDriver->UsingGamepad();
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
    if(LiveStudio && Showroom)
        if(auto* LivePortrait=Showroom->Portrait(Now,!Interactive,Livery)) Portrait=LivePortrait;
    if(Portrait){
        const float Left=X+338,Top=Y+82,Width=459,Height=252;
        DrawTexture(Portrait,Left*S,Top*S,Width*S,Height*S,0,0,1,1,FLinearColor::White,BLEND_Opaque);
    }
    const float StripX=X+338,StripY=Y+333;
    Box(StripX,StripY,459,31,Carbon);
    Text(TEXT("LIVERY"),StripX+9,StripY+8,13,Muted,TEXT("Bold"));
    Text(CircuitLivery::Name(Livery),StripX+64,StripY+4,19,Paper,TEXT("Bold"));
    for(int32 I=0;I<CircuitLivery::Count;++I){
        const FName Id=LiveryButton(I);
        const float L=StripX+178+I*35.f;
        const bool Equipped=I==Livery;
        Box(L,StripY+4,31,23,Equipped?Paper:HitBoxesOver.Contains(Id)?Amber:Rail);
        Box(L+2,StripY+6,27,19,Carbon);
        Box(L+4,StripY+8,23,15,CircuitLivery::Swatch(I));
        if(Equipped){
            DrawLine((L+10)*S,(StripY+15)*S,(L+14)*S,(StripY+19)*S,Carbon,4*S);
            DrawLine((L+14)*S,(StripY+19)*S,(L+21)*S,(StripY+11)*S,Carbon,4*S);
            DrawLine((L+10)*S,(StripY+15)*S,(L+14)*S,(StripY+19)*S,Paper,1.8f*S);
            DrawLine((L+14)*S,(StripY+19)*S,(L+21)*S,(StripY+11)*S,Paper,1.8f*S);
        }
        Hit(Id,L-1,StripY,33,31);
    }
    Text(Pad?TEXT("X  Cycle"):TEXT("C  Cycle"),StripX+448,StripY+7,15,Muted,TEXT("Bold"),1);
    const int32 ChoiceCode=((Selected*3+int32(Game.Format))*3+int32(Game.GetSelectedBotDifficulty()))*CircuitLivery::Count+Livery;
    if(auto* Audio=GetWorld()->GetSubsystem<UCircuitSoundscape>()){
        Audio->SetDistrict(Selected);
        if(PreviousBriefingChoice!=INDEX_NONE && PreviousBriefingChoice!=ChoiceCode) Audio->Panel(false);
    }
    PreviousBriefingChoice=ChoiceCode;
    DrawScrim({X-24,Y+82},{360,273},S,Color(0x091315,.89f),Color(0x091315,.58f),true);
    Text(TEXT("SELECTED DISTRICT"),X+4,Y+115,15,Amber,TEXT("Bold"));
    FString Head,Tail,Name=Game.VenueName(Selected);
    if(!Name.Split(TEXT(" "),&Head,&Tail)){Head=Name;Tail.Reset();}
    Text(Head.ToUpper(),X+1,Y+148,49,Paper,TEXT("Bold Italic"));
    if(!Tail.IsEmpty()) Text(Tail.ToUpper(),X+1,Y+200,49,Paper,TEXT("Bold Italic"));
    FString Caption=Game.VenueDescription(Selected),Line1,Line2;
    int32 LastSpace=INDEX_NONE;
    if(Caption.Len()>31 && Caption.Left(32).FindLastChar(' ',LastSpace)){
        Line1=Caption.Left(LastSpace);Line2=Caption.Mid(LastSpace+1);
    }else Line1=Caption;
    Text(Line1,X+4,Y+272,20,Paper);
    if(!Line2.IsEmpty())Text(Line2,X+4,Y+297,20,Paper);
    if(Selected==6) Text(TEXT("Race Track by Ville Seppanen"),X+2,Y+339,15,Muted);
    else if(Selected==7) Text(TEXT("Small Race Track by Lucian Pavel"),X+2,Y+339,15,Muted);
    else if(Selected>=4) Text(TEXT("Terrain by ambientCG"),X+2,Y+339,15,Muted);
    if(const auto* Session=GetGameInstance<UCircuitSession>();Session && !Session->Message.IsEmpty()){
        Box(X,Y+82,760,30,Panel);
        Text(Session->Message.Left(90),X+10,Y+87,15,Amber);
    }
    auto Choice=[&](FName Id,const TCHAR* Label,float L,bool Active,FLinearColor SelectedColor){
        Box(L,Y+393,96,37,Active?SelectedColor:(HitBoxesOver.Contains(Id)?Rail:Panel));
        Text(Label,L+48,Y+400,20,Active?Carbon:Paper,TEXT("Bold"),.5f);
        Hit(Id,L,Y+393,96,37);
    };
    Text(TEXT("MATCH FORMAT"),X,Y+369,15,Muted,TEXT("Bold"));
    Text(Pad?TEXT("Y  Cycle"):TEXT("T  Cycle"),X+296,Y+369,15,Muted,TEXT("Regular"),1);
    const TCHAR* Modes[]={TEXT("Solo"),TEXT("Duos"),TEXT("5 vs 5")};
    for(int I=0;I<3;++I){
        const FName Id(*FString::Printf(TEXT("Format_%d"),I));
        Choice(Id,Modes[I],X+I*100,I==int32(Game.Format),Paper);
    }
    Text(Game.TeamSize()==1?TEXT("10 drivers  /  Last buggy wins"):Game.TeamSize()==2?
        TEXT("5 teams of 2  /  Last team wins"):TEXT("2 teams of 5  /  Last team wins"),X,Y+433,16,Paper);
    if(Game.Format==ECircuitFormat::Solo){
        const float OptionsX=X+338;
        const auto Difficulty=Game.GetSelectedBotDifficulty();
        Text(TEXT("BOT DIFFICULTY"),OptionsX,Y+369,15,Muted,TEXT("Bold"));
        Text(Pad?TEXT("RB  Cycle"):TEXT("F  Cycle"),OptionsX+296,Y+369,15,Muted,TEXT("Regular"),1);
        for(int32 I=0;I<3;++I){
            const auto Level=ECircuitBotDifficulty(I);
            Choice(BotDifficultyButton(I),Game.BotDifficultyName(Level),OptionsX+I*100,Level==Difficulty,Mint);
        }
        const TCHAR* Description=Difficulty==ECircuitBotDifficulty::Easy?TEXT("Slower reactions and shorter firing range"):
            Difficulty==ECircuitBotDifficulty::Hard?TEXT("Reacts quickly and cuts off moving rivals"):TEXT("Balanced pursuit and reaction time");
        Text(Description,OptionsX,Y+433,16,Paper);
    }else{
        const float RallyX=X+338;
        Text(TEXT("SQUAD RALLY"),RallyX,Y+369,15,Muted,TEXT("Bold"));
        Text(Pad?TEXT("D-pad down  /  Call squad"):TEXT("G  /  Call squad"),RallyX,Y+399,21,Mint,TEXT("Bold"));
        Text(TEXT("Pin a landmark to choose where to regroup."),RallyX,Y+433,16,Paper);
    }
    const FString DeployCaption=FString::Printf(TEXT("Deploy %s"),Game.FormatName(Game.Format));
    PanelButton(TEXT("Deploy"),DeployCaption,Pad?TEXT("A"):TEXT("ENTER"),{X,Y+463},{296,52},S,true,Interactive);
    PanelButton(TEXT("Practice"),TEXT("Driving school"),Pad?TEXT("LB"):TEXT("K"),{X+338,Y+463},{459,52},S,false,Interactive);
    Text(TEXT("Handling and weapons practice"),X+491,Y+482,15,Muted);

    constexpr float ChartW=370,Side=328;
    const float RX=X+822,MapX=RX+(ChartW-Side)*.5f,MapY=Y+124;
    Box(RX,Y+82,ChartW,431,Panel);
    Text(TEXT("DISTRICT MAP"),RX+16,Y+95,17,Paper,TEXT("Bold"));
    const float Width=Game.ChartWidth(Selected);
    const FString Extent=Width>=100000?FString::Printf(TEXT("%.0f × %.0f km"),Width/100000,Width/100000):FString::Printf(TEXT("%.0f × %.0f m"),Width/100,Width/100);
    Text(Extent,RX+ChartW-16,Y+96,15,Muted,TEXT("Regular"),1);
    if(Atlases[Selected]) DrawTexture(Atlases[Selected],MapX*S,MapY*S,Side*S,Side*S,0,0,1,1,FLinearColor::White,BLEND_Opaque);
    for(int I=0;I<Sites.Num();++I){
        const FVector World=Sites[I].Position;
        DrawLandmark({MapX+Side*(.5+World.Y/Width),MapY+Side*(.5-World.X/Width)},Sites[I].Name,I,Game.Waypoint==I,S);
    }
    Box(MapX+3,MapY+3,20,20,Carbon);
    Text(TEXT("N"),MapX+13,MapY+4,15,Paper,TEXT("Bold"),.5f);
    Box(MapX+Side-54,MapY+Side-24,51,21,Carbon);
    Box(MapX+Side-49,MapY+Side-7,Side/8,2,Paper);
    Text(FString::Printf(TEXT("%.0f m"),Width/800),MapX+Side-29,MapY+Side-22,12,Paper,TEXT("Bold"),.5f);
    Text(TEXT("WAYPOINT"),RX+17,Y+461,13,Muted,TEXT("Bold"));
    if(Pinned) DrawFlag({RX+19,Y+496},S,Ice);
    Text(Pinned?Sites[Game.Waypoint].Name:TEXT("Click a landmark to pin it"),RX+(Pinned?37:17),Y+479,18,Pinned?Ice:Paper);
    if(Pinned) PanelButton(TEXT("ClearPin"),TEXT("Clear"),TEXT("X"),{RX+264,Y+466},{94,33},S,false,Interactive);

    Box(0,Horizon,W,H-Horizon,Carbon);
    Text(TEXT("DISTRICTS"),X,Y+549,17,Muted,TEXT("Bold"));
    Text(TEXT("1–8   Select district"),X+1192,Y+550,15,Muted,TEXT("Regular"),1);
    constexpr float CardW=289,CardH=58,Gap=12;
    for(int I=0;I<Game.VenueCount();++I){
        const float T=Y+577+(I/4)*(CardH+7);
        const float L=X+(I%4)*(CardW+Gap);
        const bool Active=I==Selected,Hover=HitBoxesOver.Contains(DistrictButton(I));
        Box(L,T,CardW,CardH,Active?Amber:Hover?Paper:Rail);
        const float Border=Active?3:1;
        Cover(VenueArt[I],L+Border,T+Border,CardW-2*Border,CardH-2*Border);
        DrawScrim({L+Border,T+Border},{CardW-2*Border,CardH-2*Border},S,
            Color(0x0a1112,Active||Hover?.03f:.25f),Color(0x0a1112,.90f));
        Box(L+11,T+20,25,23,Active?Amber:Carbon);
        Text(FString::FromInt(I+1),L+23.5f,T+21,18,Active?Carbon:Paper,TEXT("Bold"),.5f);
        Text(Game.VenueName(I),L+44,T+16,24,Paper,TEXT("Bold"));
        Hit(DistrictButton(I),L,T,CardW,CardH);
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
