#include "ETCommandUI.h"
#include "ETGamepad.h"
#include "ETCityWorks.h"
#include "ETRoadWatch.h"
#include "ETConquest.h"
#include "ETCampaignField.h"
#include "ETGame.h"
#include "ETRing.h"
#include "ETWake.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"

namespace
{
    using namespace ETConquest;
    const FLinearColor Paper(.92f,.88f,.75f), Dim(.64f,.70f,.63f), Green(.48f,.87f,.65f), Amber(1.f,.70f,.34f);
    const FLinearColor Back(.022f,.038f,.034f), Board(.041f,.064f,.055f), Track(.22f,.31f,.26f), Locked(.46f,.49f,.44f);

    bool ValidCity(int Id){return Id>=0&&Id<Sites;}
    FString Clock(float Seconds){
        const int Time=FMath::Max(0,FMath::CeilToInt(Seconds));
        return FString::Printf(TEXT("%d:%02d"),Time/60,Time%60);
    }
    const TCHAR* Opposition(int Count){
        if(Count<=2)return TEXT("Light resistance");
        if(Count<=5)return TEXT("Moderate resistance");
        if(Count<=8)return TEXT("Heavy resistance");
        return TEXT("Fortified city");
    }
    int CountGroup(const UETSave& S,int First,int End){
        int Count=0;
        for(int I=First;I<End;++I)if(Held(S,I))++Count;
        return Count;
    }
    const TCHAR* Phase(const UETSave& S){
        if(!S.Conquest.Active)return TEXT("Shelter 09 dispatch");
        if(S.Conquest.Won)return TEXT("The world reclaimed");
        if(CountGroup(S,0,8)<8)return TEXT("Secure the West Ring");
        if(CountGroup(S,8,16)<8)return TEXT("Secure the East Ring");
        if(!Held(S,WestCenter)||!Held(S,EastCenter))return TEXT("Take the two inner cities");
        return TEXT("Take the Apex");
    }
    const TCHAR* StateLabel(const UETSave& S,int Id){
        if(!S.Conquest.Active)return TEXT("Waiting for Shelter 09");
        if(Held(S,Id))return TEXT("Human city");
        if(S.Conquest.MarchTo==Id)return S.Conquest.MarchLeft>0?TEXT("Squad approaching"):TEXT("Under assault");
        return Available(S,Id)?TEXT("Open to attack"):TEXT("Route locked");
    }
    int LocalCity(const AETCharacter& P){
        return P.World->InCity(P.GetActorLocation())?Site(ETNav::District(FVector2D(P.GetActorLocation()))):INDEX_NONE;
    }
    int UnassignedCity(const UETSave& S){
        for(int Id=Sites-1;Id>=0;--Id)if(Held(S,Id)&&ETCityWorks::At(S,Id).Role==EETCityWork::Unassigned)return Id;
        return INDEX_NONE;
    }
    FString Detail(const AETCharacter& P,int Id){
        const auto& S=*P.World->State;
        if(!S.Conquest.Active)return TEXT("The two volunteers leave Shelter 09 after Mara lands.");
        if(Held(S,Id))return FString::Printf(TEXT("%d soldiers ready. Regular recruit in %s. Specialization: %s."),ReservesAt(S,Id),*Clock(CityRecruitLeft(S,Id)),ETCityWorks::Job(ETCityWorks::At(S,Id).Role).Name);
        if(Id==Apex&&Available(S,Id))return FString::Printf(TEXT("%d defenders left. Reinforce the column or join it on foot. Every street you clear stays clear."),P.World->TownRemaining(Cell(Id)));
        if(Available(S,Id)){
            const int Left=P.World->TownRemaining(Cell(Id));
            return FString::Printf(TEXT("%s. %d zombies left. Help the soldiers in the streets or wear the defenders down over several assaults."),Opposition(Left),Left);
        }
        if(Id==Apex)return TEXT("Secure both inner cities to open the road to the Apex.");
        if(Id>=WestCenter)return TEXT("Secure all sixteen rail stops to reach the inner cities.");
        if(Id>=8&&CountGroup(S,0,8)<8)return TEXT("Complete the West Ring to open the East Ring.");
        return TEXT("Take a neighboring station on this ring to open the route.");
    }
    void Radio(AETCharacter& P,const FString& Words){
        P.World->StopDialogue();P.World->QueueWords(TEXT("Dispatch"),Words);
    }
    int NextSite(const UETSave& S){
        const int Next=Target(S);return ValidCity(Next)?Next:(S.Conquest.Won?Apex:0);
    }
    void PlayVictory(AETCharacter& P){
        P.OpenPanel(TEXT("rail-victory"),TEXT("The Apex is ours"),TEXT(""));
    }
    int LocalFight(const AETCharacter& P){
        const FVector Here=P.GetActorLocation();
        if(!P.World->InCity(Here))return INDEX_NONE;
        const int Id=Site(ETNav::District(FVector2D(Here)));
        return ValidCity(Id)&&Available(*P.World->State,Id)&&!Held(*P.World->State,Id)?Id:INDEX_NONE;
    }
}
void ETCommandUI::Open(AETCharacter& P)
{
    if(!P.World||!P.World->State)return;
    if(P.Panel==TEXT("map"))P.CloseMapInput();
    else if(!P.Panel.IsEmpty()&&P.Panel!=TEXT("pause")&&P.Panel!=TEXT("rail-victory"))return;
    ETCampaignField::StartIfReady(*P.World);auto& S=*P.World->State;P.CommandSite=NextSite(S);
    P.OpenPanel(TEXT("rail-command"),TEXT("Rail command"),TEXT(""));
}
FString ETCommandUI::Summary(const AETCharacter& P)
{
    const auto& S=*P.World->State;const auto& C=S.Conquest;
    if(!C.Active)return TEXT("The two volunteers leave Shelter Nine when Mara lands.");
    if(P.Panel==TEXT("rail-works")&&Held(S,P.CommandSite)){
        const auto& Works=ETCityWorks::At(S,P.CommandSite);
        return FString::Printf(TEXT("%s. %s. All cities still train a regular soldier. Farm gives three rations. Water gives two bottles. Candybar gives twelve wrappers. Each takes ten minutes. Attack trains one extra soldier in thirty minutes. Collect supplies in this city. In store: %d rations, %d bottles, %d wrappers. Up and down read choices; Enter selects."),Name(P.CommandSite),ETCityWorks::Job(Works.Role).Name,Works.Rations,Works.Bottles,Works.Wrappers);
    }
    if(C.Won)return TEXT("The Apex is ours. The humans hold all nineteen cities. Open the victory broadcast to hear Mara, or return to the world.");
    const int Left=FMath::CeilToInt(NextRecruitLeft(S));
    FString Words=FString::Printf(TEXT("%s. %d of nineteen cities held. %d soldiers in reserve. Each city trains a regular soldier every thirty minutes. Attack cities also train an extra soldier. Next recruit in %d minutes and %d seconds. "),Phase(S),HeldCount(S),C.Soldiers,Left/60,Left%60);
    if(ValidCity(C.MarchTo)){
        Words+=FString::Printf(TEXT("%d soldiers %s %s. "),C.MarchStrength,C.MarchLeft>0?TEXT("marching to"):TEXT("fighting in"),Name(C.MarchTo));
        const int Ready=ReinforceCount(S);
        if(Ready>0)Words+=FString::Printf(TEXT("You can send %d reinforcements from reserve. "),Ready);
    }
    if(C.Incoming>0&&ValidCity(C.ReliefTo)){
        const int ReliefETA=FMath::CeilToInt(C.ReliefLeft);
        Words+=FString::Printf(TEXT("%d relief soldiers walking to %s. %d minutes and %d seconds out. "),C.Incoming,Name(C.ReliefTo),ReliefETA/60,ReliefETA%60);
    }
    for(bool Relief:{false,true})if((Relief?C.ReliefRoad:C.MainRoad).Blocked)Words+=ETRoadWatch::Directions(P,Relief)+TEXT(" ");
    Words+=ETCampaignField::LiveDesk(P)?TEXT("Live dispatch. Recruitment and assaults continue here. "):TEXT("Field pause. Return to the world to advance the campaign. ");
    const int Focus=NextSite(S);
    Words+=FString::Printf(TEXT("Current objective, %s. %s Up and down read orders and cities. Enter selects."),Name(Focus),*Detail(P,Focus));
    return Words;
}
bool ETCommandUI::Action(AETCharacter& P,const FString& Id)
{
    if(!P.World||!P.World->State)return false;
    auto& W=*P.World;auto& S=*W.State;
    if((Id==TEXT("rail-works")||Id==TEXT("rail-unassigned"))&&(P.Panel==TEXT("rail-command")||P.Panel==TEXT("town"))){
        P.WorksFromTown=P.Panel==TEXT("town");
        const int City=P.WorksFromTown?Site(P.BoardCell):Id==TEXT("rail-unassigned")?UnassignedCity(S):P.CommandSite;
        if(Held(S,City)){P.CommandSite=City;P.OpenPanel(TEXT("rail-works"),TEXT("City specialization"),TEXT(""));}
        return true;
    }
    if(P.Panel==TEXT("rail-works")){
        const int City=P.CommandSite;
        if(Id==TEXT("rail-work-back")){
            if(P.WorksFromTown)P.TownPanel(P.BoardCell);
            else P.OpenPanel(TEXT("rail-command"),TEXT("Rail command"),TEXT(""));
        }else if(Held(S,City)){
            if(Id==TEXT("rail-collect")){
                const auto Before=ETCityWorks::At(S,City);
                if(ETCityWorks::Collect(S,City,LocalCity(P))){
                    const auto& After=ETCityWorks::At(S,City);
                    W.Save();W.Sound(TEXT("Pickup"),.45f);
                    Radio(P,FString::Printf(TEXT("%s depot. Collected %d field rations, %d bottles and %d candybar wrappers."),
                        Name(City),Before.Rations-After.Rations,Before.Bottles-After.Bottles,Before.Wrappers-After.Wrappers));
                }
            }else for(const auto Role:{EETCityWork::Farm,EETCityWork::Water,EETCityWork::Candybar,EETCityWork::Attack}){
                const auto& Job=ETCityWorks::Job(Role);
                if(Id==FString(TEXT("rail-job-"))+Job.Name&&ETCityWorks::Assign(S,City,Role)){
                    ETCityWorks::RefreshBoard(W,City);W.Save();Radio(P,FString::Printf(TEXT("%s assigned to %s. %s"),Name(City),Job.Name,Job.Output));break;
                }
            }
        }
        return true;
    }
    if(P.Panel==TEXT("rail-watch")&&Id==TEXT("rail-desk")){LeaveWatch(P);return true;}
    if(P.Panel==TEXT("rail-watch")&&Id==TEXT("rail-switch")){SwitchWatch(P);return true;}
    if(Id==TEXT("rail-command")){Open(P);return true;}
    if(P.Panel==TEXT("rail-victory")&&Id==TEXT("rail-continue")){P.ClosePanel();return true;}
    if(P.Panel!=TEXT("rail-command"))return false;
    if(Id==TEXT("rail-watch")){
        if(!BeginWatch(P))Radio(P,TEXT("Visit a human city on foot while the squad is deployed to connect its camera."));
    }else if(Id==TEXT("rail-kit")){
        P.WakeJournal();
        W.StopDialogue();W.Speak(ETCampaignField::StoryCue(S));W.QueueWords(TEXT("Mara"),ETWake::Objective(S.Wake));
    }else if(Id.StartsWith(TEXT("rail-site-"))){
        const FString Index=Id.Mid(10);
        if(Index.IsNumeric()&&ValidCity(FCString::Atoi(*Index))){
            P.CommandSite=FCString::Atoi(*Index);
            Radio(P,FString::Printf(TEXT("%s. %s. %s"),Name(P.CommandSite),StateLabel(S,P.CommandSite),*Detail(P,P.CommandSite)));
            if(Available(S,P.CommandSite)&&!Held(S,P.CommandSite))
                if(auto* PC=Cast<APlayerController>(P.GetController()))if(auto* H=Cast<AETHUD>(PC->GetHUD()))H->SpokenFocus=TEXT("rail-order");
        }
    }else if(Id==TEXT("rail-order")&&Available(S,P.CommandSite)&&!Held(S,P.CommandSite)){
        if(Order(S,P.CommandSite)){
            W.Save();
            Radio(P,FString::Printf(TEXT("Priority set for %s. %s"),Name(P.CommandSite),ValidCity(S.Conquest.MarchTo)?TEXT("The squad in the field keeps its current orders."):TEXT("The next squad will take this route.")));
        }
    }else if(Id==TEXT("rail-auto")&&S.Conquest.Active&&!S.Conquest.Won){
        if(Order(S,INDEX_NONE))W.Save();
        P.CommandSite=NextSite(S);Radio(P,FString::Printf(TEXT("Automatic orders. Next objective, %s."),Name(P.CommandSite)));
    }else if(Id==TEXT("rail-reinforce")&&S.Conquest.Active&&!S.Conquest.Won){
        const int Count=Reinforce(S);
        if(Count>0){W.Save();Radio(P,FString::Printf(TEXT("%d reserve soldiers assigned to support the squad at %s."),Count,Name(S.Conquest.MarchTo)));}
    }else if(Id==TEXT("rail-distress")&&(S.Conquest.MainRoad.Blocked||S.Conquest.ReliefRoad.Blocked)){
        const bool Relief=ETRoadWatch::ReliefIsNearest(P);
        const auto XY=Relief?ReliefPosition(S):ColumnPosition(S);
        P.ClosePanel();P.ToggleMap();P.MapCenter=XY;P.MapSpan=48000.;
        P.MapMessage=ETRoadWatch::Directions(P,Relief);
    }else if(Id==TEXT("rail-map")&&ValidCity(P.CommandSite)){
        const int SiteId=P.CommandSite;
        P.ClosePanel();P.ToggleMap();
        P.MapCenter=Objective(SiteId);P.MapSpan=33000.;
        P.MapMessage=FString::Printf(TEXT("%s   /   %s      %s"),Name(SiteId),StateLabel(S,SiteId),*ETGamepad::Hint(P,TEXT("H  Rail command"),TEXT("R3  Rail command")));
    }else if(Id==TEXT("rail-report")&&S.Conquest.Won)PlayVictory(P);
    else if(Id==TEXT("rail-continue"))P.ClosePanel();
    return true;
}

