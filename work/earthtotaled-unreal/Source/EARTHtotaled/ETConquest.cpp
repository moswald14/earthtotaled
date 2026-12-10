#include "ETConquest.h"
#include "ETCityWorks.h"
#include "ETRoadWatch.h"
#include "ETGame.h"
#include "ETRing.h"
#include "ETCityBattle.h"
#include "Kismet/GameplayStatics.h"

namespace ETConquest
{
    namespace
    {
        constexpr int WestMask=0xff, RingsMask=0xffff, CitiesMask=(1<<Apex)-1;
        constexpr float Quantum=.5f;
        constexpr int CurrentRules=2;
        bool IsSite(int Id) { return Id>=0&&Id<Sites; }
        int Bit(int Id) { return 1<<Id; }
        struct FFootRoute
        {
            TArray<FVector2D> Points;
            TArray<double> Distances;
            double Length=0;

            void Add(FVector2D At)
            {
                if(!Points.IsEmpty()){
                    const double Leg=FVector2D::Distance(Points.Last(),At);
                    if(Leg<1.)return;
                    Length+=Leg;
                }
                Points.Add(At);Distances.Add(Length);
            }
            FVector2D Position(double Fraction) const
            {
                const double Meters=FMath::Clamp(Fraction,0.,1.)*Length;
                for(int I=1;I<Points.Num();++I)if(Meters<Distances[I])
                    return FMath::Lerp(Points[I-1],Points[I],(Meters-Distances[I-1])/(Distances[I]-Distances[I-1]));
                return Points.Last();
            }
        };
        FVector2D Junction(FIntPoint Town)
        {
            return FVector2D(Town)*ETNav::DistrictSpacing+(Town==FIntPoint::ZeroValue?FVector2D(2600,2600):FVector2D(3200,-1700));
        }
        FFootRoute MakeRoute(int From,int To)
        {
            // The squad leaves the refuge on foot and takes the same named highways
            // visible on the field atlas. Read the real highway vertices, including
            // the doglegs in and out of Shelter 09.
            FFootRoute Route;
            FIntPoint Current=Cell(From);
            const auto Goal=Cell(To);
            const auto Start=Objective(From),Finish=Objective(To);
            Route.Add(Start);
            auto Approach=[&](FIntPoint City){
                const auto Center=FVector2D(City)*ETNav::DistrictSpacing;
                return City==FIntPoint::ZeroValue?Center+FVector2D(2600,-1500):Center+FVector2D(0,4700);
            };
            Route.Add(Approach(Current));
            if(Current!=FIntPoint::ZeroValue)Route.Add(FVector2D(Junction(Current).X,Approach(Current).Y));
            Route.Add(Junction(Current));
            while(Current!=Goal){
                const bool EastWest=Current.X!=Goal.X&&(From<To||Current.Y==Goal.Y);
                const int Direction=EastWest?FMath::Sign(Goal.X-Current.X):FMath::Sign(Goal.Y-Current.Y);
                const FIntPoint Next=Current+(EastWest?FIntPoint(Direction,0):FIntPoint(0,Direction));
                FBox2D Bounds(ForceInit);
                Bounds+=Junction(Current);Bounds+=Junction(Next);
                const auto Forward=(Junction(Next)-Junction(Current)).GetSafeNormal();
                TArray<FVector2D> Corners;
                ETNav::Roads(Bounds.ExpandBy(800.),[&](const ETNav::FRoad& Road){
                    if(!Road.Highway||Road.Horizontal()!=EastWest)return;
                    const auto Middle=(Road.A+Road.B)*.5;
                    if(!Bounds.ExpandBy(800.).IsInside(Middle))return;
                    Corners.Add(Road.A);Corners.Add(Road.B);
                });
                Corners.Sort([&](const FVector2D& A,const FVector2D& B){
                    return FVector2D::DotProduct(A-B,Forward)<0.;
                });
                for(auto At:Corners)Route.Add(At);
                Current=Next;Route.Add(Junction(Current));
            }
            if(Goal!=FIntPoint::ZeroValue)Route.Add(FVector2D(Junction(Goal).X,Approach(Goal).Y));
            Route.Add(Approach(Goal));Route.Add(Finish);
            return Route;
        }
        const FFootRoute& FootRoute(int From,int To)
        {
            // The highways and their city entrances share fixed world coordinates.
            static TMap<int,FFootRoute> Routes;
            const int Key=From*Sites+To;
            if(auto* Known=Routes.Find(Key))return *Known;
            return Routes.Add(Key,MakeRoute(From,To));
        }
        void AddReserves(FETConquestState& C,int Id,int Number)
        {
            if(!Number||!C.ReservesByCity.IsValidIndex(Id))return;
            const int Added=FMath::Min(Number,MAX_int32-C.Soldiers);
            C.Soldiers+=Added;C.ReservesByCity[Id]+=Added;
        }
        void Mobilize(FETConquestState& C,int Id,int Number)
        {
            C.Soldiers-=Number;C.ReservesByCity[Id]-=Number;
        }
        void InitHealth(FETConquestState& C)
        {
            if(C.WatchHealth.Num()==MaximumSquad)return;
            C.WatchHealth.Init(0.f,MaximumSquad);
            for(int I=0;I<C.MarchStrength;++I)C.WatchHealth[I]=WatchMaxHealth;
        }
        void JoinColumn(FETConquestState& C,int Number)
        {
            InitHealth(C);
            for(float& HP:C.WatchHealth)if(HP<=0&&Number>0){
                HP=WatchMaxHealth;++C.MarchStrength;--Number;
            }
        }
        bool OpenFront(int Mask,int Id)
        {
            if(Id<=0||!IsSite(Id)||(Mask&Bit(Id)))return false;
            if(Id==Apex)return (Mask&CitiesMask)==CitiesMask;
            if(Id>=WestCenter)return (Mask&RingsMask)==RingsMask;
            if(Id>=8&&(Mask&WestMask)!=WestMask)return false;
            const int Ring=Id/8*8,Stop=Id%8;
            const int Neighbors=Bit(Ring+(Stop+7)%8)|Bit(Ring+(Stop+1)%8);
            return (Mask&Neighbors)||(Id==8&&(Mask&Bit(3)))||(Id==15&&(Mask&Bit(4)));
        }
        int SourceFor(const UETSave& S,int Goal,int Required)
        {
            // Select a real muster station with people to send. Supply from a
            // distant city takes the length of its own road to reach the front.
            int Source=INDEX_NONE;
            double Nearest=TNumericLimits<double>::Max();
            for(int I=0;I<Sites;++I){
                if(!Held(S,I)||I==Goal||ReservesAt(S,I)<Required)continue;
                const double Distance=FootRoute(I,Goal).Length;
                if(Distance<Nearest){Nearest=Distance;Source=I;}
            }
            return Source;
        }
        void EndMarch(FETConquestState& C)
        {
            C.MainRoad={};
            AddReserves(C,C.MarchTo,C.MarchStrength);
            C.From=C.MarchTo=INDEX_NONE;
            C.MarchStrength=C.EngagementKills=C.Volley=0;
            C.MarchDuration=C.MarchLeft=C.BattleTime=0;
            C.WatchHealth.Reset();C.WatchPositions.Reset();C.WalkerPositions.Reset();
        }
        bool Secure(AETWorld& W,int Id)
        {
            auto& S=*W.State;
            if(!Available(S,Id)||W.TownRemaining(Cell(Id))>0)return false;
            auto& C=S.Conquest;
            auto& Town=S.Towns.FindOrAdd(Cell(Id));
            if(!Town.Claimed){Town.Claimed=true;Town.Upkeep=S.Elapsed+720;}
            C.HeldMask|=Bit(Id);
            if(C.RecruitElapsed.IsValidIndex(Id))C.RecruitElapsed[Id]=0;
            if(C.MarchTo==Id&&C.MarchLeft<=0)EndMarch(C);
            if(C.Ordered==Id)C.Ordered=INDEX_NONE;
            if(Id==Apex)C.Won=true;
            return true;
        }
        void HonorReclaimed(AETWorld& W)
        {
            // The player may have already liberated several neighboring cities in either direction.
            bool Added;
            do{
                Added=false;
                for(int Id=1;Id<Sites;++Id){
                    const auto* Town=W.State->Towns.Find(Cell(Id));
                    if(Town&&Town->Claimed&&Secure(W,Id))Added=true;
                }
            }while(Added);
        }
        void Dispatch(UETSave& S)
        {
            auto& C=S.Conquest;
            if(C.MarchTo!=INDEX_NONE||C.Soldiers<MinimumSquad)return;
            const int Goal=Target(S);
            if(Goal==INDEX_NONE)return;
            int Source=SourceFor(S,Goal,MinimumSquad);
            if(Source==INDEX_NONE&&!C.Incoming)Source=SourceFor(S,Goal,1);
            if(Source==INDEX_NONE)return;
            C.From=Source;C.MarchTo=Goal;
            CommitDefense(S,Goal);
            const int Departing=FMath::Min(ReservesAt(S,Source),MaximumSquad);
            Mobilize(C,Source,Departing);
            JoinColumn(C,Departing);
            C.MarchDuration=MarchSeconds(S,Source,Goal);
            C.MarchLeft=C.MarchDuration;
            if(Departing<MinimumSquad)Reinforce(S);
        }
        void Train(UETSave& S,double Delta)
        {
            auto& C=S.Conquest;
            C.RadioRest=FMath::Max(0.f,C.RadioRest-float(Delta));
            double Furthest=0;
            for(int Id=0;Id<Sites;++Id){
                if(!Held(S,Id))continue;
                if(auto* Works=C.Workshops.Find(Id))AddReserves(C,Id,ETCityWorks::Produce(*Works,Delta));
                double& Time=C.RecruitElapsed[Id];
                Time+=Delta;
                if(Time>=RecruitPeriod){
                    const int Whole=FMath::FloorToInt(Time/RecruitPeriod);
                    Time-=Whole*RecruitPeriod;AddReserves(C,Id,Whole);
                }
                Furthest=FMath::Max(Furthest,Time);
            }
            C.Training=FMath::Min(float(Furthest/RecruitPeriod),1.f-UE_SMALL_NUMBER*8.f);
        }
        void MoveRelief(UETSave& S,float Delta)
        {
            auto& C=S.Conquest;
            if(!C.Incoming)return;
            C.ReliefLeft=FMath::Max(0.f,C.ReliefLeft-Delta);
            if(C.ReliefLeft>0)return;
            int Joined=0;
            if(!Held(S,C.ReliefTo)){
                if(C.MarchTo!=INDEX_NONE&&(C.MarchTo!=C.ReliefTo||C.MarchLeft>0))return;
                if(C.MarchTo==INDEX_NONE){
                    if(!Available(S,C.ReliefTo))return;
                    C.From=C.ReliefFrom;C.MarchTo=C.ReliefTo;
                    C.MarchDuration=MarchSeconds(S,C.From,C.MarchTo);C.MarchLeft=0;
                }
                Joined=FMath::Min(C.Incoming,MaximumSquad-C.MarchStrength);
                if(Joined){
                    InitHealth(C);
                    int Last=INDEX_NONE,Open=0;
                    for(int File=0;File<C.WatchHealth.Num()&&Open<Joined;++File)if(C.WatchHealth[File]<=0){Last=File;++Open;}
                    JoinColumn(C,Joined);
                    if(Joined==C.Incoming&&Last!=INDEX_NONE)C.WatchHealth[Last]-=C.ReliefWound;
                }
                // Seats promised to this party are kept open on any replacement
                // column. Should a full legacy column arrive first, wait on site.
                if(Joined<C.Incoming){C.Incoming-=Joined;return;}
            }
            AddReserves(C,C.ReliefTo,C.Incoming-Joined);
            C.Incoming=0;C.ReliefFrom=C.ReliefTo=INDEX_NONE;C.ReliefRoad={};C.ReliefWound=0;
        }
        void StartCampaign(UETSave& S)
        {
            auto& C=S.Conquest;
            C.Active=true;C.HeldMask=1;C.Soldiers=2;
            Migrate(S);
        }
        bool WoundWatch(UETSave& S,int File,float Amount)
        {
            auto& C=S.Conquest;
            if(SoldierHealth(S,File)<=0||!FMath::IsFinite(Amount)||Amount<=0)return false;
            InitHealth(C);
            float& Life=C.WatchHealth[File];
            Life=FMath::Max(0.f,Life-Amount);
            if(Life>0)return false;
            C.WatchPositions.Remove(File);
            if(--C.MarchStrength==0)EndMarch(C);
            return true;
        }
        void TakeStep(FVector& At,FVector Toward,double Travel)
        {
            const FVector Flat(Toward.X-At.X,Toward.Y-At.Y,0);
            At+=Flat.GetSafeNormal()*FMath::Min(Travel,Flat.Size());
        }
        // Unstreamed streets use saved ground positions and the same gun, claw and
        // health values as their actors. A distant volley may wound, miss or kill.
        // There is no elapsed-time capture or predetermined casualty count.
        void StreetVolley(UETSave& S,int Quota,TFunctionRef<FVector(int)> WalkerPost)
        {
            auto& C=S.Conquest;
            const int SiteId=C.MarchTo;
            const auto Here=Cell(SiteId);
            auto& Town=S.Towns.FindOrAdd(Here);
            const int Tier=WalkerProtection(S,SiteId);
            ++C.Volley;
            TArray<FString,TInlineAllocator<MaxDefenders>> Keys;
            for(int I=0;I<Quota;++I){
                Keys.Add(FString::Printf(TEXT("town/%d,%d/%d/%d"),Here.X,Here.Y,Town.Wave,I));
                if(!(Town.Dead&Bit(I))&&!C.WalkerPositions.Contains(I))C.WalkerPositions.Add(I,WalkerPost(I));
            }
            for(int File=0;File<MaximumSquad;++File){
                if(SoldierHealth(S,File)<=0)continue;
                if(!C.WatchPositions.Contains(File)){
                    const FVector2D Formation(970.+File/2*145.,(File%2?1:-1)*(440.+75*(File/2)));
                    C.WatchPositions.Add(File,FVector(Objective(SiteId)+Formation,0));
                }
                FVector& At=C.WatchPositions.FindChecked(File);
                int Target=INDEX_NONE;double Nearest=MAX_dbl;
                for(int I=0;I<Quota;++I){
                    if(Town.Dead&Bit(I))continue;
                    const double Range=FVector::DistSquared2D(At,C.WalkerPositions.FindChecked(I));
                    if(Range<Nearest){Target=I;Nearest=Range;}
                }
                if(Target==INDEX_NONE)break;
                const auto Enemy=C.WalkerPositions.FindChecked(Target);
                const bool Open=FMath::Abs(Enemy.X-At.X)<750.||FMath::Abs(Enemy.Y-At.Y)<750.||
                    Nearest<FMath::Square(1550.)||(C.Volley+File)%3==0;
                if(!Open||Nearest>FMath::Square(3800.)){
                    if(Nearest>FMath::Square(6000.)){
                        const FVector Heading=ETWatch::AlongStreet(Here,At,Enemy);
                        TakeStep(At,At+Heading*WalkSpeed*RifleInterval,WalkSpeed*RifleInterval);
                    }else TakeStep(At,Enemy,WalkSpeed*RifleInterval);
                    continue;
                }
                float& Life=S.AgentHealth.FindOrAdd(Keys[Target],WalkerMaxHealth(S,SiteId));
                Life-=RifleDamage;
                if(Life<=0){
                    Town.Dead|=Bit(Target);++C.EngagementKills;
                    C.WalkerPositions.Remove(Target);S.AgentHealth.Remove(Keys[Target]);
                }
            }
            // In the absence of Mara's citywide alarm, a file advances block by
            // block. A nearby or already engaged walker also joins the encounter.
            int Awake=0;
            for(int I=0;I<Quota&&C.MarchTo==SiteId;++I){
                if(Town.Dead&Bit(I))continue;
                FVector& At=C.WalkerPositions.FindChecked(I);
                int Target=INDEX_NONE;double Nearest=MAX_dbl;
                for(int File=0;File<MaximumSquad;++File)if(SoldierHealth(S,File)>0){
                    if(const auto* Near=C.WatchPositions.Find(File)){
                        const auto Range=FVector::DistSquared2D(At,*Near);
                        if(Range<Nearest){Target=File;Nearest=Range;}
                    }
                }
                if(Target==INDEX_NONE)break;
                if(++Awake>1+Tier&&Nearest>FMath::Square(950.)&&!S.AgentHealth.Contains(Keys[I]))continue;
                if(Nearest<=FMath::Square(170.))WoundWatch(S,Target,WalkerDamage);
                else TakeStep(At,C.WatchPositions.FindChecked(Target),175.*RifleInterval);
            }
        }
        void Strike(AETWorld& W)
        {
            auto& S=*W.State;
            auto& C=S.Conquest;
            const auto Here=Cell(C.MarchTo);
            auto& Town=S.Towns.FindOrAdd(Here);
            const int Quota=W.TownPopulation(Here,Town.Wave);
            const int Id=C.MarchTo;
            StreetVolley(S,Quota,[&](int I){
                FRandomStream R(W.SeedFor(Here,9830+I+Town.Wave*17));
                const double X=I%2?3200.:-3200.;
                const double Y=I<4?R.FRandRange(3500.f,6600.f):R.FRandRange(-5000.f,3200.f);
                const FVector2D Grid=FVector2D(Here)*ETNav::DistrictSpacing;
                return Town.Wave?FVector(Objective(Id)+FVector2D(X,Y*.45),0):FVector(Grid+FVector2D(X+R.FRandRange(-200.f,200.f),Y),0);
            });
            if(Secure(W,Id))HonorReclaimed(W);
        }
    }

    FIntPoint Cell(int Id)
    {
        if(Id>=0&&Id<WestCenter)return FIntPoint(Id<8?2:8,1)+ETRing::Offsets[Id%8];
        if(Id==WestCenter)return {2,1};
        if(Id==EastCenter)return {8,1};
        if(Id==Apex)return {5,1};
        return FIntPoint(INDEX_NONE,INDEX_NONE);
    }
    int Site(FIntPoint Town)
    {
        if(Town==Cell(WestCenter))return WestCenter;
        if(Town==Cell(EastCenter))return EastCenter;
        if(Town==Cell(Apex))return Apex;
        return ETRing::CityIn(Town);
    }
    const TCHAR* Name(int Id)
    {
        if(Id>=0&&Id<WestCenter)return ETRing::CityName(Id);
        if(Id==WestCenter)return TEXT("Beacon Basin");
        if(Id==EastCenter)return TEXT("Meridian Commons");
        if(Id==Apex)return TEXT("The Apex");
        return TEXT("No objective");
    }
    FVector2D Objective(int Id) { return ETNav::Refuge(Cell(Id)); }
    float MarchSeconds(const UETSave&,int From,int To)
    {
        return IsSite(From)&&IsSite(To)&&From!=To?float(FootRoute(From,To).Length/WalkSpeed):0.f;
    }
    FVector2D ColumnPosition(const UETSave& S,float LookAheadSeconds)
    {
        const auto& C=S.Conquest;
        if(!IsSite(C.From)||!IsSite(C.MarchTo)||C.MarchDuration<=0)return Objective(0);
        const double Progress=1.-(double(C.MarchLeft)-LookAheadSeconds)/C.MarchDuration;
        return FootRoute(C.From,C.MarchTo).Position(Progress);
    }
    FVector2D ReliefPosition(const UETSave& S,float LookAheadSeconds)
    {
        const auto& C=S.Conquest;
        const float Duration=MarchSeconds(S,C.ReliefFrom,C.ReliefTo);
        return Duration>0?FootRoute(C.ReliefFrom,C.ReliefTo).Position(1.-(C.ReliefLeft-LookAheadSeconds)/Duration):Objective(0);
    }
    bool Held(const UETSave& S,int Id) {return IsSite(Id)&&(S.Conquest.HeldMask&Bit(Id))!=0;}
    int HeldCount(const UETSave& S) {return FMath::CountBits(uint32(S.Conquest.HeldMask)&((1u<<Sites)-1));}
    int ReservesAt(const UETSave& S,int Id)
    {
        if(!Held(S,Id))return 0;
        const auto& C=S.Conquest;
        if(C.ReservesByCity.IsValidIndex(Id))return C.ReservesByCity[Id];
        // Older saves kept only an aggregate. Split that exact total once among
        // its existing human towns, in map order, then maintain local rosters.
        const int Towns=HeldCount(S);
        const int Before=FMath::CountBits(uint32(C.HeldMask)&((1u<<Id)-1));
        return C.Soldiers/Towns+(Before<C.Soldiers%Towns?1:0);
    }
    int MusterSize(const UETSave& S,int Id)
    {
        if(const int* Committed=S.Conquest.MusterAt.Find(Id))return *Committed;
        return HeldCount(S);
    }
    void CommitDefense(UETSave& S,int Id)
    {
        if(Id>0&&IsSite(Id)&&S.Conquest.Active&&S.Conquest.RulesVersion==CurrentRules&&!Held(S,Id)&&!S.Conquest.MusterAt.Contains(Id))
            S.Conquest.MusterAt.Add(Id,HeldCount(S));
    }
    int DefenseCount(const UETSave& S,int Id,int OrdinaryRoster)
    {
        if(Id<=0||!IsSite(Id)||!S.Conquest.Active)return OrdinaryRoster;
        if(S.Conquest.RulesVersion==0||(S.Conquest.LegacyRosterMask&Bit(Id)))
            return Id==Apex?11:Id>=WestCenter?FMath::Max(8,OrdinaryRoster):OrdinaryRoster;
        const int Secured=MusterSize(S,Id);
        const int Required=Id==Apex?MaxDefenders:Id>=WestCenter?11:Id>=8?7:3;
        const int Resistance=Secured<=4?2+Secured:6+(Secured-4)/2;
        return FMath::Max(Required,FMath::Clamp(Resistance,3,MaxDefenders-1));
    }
    int WalkerProtection(const UETSave& S,int Id)
    {
        if(Id<=0||!IsSite(Id)||!S.Conquest.Active||S.Conquest.RulesVersion==0||(S.Conquest.LegacyRosterMask&Bit(Id)))return 0;
        const int Secured=MusterSize(S,Id);
        return Secured>=14?3:Secured>=8?2:Secured>=4?1:0;
    }
    float WalkerMaxHealth(const UETSave& S,int Id)
    {
        if(Id<=0||!IsSite(Id)||!S.Conquest.Active||S.Conquest.RulesVersion==0||(S.Conquest.LegacyRosterMask&Bit(Id)))return 60.f;
        return 60.f+3.f*FMath::Max(0,MusterSize(S,Id)-1)+8.f*WalkerProtection(S,Id);
    }
    bool Available(const UETSave& S,int Id)
    {
        return S.Conquest.Active&&!S.Conquest.Won&&OpenFront(S.Conquest.HeldMask,Id);
    }
    int Target(const UETSave& S)
    {
        if(Available(S,S.Conquest.Ordered))return S.Conquest.Ordered;
        if(Available(S,S.Conquest.MarchTo))return S.Conquest.MarchTo;
        // Following the timetable clockwise gives the player a predictable default route.
        for(int Id=1;Id<Sites;++Id)if(Available(S,Id))return Id;
        return INDEX_NONE;
    }
    bool Order(UETSave& S,int Id)
    {
        if(!S.Conquest.Active||S.Conquest.Won||(Id!=INDEX_NONE&&!Available(S,Id)))return false;
        S.Conquest.Ordered=Id;return true;
    }
    int ReinforceCount(const UETSave& S)
    {
        const auto& C=S.Conquest;
        if(!C.Active||C.Won||C.MarchTo==INDEX_NONE||Held(S,C.MarchTo)||C.Incoming)return 0;
        const int From=SourceFor(S,C.MarchTo,1);
        return From==INDEX_NONE?0:FMath::Min(MaximumSquad-C.MarchStrength,ReservesAt(S,From));
    }
    int Reinforce(UETSave& S)
    {
        const int Number=ReinforceCount(S);
        auto& C=S.Conquest;
        if(Number>0){
            C.ReliefRoad={};C.ReliefWound=0;
            C.ReliefFrom=SourceFor(S,C.MarchTo,1);C.ReliefTo=C.MarchTo;
            C.Incoming=Number;Mobilize(C,C.ReliefFrom,Number);
            C.ReliefLeft=MarchSeconds(S,C.ReliefFrom,C.ReliefTo);
        }
        return Number;
    }
    float TrainingSeconds(const UETSave&) {return RecruitPeriod;}
    float CityRecruitLeft(const UETSave& S,int Id)
    {
        if(!Held(S,Id))return -1.f;
        const auto& C=S.Conquest;
        if(C.RecruitElapsed.IsValidIndex(Id))return RecruitPeriod-C.RecruitElapsed[Id];
        return RecruitPeriod*(1.f-C.Training);
    }
    float NextRecruitLeft(const UETSave& S)
    {
        float Left=-1.f;
        for(int Id=0;Id<Sites;++Id)if(Held(S,Id)){
            float ThisCity=CityRecruitLeft(S,Id);
            const auto& Works=ETCityWorks::At(S,Id);
            if(Works.Role==EETCityWork::Attack)ThisCity=FMath::Min(ThisCity,RecruitPeriod-float(Works.Seconds));
            if(Left<0||ThisCity<Left)Left=ThisCity;
        }
        return Left;
    }
    float SoldierHealth(const UETSave& S,int File)
    {
        if(File<0||File>=MaximumSquad)return 0.f;
        const auto& C=S.Conquest;
        return C.WatchHealth.IsValidIndex(File)?C.WatchHealth[File]:(File<C.MarchStrength?WatchMaxHealth:0.f);
    }
    void Migrate(UETSave& S)
    {
        auto& C=S.Conquest;
        if(!C.Active||C.RulesVersion>=CurrentRules)return;
        TArray<int32> Local;
        Local.Reserve(Sites);
        for(int Id=0;Id<Sites;++Id)Local.Add(ReservesAt(S,Id));
        C.ReservesByCity=MoveTemp(Local);
        const bool EarlyFormat=C.RulesVersion==0;
        // An old draft was shared by all held cities. Give each its earned fraction
        // without minting a recruit, resetting a clock or resurrecting any casualties.
        C.RulesVersion=CurrentRules;
        if(!EarlyFormat)return;
        C.RecruitElapsed.Init(0.,Sites);
        for(int Id=0;Id<Sites;++Id){
            if(Held(S,Id))C.RecruitElapsed[Id]=double(C.Training)*RecruitPeriod;
            const auto* Town=S.Towns.Find(Cell(Id));
            if((Town&&!Town->Claimed&&Town->Dead)||(Id==C.MarchTo))C.LegacyRosterMask|=Bit(Id);
            if(C.LegacyRosterMask&Bit(Id))CommitDefense(S,Id);
        }
        if(IsSite(C.From)&&IsSite(C.MarchTo)){
            const double Left=C.MarchDuration>0?double(C.MarchLeft)/C.MarchDuration:0.;
            C.MarchDuration=MarchSeconds(S,C.From,C.MarchTo);
            C.MarchLeft=FMath::Clamp(Left,0.,1.)*C.MarchDuration;
            InitHealth(C);
            const float OldInterval=FMath::Clamp(5.8f-.45f*C.MarchStrength,2.f,5.5f);
            C.BattleTime=RifleInterval*FMath::Clamp(C.BattleTime/OldInterval,0.f,1.f);
            if(C.Incoming){C.ReliefFrom=C.From;C.ReliefTo=C.MarchTo;C.ReliefLeft=C.MarchDuration;}
        }
    }
    void Begin(AETWorld& W)
    {
        auto& C=W.State->Conquest;
        if(C.Active){Migrate(*W.State);return;}
        StartCampaign(*W.State);
        HonorReclaimed(W);W.Save();
    }
    bool TrySecure(AETWorld& W,int Id)
    {
        if(!Secure(W,Id))return false;
        HonorReclaimed(W);W.Save();return true;
    }
    bool HurtSoldier(AETWorld& W,int Id,int File,float Amount)
    {
        auto& C=W.State->Conquest;
        if(Id!=C.MarchTo||(C.MarchLeft>0&&!C.MainRoad.Blocked)||SoldierHealth(*W.State,File)<=0||!FMath::IsFinite(Amount)||Amount<=0)return false;
        return WoundWatch(*W.State,File,Amount);
    }
    bool HurtRelief(UETSave& S,float Amount)
    {
        auto& C=S.Conquest;
        if(!C.Incoming||!C.ReliefRoad.Blocked||Amount<=0||!FMath::IsFinite(Amount))return false;
        C.ReliefWound+=Amount;
        if(C.ReliefWound<WatchMaxHealth)return false;
        C.ReliefWound=0;
        if(--C.Incoming==0){C.ReliefFrom=C.ReliefTo=INDEX_NONE;C.ReliefLeft=0;C.ReliefRoad={};}
        return true;
    }
    bool LoseSoldier(AETWorld& W,int Id,int File)
    {
        auto& C=W.State->Conquest;
        if(Id!=C.MarchTo||C.MarchLeft>0||C.MarchStrength<=0)return false;
        InitHealth(C);
        if(File==INDEX_NONE){
            for(int I=0;I<C.WatchHealth.Num();++I)if(C.WatchHealth[I]>0&&(File==INDEX_NONE||C.WatchHealth[I]<C.WatchHealth[File]))File=I;
        }
        if(!C.WatchHealth.IsValidIndex(File)||C.WatchHealth[File]<=0)return false;
        return WoundWatch(*W.State,File,WatchMaxHealth);
    }
    void Advance(AETWorld& W,float Delta)
    {
        auto& S=*W.State;
        auto& C=S.Conquest;
        if(!C.Active)return;
        Migrate(S);
        if(Delta<=0||!FMath::IsFinite(Delta))return;
        // The caller supplies active gameplay delta, never a wall-clock or offline timestamp.
        C.Remainder+=Delta;
        if(C.Remainder<Quantum)return;
        const int Before=C.HeldMask;
        HonorReclaimed(W);
        const auto* Pawn=Cast<AETCharacter>(UGameplayStatics::GetPlayerPawn(&W,0));
        // Simulate elapsed play time only. Matching quanta also reproduce the same battle after reload.
        while(C.Remainder>=Quantum){
            C.Remainder-=Quantum;
            Train(S,Quantum);
            if(!ETRoadWatch::Hold(W,true,Quantum))MoveRelief(S,Quantum);
            Dispatch(S);
            if(C.MarchTo==INDEX_NONE)continue;
            if(C.MarchLeft>0){
                if(ETRoadWatch::Hold(W,false,Quantum))continue;
                C.MarchLeft=FMath::Max(0.f,C.MarchLeft-Quantum);
                if(C.MarchLeft==0&&Held(S,C.MarchTo))EndMarch(C);
                continue;
            }
            if(Held(S,C.MarchTo)){EndMarch(C);continue;}
            if(Secure(W,C.MarchTo)){HonorReclaimed(W);continue;}
            // When Mara is in the city, the actual riflemen and walkers resolve the fight.
            if(Pawn&&ETWatch::ObservesBattle(W,C.MarchTo,*Pawn))continue;
            C.BattleTime+=Quantum;
            if(C.BattleTime>=RifleInterval){C.BattleTime-=RifleInterval;Strike(W);}
        }
        if(C.HeldMask!=Before)W.Save();
    }
    bool Valid(const UETSave& S)
    {
        const auto& C=S.Conquest;
        const int Mask=C.HeldMask;
        if(!ETCityWorks::Valid(S)||!ETRoadWatch::Valid(S))return false;
        if(Mask<0||Mask>=(1<<Sites)||C.Active!=bool(Mask&1)||C.Won!=Held(S,Apex)||(C.VictorySeen&&!C.Won))return false;
        if(!C.Active&&(Mask||C.Soldiers||C.Ordered!=INDEX_NONE||C.MarchTo!=INDEX_NONE||C.Training||C.Remainder))return false;
        int Network=Mask&1;
        for(int Pass=0;Pass<Sites&&Network!=Mask;++Pass){
            const int Prior=Network;
            for(int Id=1;Id<Sites;++Id)if((Mask&Bit(Id))&&OpenFront(Network,Id))Network|=Bit(Id);
            if(Prior==Network)return false;
        }
        if(C.RulesVersion<0||C.RulesVersion>CurrentRules||C.StoryReport<0||C.StoryReport>4||C.Volley<0||C.Volley>1000000||
           C.LegacyRosterMask<0||C.LegacyRosterMask>=(1<<Sites))return false;
        if(C.MusterAt.Num()>Sites)return false;
        for(const auto& Pair:C.MusterAt)if(Pair.Key<=0||!IsSite(Pair.Key)||Pair.Value<1||Pair.Value>HeldCount(S))return false;
        if(C.Soldiers<0||C.MarchStrength<0||C.MarchStrength>MaximumSquad)return false;
        if(C.Incoming<0||C.Incoming>MaximumSquad)return false;
        if(C.RulesVersion>=1&&C.Incoming){
            if(!Held(S,C.ReliefFrom)||!IsSite(C.ReliefTo)||C.ReliefFrom==C.ReliefTo||!FMath::IsFinite(C.ReliefLeft)||
               C.ReliefLeft<0||C.ReliefLeft>MarchSeconds(S,C.ReliefFrom,C.ReliefTo))return false;
        }else if(C.ReliefFrom!=INDEX_NONE||C.ReliefTo!=INDEX_NONE||C.ReliefLeft!=0)return false;
        if(C.RulesVersion==CurrentRules&&C.Active){
            if(C.ReservesByCity.Num()!=Sites)return false;
            int64 Total=0;
            for(int Id=0;Id<Sites;++Id){
                const int N=C.ReservesByCity[Id];
                if(N<0||(!Held(S,Id)&&N))return false;
                Total+=N;
            }
            if(Total!=C.Soldiers)return false;
        }else if(!C.ReservesByCity.IsEmpty())return false;
        if(C.RulesVersion>=1&&C.Active){
            if(C.RecruitElapsed.Num()!=Sites)return false;
            for(int Id=0;Id<Sites;++Id){
                const double T=C.RecruitElapsed[Id];
                if(!FMath::IsFinite(T)||T<0||T>=RecruitPeriod||(!Held(S,Id)&&T!=0))return false;
            }
            if(C.WatchHealth.Num()!=(C.MarchTo==INDEX_NONE?0:MaximumSquad))return false;
            int Alive=0;
            for(float HP:C.WatchHealth){
                if(!FMath::IsFinite(HP)||HP<0||HP>WatchMaxHealth)return false;
                Alive+=HP>0;
            }
            if(Alive!=C.MarchStrength||C.WatchPositions.Num()>Alive)return false;
            for(const auto& Watch:C.WatchPositions){
                if(!IsSite(C.MarchTo)||C.MarchLeft>0||SoldierHealth(S,Watch.Key)<=0||Watch.Value.ContainsNaN()||
                   FMath::Abs(Watch.Value.Z)>2.e9||FVector2D::Distance(FVector2D(Watch.Value),FVector2D(Cell(C.MarchTo))*ETNav::DistrictSpacing)>40000.)return false;
            }
            if(C.WalkerPositions.Num()>MaxDefenders)return false;
            if(!C.WalkerPositions.IsEmpty()){
                if(!IsSite(C.MarchTo)||C.MarchLeft>0)return false;
                const auto Town=Cell(C.MarchTo);
                const auto* Defenders=S.Towns.Find(Town);
                for(const auto& Walker:C.WalkerPositions){
                    if(Walker.Key<0||Walker.Key>=MaxDefenders||(Defenders&&(Defenders->Dead&Bit(Walker.Key)))||
                       Walker.Value.ContainsNaN()||FMath::Abs(Walker.Value.Z)>2.e9||
                       FVector2D::Distance(FVector2D(Walker.Value),FVector2D(Town)*ETNav::DistrictSpacing)>40000.)return false;
                }
            }
        }else if(C.RecruitElapsed.Num()||C.WatchHealth.Num()||C.WatchPositions.Num()||C.WalkerPositions.Num()||C.LegacyRosterMask||
                 C.StoryReport||C.MusterAt.Num()||C.Volley)return false;
        if(!FMath::IsFinite(C.Remainder)||C.Remainder<0||C.Remainder>=Quantum||
           !FMath::IsFinite(C.Training)||C.Training<0||C.Training>=1||!FMath::IsFinite(C.BattleTime)||C.BattleTime<0||C.BattleTime>65||
           !FMath::IsFinite(C.MarchDuration)||!FMath::IsFinite(C.MarchLeft)||C.MarchLeft<0||C.MarchLeft>C.MarchDuration||
           C.EngagementKills<0||C.EngagementKills>MaxDefenders)return false;
        if(C.Ordered!=INDEX_NONE&&!Available(S,C.Ordered))return false;
        if(C.MarchTo==INDEX_NONE)return C.From==INDEX_NONE&&!C.MarchStrength&&!C.MarchDuration&&!C.EngagementKills&&!C.BattleTime&&!C.Volley;
        const bool FinishingApproach=C.RulesVersion>=2&&Held(S,C.MarchTo)&&C.MarchLeft>0;
        if((!Available(S,C.MarchTo)&&!FinishingApproach)||!Held(S,C.From)||C.From==C.MarchTo||C.MarchStrength<=0)return false;
        if(C.RulesVersion==0){if(C.MarchDuration<22||C.MarchDuration>85)return false;}
        else if(!FMath::IsNearlyEqual(C.MarchDuration,MarchSeconds(S,C.From,C.MarchTo),.25f))return false;
        if(C.RulesVersion>=2)return true;
        if(C.MarchTo==Apex)return C.From==WestCenter||C.From==EastCenter;
        if(C.MarchTo>=WestCenter)return C.From<WestCenter&&C.From/8==(C.MarchTo==WestCenter?0:1);
        if(C.From/8!=C.MarchTo/8)return (C.From==3&&C.MarchTo==8)||(C.From==4&&C.MarchTo==15);
        const int Difference=FMath::Abs(C.MarchTo-C.From);
        return Difference==1||Difference==7;
    }