namespace
{
    // Fixed design coordinates keep the clickable diagram and its labels together at every resolution.
    struct FBoard
    {
        AETHUD& H;float U;FVector2D Origin;
        FBoard(AETHUD& HUD,FVector2D Size): H(HUD){
            U=FMath::Min(Size.X/1056.,Size.Y/590.);
            Origin=(Size-FVector2D(1024,560)*U)*.5;
        }
        FVector2D At(double X,double Y) const{return Origin+FVector2D(X,Y)*U;}
        void Box(double X,double Y,double W,double Height,FLinearColor Color) const {
            const auto Pos=At(X,Y);H.DrawRect(Color,Pos.X,Pos.Y,W*U,Height*U);
        }
        void Line(FVector2D A,FVector2D B,FLinearColor Color,float Thickness=1.5f) const {
            A=Origin+A*U;B=Origin+B*U;H.DrawLine(A.X,A.Y,B.X,B.Y,Color,Thickness*U);
        }
        void Label(const FString& Message,double X,double Y,FLinearColor Color,float Scale=1.f) const{
            const auto Pos=At(X,Y);H.Text(Message,Pos.X,Pos.Y,Color,U*Scale);
        }
        void CenterLabel(const FString& Message,FVector2D Pt,FLinearColor Color,float Scale,bool Backing=false) const{
            float W,Height;H.GetTextSize(Message,W,Height,GEngine->GetSmallFont(),U*Scale);
            const auto Pos=At(Pt.X,Pt.Y);
            if(Backing)H.DrawRect(Board,Pos.X-W*.5f-2*U,Pos.Y,W+4*U,Height+U);
            H.Text(Message,Pos.X-W*.5f,Pos.Y,Color,U*Scale);
        }
        void Wrap(const FString& Message,double X,double Y,double Width,float Scale=1.05f) const{
            const auto Pos=At(X,Y);H.Wrapped(Message,Pos.X,Pos.Y,Width*U,U*Scale);
        }
        void Button(const FString& Id,const FString& LabelText,double X,double Y,double Width,bool Strong=false,const FString& Spoken=FString()) const{
            Box(X,Y,Width,34,Strong?FLinearColor(.13f,.30f,.20f):FLinearColor(.085f,.13f,.11f));
            if(Strong)Box(X,Y,3,34,Green);
            Label(LabelText,X+12,Y+7,Strong?Paper:Dim,1.03f);
            H.Choice(At(X,Y),FVector2D(Width,34)*U,FName(*Id),Spoken.IsEmpty()?LabelText:Spoken);
        }
    };
    FVector2D DiagramPoint(int Id)
    {
        if(Id==Apex)return {322,229};
        if(Id==WestCenter)return {166,229};
        if(Id==EastCenter)return {478,229};
        const FVector2D Center(Id<8?166:478,229);
        return Center+FVector2D(ETRing::Offsets[Id%8]).GetSafeNormal()*101;
    }
    void Diagram(const FBoard& B,const AETCharacter& P)
    {
        const auto& S=*P.World->State;const auto& C=S.Conquest;
        B.Box(24,93,596,280,Board);
        B.CenterLabel(FString::Printf(TEXT("WEST RING    %d / 8"),CountGroup(S,0,8)),{166,101},Dim,.9f);
        B.CenterLabel(FString::Printf(TEXT("EAST RING    %d / 8"),CountGroup(S,8,16)),{478,101},Dim,.9f);
        for(int TrackId=0;TrackId<2;++TrackId){
            for(int I=0;I<8;++I){
                const int A=TrackId*8+I,D=TrackId*8+(I+1)%8;
                B.Line(DiagramPoint(A),DiagramPoint(D),Held(S,A)&&Held(S,D)?Green:Track,2);
            }
        }
        B.Line(DiagramPoint(3),DiagramPoint(8),Track);
        B.Line(DiagramPoint(4),DiagramPoint(15),Track);
        B.Line(DiagramPoint(WestCenter),DiagramPoint(Apex),Held(S,WestCenter)?Green:Track);
        B.Line(DiagramPoint(EastCenter),DiagramPoint(Apex),Held(S,EastCenter)?Green:Track);
        for(int Id=0;Id<Sites;++Id){
            const FVector2D Pt=DiagramPoint(Id);
            const bool Selected=Id==P.CommandSite;
            const FLinearColor Color=Held(S,Id)?Green:Available(S,Id)?Amber:Locked;
            const double R=Id==Apex?8:5;
            if(Selected){
                B.Box(Pt.X-11,Pt.Y-11,22,22,Paper);B.Box(Pt.X-9,Pt.Y-9,18,18,Board);
            }
            B.Box(Pt.X-R,Pt.Y-R,R*2,R*2,Color);
            if(!Held(S,Id))B.Box(Pt.X-R+2,Pt.Y-R+2,R*2-4,R*2-4,Board);
            if(Available(S,Id)){
                B.Box(Pt.X-8,Pt.Y-8,16,16,Amber);
                B.CenterLabel(FString::FromInt(P.World->TownRemaining(Cell(Id))),{Pt.X,Pt.Y-7},Back,.86f);
            }
            const bool Above=Id<16&&ETRing::Offsets[Id%8].Y<0;
            const double LabelY=Pt.Y+(Above?-25:11);
            B.CenterLabel(Name(Id),FVector2D(Pt.X,LabelY),Selected?Paper:Color,.88f,true);
            const FString Key=FString::Printf(TEXT("rail-site-%d"),Id);
            B.H.Choice(B.At(Pt.X-37,Above?LabelY:Pt.Y-10),FVector2D(74,35)*B.U,
                FName(*Key),FString::Printf(TEXT("%s. %s."),Name(Id),StateLabel(S,Id)));
        }
        if(ValidCity(C.From)&&ValidCity(C.MarchTo)&&C.MarchDuration>0){
            const double Along=FMath::Clamp(1.-C.MarchLeft/C.MarchDuration,0.,1.);
            const auto Pt=FMath::Lerp(DiagramPoint(C.From),DiagramPoint(C.MarchTo),Along);
            B.Box(Pt.X-2,Pt.Y-8,4,16,Amber);B.Box(Pt.X-5,Pt.Y-9,10,3,Amber);
        }
        B.Box(24,346,596,27,Back);B.Line({24,346},{620,346},Track,1);
        B.Label(TEXT("Green  /  held"),43,351,Green,.88f);
        B.Label(TEXT("Amber  /  open, zombies left"),185,351,Amber,.88f);
        B.Label(TEXT("Grey  /  locked"),393,351,Locked,.88f);
    }
}
void ETCommandUI::Draw(AETHUD& H,AETCharacter& P,FVector2D Viewport)
{
    const auto& S=*P.World->State;const auto& C=S.Conquest;
    const FBoard B(H,Viewport);
    if(P.Panel==TEXT("rail-watch")){
        B.Box(20,14,510,61,Back);
        B.Label(TEXT("LIVE   /   SQUAD CAMERA"),32,19,Green,1.f);
        const auto& Road=WatchingRelief(P)?C.ReliefRoad:C.MainRoad;
        if(Road.Blocked)B.Label(FString::Printf(TEXT("%s patrol blocking the road to %s"),ETRoadWatch::Faction(Road),Name(WatchingRelief(P)?C.ReliefTo:C.MarchTo)),32,41,Amber,1.08f);
        else if(WatchingRelief(P))B.Label(FString::Printf(TEXT("%s   /   %d relief soldiers on the road"),Name(C.ReliefTo),C.Incoming),32,41,Paper,1.18f);
        else if(ValidCity(C.MarchTo)){
            const FString Status=C.MarchLeft>0?TEXT("on the road"):TEXT("in the streets");
            B.Label(FString::Printf(TEXT("%s   /   %d soldiers %s"),Name(C.MarchTo),C.MarchStrength,*Status),32,41,Paper,1.18f);
        }
        if(C.Incoming>0&&ValidCity(C.MarchTo))B.Button(TEXT("rail-switch"),WatchingRelief(P)?TEXT("Watch main squad"):TEXT("Watch relief squad"),536,17,184);
        B.Button(TEXT("rail-desk"),TEXT("Esc   /   Back to dispatch"),730,17,265);
        return;
    }
    H.DrawRect(FLinearColor(.006f,.014f,.011f,.89f),0,0,Viewport.X,Viewport.Y);
    B.Box(0,0,1024,560,Back);B.Box(0,0,1024,4,Green);
    if(P.Panel==TEXT("rail-works")){
        const int City=P.CommandSite;
        const auto& Works=ETCityWorks::At(S,City);
        B.Label(Name(City),34,19,Paper,2.3f);
        B.Label(TEXT("CITY SPECIALIZATION"),36,63,Green,1.12f);
        B.Label(FString::Printf(TEXT("Regular recruit in %s"),*Clock(CityRecruitLeft(S,City))),697,40,Dim,1.14f);
        B.Label(TEXT("Choose a crew. The regular watch keeps training."),36,105,Paper,1.17f);
        int Row=0;
        for(const auto Role:{EETCityWork::Farm,EETCityWork::Water,EETCityWork::Candybar,EETCityWork::Attack}){
            const auto& Job=ETCityWorks::Job(Role);const int Y=146+Row++*57;
            const bool Active=Works.Role==Role;
            const FString Spoken=FString(Job.Name)+(Active?TEXT(". Current crew. "):TEXT(". "))+Job.Output;
            B.Button(FString(TEXT("rail-job-"))+Job.Name,Active?FString(Job.Name)+TEXT("   /   ACTIVE"):FString(Job.Name),36,Y,213,Active,Spoken);
            B.Label(Job.Output,271,Y+6,Paper,1.05f);
            if(Active){
                const bool Full=(Role==EETCityWork::Farm&&Works.Rations==Job.Limit)||(Role==EETCityWork::Water&&Works.Bottles==Job.Limit)||(Role==EETCityWork::Candybar&&Works.Wrappers==Job.Limit);
                B.Label(Full?FString(TEXT("FULL")):Clock(Job.Period-float(Works.Seconds)),866,Y+7,Full?Amber:Green,1.05f);
            }
        }
        B.Label(TEXT("Changing crews starts the new work shift. Finished stock stays here."),36,376,Dim,.98f);
        B.Box(32,411,960,71,Board);
        B.Label(FString::Printf(TEXT("Depot    %d rations    /    %d bottles    /    %d wrappers"),Works.Rations,Works.Bottles,Works.Wrappers),48,432,Paper,1.15f);
        if(Works.Rations||Works.Bottles||Works.Wrappers){
            if(LocalCity(P)==City)B.Button(TEXT("rail-collect"),TEXT("Collect supplies"),754,428,213,true);
            else B.Label(TEXT("Collect on your visit"),746,437,Amber,1.02f);
        }
        B.Button(TEXT("rail-work-back"),P.WorksFromTown?TEXT("Settlement board"):TEXT("Back to Rail Command"),36,501,258);
        B.Label(ETGamepad::Hint(P,TEXT("Up / Down   Enter   F3"),TEXT("D-pad   A Select   Y Read")),783,511,Dim,.95f);return;
    }
    if(P.Panel==TEXT("rail-victory")){
        B.Label(TEXT("SHELTER 09   /   NETWORK BROADCAST"),54,48,Green,1.18f);
        B.Label(TEXT("The Apex is ours."),51,101,Paper,3.5f);
        B.Wrap(TEXT("West Ring, East Ring, I hear you both. They just raised our colors over the Apex. For the first time since the crash, that signal belongs to us."),58,201,800,1.54f);
        B.Label(TEXT("Tell every shelter. We won our world back."),58,324,Green,1.65f);
        B.Label(TEXT("Mara Venn   /   open channel"),58,367,Dim,1.f);
        B.Button(TEXT("rail-continue"),TEXT("Continue in the reclaimed world"),58,463,420,true);
        B.Label(ETGamepad::Hint(P,TEXT("F3  Replay broadcast"),TEXT("Y  Replay broadcast")),552,473,Dim,1.f);return;
    }
    B.Label(TEXT("Rail command"),24,15,Paper,2.45f);
    B.Label(Phase(S),27,61,Green,1.12f);
    const int Waiting=UnassignedCity(S);
    if(Waiting!=INDEX_NONE)B.Button(TEXT("rail-unassigned"),FString(TEXT("Specialize "))+Name(Waiting),396,26,336);
    B.Label(FString::Printf(TEXT("%d / %d cities held"),HeldCount(S),Sites),795,41,Green,1.42f);
    if(C.Active&&!C.Won){
        const bool Live=ETCampaignField::LiveDesk(P);
        B.Label(Live?TEXT("LIVE DISPATCH  /  time running"):TEXT("FIELD PAUSE  /  orders held"),774,68,Live?Green:Amber,.88f);
    }
    const int Id=ValidCity(P.CommandSite)?P.CommandSite:NextSite(S);
    if(Held(S,Id))B.Button(TEXT("rail-works"),TEXT("City specialization & stores"),649,252,335,true);
    if(C.Won)B.Button(TEXT("rail-report"),TEXT("Replay victory broadcast"),649,303,335);
    else if(Available(S,Id))B.Button(TEXT("rail-order"),FString::Printf(TEXT("Prioritize %s"),Name(Id)),649,252,335,true);
    Diagram(B,P);
    B.Label(StateLabel(S,Id),649,100,Held(S,Id)?Green:Available(S,Id)?Amber:Dim,1.04f);
    B.Label(Name(Id),648,130,Paper,1.85f);
    B.Wrap(Detail(P,Id),649,174,335,1.08f);
    if(C.Active&&!C.Won){
        const int Reinforcements=ReinforceCount(S);
        if(Reinforcements>0)B.Button(TEXT("rail-reinforce"),FString::Printf(TEXT("Send %d reinforcements"),Reinforcements),649,294,335);
        else if(C.Incoming>0)B.Label(FString::Printf(TEXT("%d relief to %s   /   %s"),C.Incoming,Name(C.ReliefTo),*Clock(C.ReliefLeft)),649,303,Amber);
        else if(ValidCity(C.MarchTo))B.Label(C.Soldiers>0?TEXT("Squad at full strength"):TEXT("Reserve is recruiting"),649,303,Dim);
        if(C.MainRoad.Blocked||C.ReliefRoad.Blocked)B.Button(TEXT("rail-distress"),TEXT("Locate roadside fight"),649,337,335,true);
        else if(C.Ordered!=INDEX_NONE)B.Button(TEXT("rail-auto"),TEXT("Return to automatic orders"),649,337,335);
        else B.Label(TEXT("Orders   /   automatic advance"),649,345,Dim,.98f);
    }
    B.Box(24,390,976,98,Board);
    if(!C.Active){
        B.Label(TEXT("Shelter 09 is preparing the first patrol."),42,402,Paper,1.39f);
        B.Wrap(TEXT("Two volunteers take the road once Mara lands. Each human city trains one soldier every thirty minutes."),43,436,900,1.05f);
    }else if(C.Won){
        B.Label(TEXT("All stations report human control."),42,406,Green,1.38f);
        B.Label(TEXT("Both rail rings and their inner cities are open. The Apex is broadcasting from human hands."),43,448,Paper,1.01f);
    }else{
        const float Left=NextRecruitLeft(S);
        B.Label(FString::Printf(TEXT("%d ready across all cities   /   Next in %s"),C.Soldiers,*Clock(Left)),43,401,Paper,1.16f);
        B.Label(FString::Printf(TEXT("%d human cities   /   regular recruits every 30 min"),HeldCount(S)),43,435,Dim,.97f);
        B.Box(43,465,380,4,Track);B.Box(43,465,380*FMath::Clamp(1.f-Left/TrainingSeconds(S),0.f,1.f),4,Green);
        if(ValidCity(C.MarchTo)){
            B.Label(FString::Printf(TEXT("%d soldiers   /   %s"),C.MarchStrength,Name(C.MarchTo)),487,401,Amber,1.22f);
            const FString Status=C.MainRoad.Blocked?FString::Printf(TEXT("Road blocked   /   %s patrol"),ETRoadWatch::Faction(C.MainRoad)):
                C.MarchLeft>0?FString::Printf(TEXT("On foot   /   arrival in %s"),*Clock(C.MarchLeft)):TEXT("Fighting in the streets");
            B.Label(Status,487,435,Paper,1.0f);
        }else{
            B.Label(P.PanelBody.IsEmpty()?FString(TEXT("Forming the next squad")):P.PanelBody,487,401,Paper,1.16f);
            B.Label(FString::Printf(TEXT("%d recruits needed   /   %s"),ETConquest::MinimumSquad,Name(NextSite(S))),487,435,Dim,.97f);
        }
        if(ValidCity(C.Ordered))B.Label(FString::Printf(TEXT("Standing order   /   %s"),Name(C.Ordered)),487,461,Green,.9f);
    }
    B.Button(TEXT("rail-map"),TEXT("Show city on atlas"),24,505,186);
    if((ValidCity(C.MarchTo)||C.Incoming>0)&&ETCampaignField::LiveDesk(P))B.Button(TEXT("rail-watch"),TEXT("Watch squad live"),220,505,180,true);
    else B.Label(TEXT("Squad camera at human cities"),221,516,Dim,.82f);
    B.Button(TEXT("rail-kit"),TEXT("Kit's field report"),438,505,170);
    B.Button(TEXT("rail-continue"),TEXT("Return to field"),620,505,160);
    B.Label(ETGamepad::Hint(P,TEXT("Up / Down   Enter   F3"),TEXT("D-pad   A Select   Y Read")),798,514,Dim,.95f);
}
void ETCommandUI::Victory(AETCharacter& P)
{
    if(!P.World||!P.World->State)return;
    const auto& S=*P.World->State;
    const bool SafeView=P.Panel.IsEmpty()||(P.Panel==TEXT("rail-command")&&ETCampaignField::LiveDesk(P));
    const bool RadioClear=!P.World->HasSubtitle()&&!P.World->PreparingWords&&P.World->SpeechQueue.IsEmpty();
    if(S.Conquest.Won&&!S.Conquest.VictorySeen&&S.Health>0&&SafeView&&RadioClear&&!P.Ride()&&P.CombatTime<=0)PlayVictory(P);
}
void ETCommandUI::Acknowledge(AETCharacter& P)
{
    // ClosePanel saves this flag in its normal checkpoint.
    if(P.World&&P.World->State&&P.World->State->Conquest.Won)P.World->State->Conquest.VictorySeen=true;
}
bool ETCommandUI::FieldDirection(AETCharacter& P)
{
    const auto& S=*P.World->State;if(!S.Conquest.Active||S.Conquest.Won)return false;
    const bool First=ETRoadWatch::ReliefIsNearest(P);
    for(bool Relief:{First,!First}){
        const auto& Road=Relief?S.Conquest.ReliefRoad:S.Conquest.MainRoad;
        if(!Road.Blocked||!Road.Called)continue;
        const auto XY=Relief?ReliefPosition(S):ColumnPosition(S);
        if(FVector2D::Distance(XY,FVector2D(P.GetActorLocation()))<=26500.){
            P.World->QueueWords(TEXT("Watch"),ETRoadWatch::Directions(P,Relief));return true;
        }
    }
    int Id=LocalFight(P);
    if(!S.FreeRoam&&!ValidCity(Id))return false;
    if(!ValidCity(Id))Id=NextSite(S);
    const auto Offset=Objective(Id)-FVector2D(P.GetActorLocation());
    P.World->QueueWords(TEXT("Dispatch"),FString::Printf(TEXT("%s. %s. %d meters, compass bearing %d. %s"),Phase(S),Name(Id),FMath::RoundToInt32(Offset.Size()/100.),FMath::RoundToInt32(ETNav::Bearing(Offset)),*Detail(P,Id)));
    return true;
}
bool ETCommandUI::FieldHUD(AETHUD& H,AETCharacter& P)
{
    const auto& S=*P.World->State;if(!S.Conquest.Active)return false;
    const int Local=LocalFight(P);
    if(!S.FreeRoam&&!ValidCity(Local))return false;
    H.Text(S.Conquest.Won?TEXT("HUMAN VICTORY"):Phase(S),32,83,Green,1.04f);
    if(ValidCity(Local))H.Text(FString::Printf(TEXT("%s   /   %d zombies in the streets"),Name(Local),P.World->TownRemaining(Cell(Local))),32,105,Amber,.96f);
    else if(S.Conquest.Won)H.Text(TEXT("19 human cities   /   Esc  Rail command"),32,105,Paper,.96f);
    else H.Text(FString::Printf(TEXT("%s   /   %d held   /   Esc  Rail command"),Name(NextSite(S)),HeldCount(S)),32,105,Paper,.96f);
    return true;
}