    void CheckRules(TFunctionRef<void(bool,const FString&)> Check)
    {
        auto* Survivor=NewObject<UETSave>();auto& S=*Survivor;auto& C=S.Conquest;
        Check(Valid(S)&&Target(S)==INDEX_NONE,TEXT("A pre-campaign survivor decodes with an unstarted human front"));
        StartCampaign(S);
        Check(C.Soldiers==2&&Valid(S)&&CityRecruitLeft(S,0)==1800.f&&CityRecruitLeft(S,1)<0,
            TEXT("Shelter starts with precisely two volunteers and its own fresh thirty-minute draft"));
        Check(Available(S,1)&&Available(S,7)&&!Available(S,8)&&!Available(S,WestCenter)&&!Order(S,Apex),
              TEXT("Either neighboring West Ring city is reachable, with later fronts locked"));
        Dispatch(S);
        Check(Valid(S)&&C.From==0&&C.MarchTo==1&&C.MarchStrength==2&&C.Soldiers==0&&
              SoldierHealth(S,0)==100&&SoldierHealth(S,1)==100&&SoldierHealth(S,2)==0,
              TEXT("Two healthy volunteers depart for the first settlement without a menu order"));
        Check(Order(S,7)&&Target(S)==7&&C.MarchTo==1,TEXT("A commander can reserve the counterclockwise target without teleporting the active squad"));
        C.MarchLeft=C.MarchDuration*.5f;
        const auto Midpoint=ColumnPosition(S);
        bool OnRoad=true;
        for(int Sample=1;Sample<20;++Sample){
            C.MarchLeft=C.MarchDuration*Sample/20.f;
            const auto Position=ColumnPosition(S);
            const FBox2D Area(Position-FVector2D(200),Position+FVector2D(200));
            bool Found=false;
            ETNav::Roads(Area,[&](const ETNav::FRoad& Road){Found|=Road.Distance(Position)<Road.Width*.5;});
            OnRoad&=Found;
        }
        C.MarchLeft=C.MarchDuration*.5f;
        Check(OnRoad&&C.MarchDuration>900&&C.MarchDuration<1200&&FMath::IsNearlyEqual(
              FVector2D::Distance(ColumnPosition(S,1.f),Midpoint),double(WalkSpeed),1.),
              TEXT("Cinder Quay march follows the actual municipal streets and highways at human walking speed"));
        AddReserves(C,0,3);
        Check(Reinforce(S)==3&&Reinforce(S)==0&&C.Soldiers==0&&C.Incoming==3&&C.MarchStrength==2,
              TEXT("Assigning reserves starts a distinct relief party at the staging city"));
        C.WatchHealth[1]=58;
        Train(S,1400.);
        TArray<uint8> Bytes;
        UETSave* Loaded=UGameplayStatics::SaveGameToMemory(&S,Bytes)?Cast<UETSave>(UGameplayStatics::LoadGameFromMemory(Bytes)):nullptr;
        Check(Loaded&&Valid(*Loaded)&&Loaded->Conquest.Incoming==3&&SoldierHealth(*Loaded,1)==58&&
              CityRecruitLeft(*Loaded,0)==400.f&&ColumnPosition(*Loaded).Equals(Midpoint,.01),
              TEXT("Saving and reopening preserves ground position, soldier wounds, reserve assignment and exact recruiting time"));
        if(Loaded){
            Train(*Loaded,399.5);
            Check(Loaded->Conquest.Soldiers==0&&Loaded->Conquest.MarchStrength==2&&CityRecruitLeft(*Loaded,0)==.5f,
                  TEXT("No soldier is produced a half-second before thirty active minutes"));
            Train(*Loaded,.5);
            Check(Loaded->Conquest.Incoming==3&&Loaded->Conquest.MarchStrength==2&&Loaded->Conquest.Soldiers==1&&SoldierHealth(*Loaded,1)==58,
                  TEXT("Thirty active minutes produce one soldier; a draft never teleports the walking relief party"));
            auto& Restored=Loaded->Conquest;
            Restored.MarchLeft=0;
            MoveRelief(*Loaded,Restored.ReliefLeft-.5f);
            const bool Waiting=Restored.MarchStrength==2&&Restored.Incoming==3&&Restored.ReliefLeft==.5f&&
                FVector2D::Distance(ReliefPosition(*Loaded),Objective(1))<WalkSpeed;
            MoveRelief(*Loaded,.5f);
            Check(Waiting&&Restored.Incoming==0&&Restored.MarchStrength==5&&SoldierHealth(*Loaded,1)==58,
                  TEXT("The relief party reaches the city on foot before its three soldiers can enter the battle"));
            Loaded->Conquest.HeldMask|=Bit(1);
            S.Conquest=Loaded->Conquest;
            C.RecruitElapsed[1]=Loaded->Conquest.RecruitElapsed[1]=90.;
            Train(S,7200.5);
            for(int I=0;I<14401;++I)Train(*Loaded,.5);
            Check(C.Soldiers==9&&Loaded->Conquest.Soldiers==9&&C.RecruitElapsed==Loaded->Conquest.RecruitElapsed&&
                  ReservesAt(S,0)==5&&ReservesAt(S,1)==4&&CityRecruitLeft(S,0)==1799.5f&&CityRecruitLeft(S,1)==1709.5f,
                  TEXT("Two differently timed city drafts produce eight soldiers over two hours regardless of frame partition"));
        }
        EndMarch(C);C.Ordered=INDEX_NONE;
        Check(C.WatchHealth.IsEmpty()&&!C.Incoming&&C.MarchTo==INDEX_NONE&&ReservesAt(S,1)==9&&ReservesAt(S,0)==5,
              TEXT("Five survivors remain in the newly secured town alongside its four recruits; none move back to Shelter"));
        C.HeldMask=WestMask;
        Check(Available(S,8)&&Available(S,15)&&!Available(S,WestCenter)&&TrainingSeconds(S)==1800,
              TEXT("Both eastern crossings open after West Ring control; every captured city's draft still takes thirty minutes"));
        Check(DefenseCount(S,7,6)==8&&WalkerProtection(S,7)==2&&WalkerMaxHealth(S,7)==97&&
              DefenseCount(S,1,6)==3&&WalkerMaxHealth(S,1)==60,
              TEXT("An untouched town fields more armored walkers as human holdings grow; a fought-over town keeps its committed roster"));
        C.HeldMask=RingsMask;
        Check(Available(S,WestCenter)&&Available(S,EastCenter)&&!Available(S,Apex),
              TEXT("Taking both rail rings opens the two center cities"));
        C.HeldMask|=Bit(EastCenter);
        Check(!Available(S,Apex),TEXT("A single center city cannot unlock the Apex"));
        C.HeldMask|=Bit(WestCenter);
        Check(Available(S,Apex),TEXT("The Apex becomes a real assault target after both centers"));
        C.HeldMask=Bit(0)|Bit(4);
        Check(!Valid(S),TEXT("A disconnected ownership mask is rejected by portable save validation"));
        C=FETConquestState();
        C.Active=true;C.HeardCall=true;C.HeldMask=1;C.Soldiers=11;C.Training=.625f;
        C.From=0;C.MarchTo=7;C.MarchDuration=40;C.MarchLeft=10;C.MarchStrength=4;C.Incoming=2;C.Ordered=1;
        S.Towns.FindOrAdd(Cell(7)).Dead=5;
        const bool OldReadable=Valid(S);
        Migrate(S);Migrate(S);
        Check(OldReadable&&Valid(S)&&C.MarchLeft==.25f*C.MarchDuration&&C.MarchDuration>900&&
              C.Soldiers==11&&ReservesAt(S,0)==11&&C.MarchStrength==4&&C.Incoming==2&&C.Ordered==1&&CityRecruitLeft(S,0)==675&&
              S.Towns.FindChecked(Cell(7)).Dead==5&&(C.LegacyRosterMask&Bit(7)),
              TEXT("Migrating an active 1.22 march twice preserves soldiers, orders, conquered ground, defender deaths and fractional progress"));
        auto* Split=NewObject<UETSave>();StartCampaign(*Split);auto& R=Split->Conquest;
        R.HeldMask|=Bit(1);Mobilize(R,0,1);AddReserves(R,1,1);Order(*Split,2);
        Dispatch(*Split);
        Check(R.MarchStrength==1&&R.Incoming==1&&R.From!=R.ReliefFrom&&R.MarchTo==2&&R.ReliefTo==2&&
              R.Soldiers==0&&R.ReliefLeft==MarchSeconds(*Split,R.ReliefFrom,2)&&Valid(*Split),
              TEXT("One recruit in each of two towns departs in separate physical groups from their own streets"));
        R.HeldMask|=Bit(2);R.Ordered=INDEX_NONE;MoveRelief(*Split,R.ReliefLeft-.5f);
        Check(ReservesAt(*Split,2)==0&&R.Incoming==1&&R.MarchStrength==1&&Valid(*Split),
              TEXT("Liberation ahead of both groups does not teleport either marching soldier into town"));
        MoveRelief(*Split,.5f);R.MarchLeft=0;EndMarch(R);
        Check(ReservesAt(*Split,2)==2&&R.Soldiers==2&&!R.Incoming&&R.MarchTo==INDEX_NONE,
              TEXT("Both returning parties enter their destination city's garrison only on arrival"));
        auto* Fight=NewObject<UETSave>();StartCampaign(*Fight);Dispatch(*Fight);
        auto& F=Fight->Conquest;F.MarchLeft=0;
        const int Light=DefenseCount(*Fight,1,7);
        const auto Origin=Objective(1);
        const auto WalkerSpawn=[&](int I){return FVector(Origin+FVector2D(1100+I*320,220+I*620),0);};
        StreetVolley(*Fight,Light,WalkerSpawn);
        const auto FirstKey=FString::Printf(TEXT("town/%d,%d/0/0"),Cell(1).X,Cell(1).Y);
        Check(Fight->Towns.FindChecked(Cell(1)).Dead==0&&Fight->AgentHealth.Contains(FirstKey)&&Fight->AgentHealth.FindRef(FirstKey)<60,
              TEXT("An unobstructed remote volley subtracts real rifle damage from a living walker's saved HP"));
        for(int I=0;I<100&&F.MarchStrength>0&&F.EngagementKills<Light;++I)StreetVolley(*Fight,Light,WalkerSpawn);
        Check(F.EngagementKills==Light&&F.MarchStrength>=1,TEXT("The opening two-person patrol can clear a small town through ordinary repeated shots"));

        F=FETConquestState();Fight->Towns.Reset();Fight->AgentHealth.Reset();StartCampaign(*Fight);
        F.HeldMask=RingsMask|Bit(WestCenter)|Bit(EastCenter);F.Soldiers=2;Dispatch(*Fight);F.MarchLeft=0;
        const auto Breach=Objective(Apex);
        auto LatePost=[&](int I){return FVector(Breach+FVector2D(970+I*170,I%2?440.:-440.),0);};
        StreetVolley(*Fight,MaxDefenders,LatePost);
        bool Wounded=false;
        for(int I=0;I<MaximumSquad;++I)Wounded|=SoldierHealth(*Fight,I)>0&&SoldierHealth(*Fight,I)<WatchMaxHealth;
        Check(F.EngagementKills==0&&Wounded&&Fight->AgentHealth.Num()>0,
              TEXT("Close armored defenders survive initial fire and their melee wounds the actual assault roster"));
        Bytes.Reset();
        auto* BattleResume=UGameplayStatics::SaveGameToMemory(Fight,Bytes)?Cast<UETSave>(UGameplayStatics::LoadGameFromMemory(Bytes)):nullptr;
        if(BattleResume){
            const bool Matched=Valid(*BattleResume)&&BattleResume->Conquest.WatchPositions.OrderIndependentCompareEqual(F.WatchPositions)&&
                BattleResume->Conquest.WalkerPositions.OrderIndependentCompareEqual(F.WalkerPositions)&&
                BattleResume->AgentHealth.OrderIndependentCompareEqual(Fight->AgentHealth)&&BattleResume->Conquest.WatchHealth==F.WatchHealth;
            Check(Matched,TEXT("Save and reopen retains both sides' individual injuries and locations mid-firefight"));
            StreetVolley(*Fight,MaxDefenders,LatePost);StreetVolley(*BattleResume,MaxDefenders,LatePost);
            Check(BattleResume->Conquest.MarchStrength==F.MarchStrength&&
                  BattleResume->AgentHealth.OrderIndependentCompareEqual(Fight->AgentHealth),
                  TEXT("Reloading a battle reproduces its next volley and casualties"));
        }else Check(false,TEXT("Mid-battle save loaded"));
    }
}
