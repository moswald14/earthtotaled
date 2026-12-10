#include "ETLoading.h"
#include <atomic>
#include "ETGame.h"
#include "ETRing.h"
#include "MoviePlayer.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SLeafWidget.h"
#include "Rendering/DrawElements.h"
#include "Engine/Texture2D.h"
#include "UObject/UObjectGlobals.h"
#include "Misc/FileHelper.h"
#include "Misc/CoreDelegates.h"
#include "Misc/Paths.h"

namespace ETLoading
{
    static TAtomic<uint32> Work{0};
    static std::atomic<uint32> Painted{0},PaintedStages{0};
    static FString NextDestination;
    static bool Creating=false;
    static TArray<FVector2D> ChartBanks;
    static int Landmark=0;
    static FDelegateHandle Before,After,BeforeExit;
    static UTexture2D* Wordmark=nullptr;
    static const TCHAR* Stages[]={TEXT("Opening the archive"),TEXT("Surveying geography"),TEXT("Restoring underground geology"),TEXT("Preparing railways"),TEXT("Building arrival terrain"),TEXT("Restoring quests and settlements"),TEXT("Preparing the survivor"),TEXT("Ready")};
    static void Trace(const FString& Line){
        static const bool On=FParse::Param(FCommandLine::Get(),TEXT("ETWatershedTrace"))&&FCString::Strifind(FCommandLine::Get(),TEXT("-UserDir="));
        static const double Start=FPlatformTime::Seconds();
        if(On)FFileHelper::SaveStringToFile(FString::Printf(TEXT("%.3f  %s"),FPlatformTime::Seconds()-Start,*Line)+LINE_TERMINATOR,*(FPaths::ProjectSavedDir()/TEXT("watershed-loading.txt")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM,&IFileManager::Get(),FILEWRITE_Append);
    }
    void Destination(FString Name,const UETSave* Save,bool ToShelter)
    {
        Creating=Save&&Save->ArrivalStage==0;Landmark=0;ChartBanks.Reset();
        FString Place=TEXT("Shelter 09");
        if(Save){
            ETWatershed::FPlan P;P.Generate(Save->WatershedEdition,Save->Seed,Save->ArchiveLatitude,Save->ArchiveLongitude);
            const FVector2D Here(Save->Position);
            if(!ToShelter&&!Creating){
                if(Save->OnRing){Place=ETRing::ServiceName(FMath::Clamp(Save->RailService,0,3));Landmark=1;}
                else if(P.Active()&&(Here-P.Place(ETWatershed::Port)).Size()<28000.){Place=ETWatershed::Name(ETWatershed::Port);Landmark=2;}
                else if(P.Active()&&P.Underground(Here)){
                    int Near=0;double Best=DBL_MAX;for(int I=0;I<ETWatershed::Count;++I){const double D=(Here-P.Place(ETWatershed::EPlace(I))).SizeSquared();if(D<Best){Best=D;Near=I;}}
                    Place=ETWatershed::Name(ETWatershed::EPlace(Near));Landmark=Near==ETWatershed::Gallery?3:0;
                }else Place=ETNav::RefugeName(ETNav::District(Here));
            }
            if(P.Active())for(int I=0;I<=40;++I){const auto V=P.Section(P.Intervals*P.Step*I/40.);ChartBanks.Add({V.Center-V.Width,V.Center+V.Width});}
        }
        NextDestination=Place==Name?Place:Place+TEXT(" / ")+Name;
    }
    void Stage(EStage V,int Done,int Total){Work.Store((uint32(V)<<24)|(uint32(FMath::Clamp(Done,0,4095))<<12)|uint32(FMath::Clamp(Total,0,4095)));Trace(FString::Printf(TEXT("%s %d/%d"),Stages[V],Done,Total));}
    class SPostcard final : public SLeafWidget
    {
    public:
        SLATE_BEGIN_ARGS(SPostcard){} SLATE_END_ARGS()
        void Construct(const FArguments&,FString Title,bool New,UTexture2D* Logo){
            DestinationName=MoveTemp(Title);NewSurvey=New;HasLogo=Logo!=nullptr;Banks=ChartBanks;Scene=Landmark;
            LogoBrush.SetResourceObject(Logo);LogoBrush.DrawAs=ESlateBrushDrawType::Image;
        }
        FVector2D ComputeDesiredSize(float) const override{return {960.,540.};}
        int32 OnPaint(const FPaintArgs&,const FGeometry& G,const FSlateRect&,FSlateWindowElementList& Out,int32 Layer,const FWidgetStyle&,bool) const override{
            const auto S=G.GetLocalSize();const float U=FMath::Min(S.X/960.f,S.Y/540.f);
            const FVector2f O((S.X-960*U)*.5f,(S.Y-540*U)*.5f);
            const FLinearColor Ink(.89,.84,.68),Teal(.12,.67,.57),Rust(.61,.34,.19),Dim(.34,.41,.34);
            auto Rect=[&](float X,float Y,float Width,float Height,FLinearColor C,const FSlateBrush* B=nullptr){
                FSlateDrawElement::MakeBox(Out,Layer,G.ToPaintGeometry(FVector2f(Width*U,Height*U),FSlateLayoutTransform(O+FVector2f(X,Y)*U)),B?B:FCoreStyle::Get().GetBrush("WhiteBrush"),ESlateDrawEffect::None,C);
            };
            FSlateDrawElement::MakeBox(Out,Layer,G.ToPaintGeometry(),FCoreStyle::Get().GetBrush("WhiteBrush"),ESlateDrawEffect::None,FLinearColor(.018,.033,.029));++Layer;
            auto Words=[&](float X,float Y,const FString& Text,int Size,FLinearColor Color){
                const auto Paint=G.ToPaintGeometry(FVector2f(910*U,54*U),FSlateLayoutTransform(O+FVector2f(X,Y)*U));
                FSlateDrawElement::MakeText(Out,Layer,Paint,Text,FCoreStyle::GetDefaultFontStyle("Regular",FMath::Max(8,FMath::RoundToInt(U*Size))),ESlateDrawEffect::None,Color);
            };
            if(HasLogo)Rect(50,38,406,75,FLinearColor::White,&LogoBrush);else Words(50,44,TEXT("EARTHtotaled"),36,Ink);
            Rect(53,121,219,3,Teal);Rect(270,118,65,3,Teal);
            Words(52,153,DestinationName,29,Ink);
            const float Phase=float(GetTypeHash(DestinationName)%61)*.09f;
            for(int Row=0;Row<5;++Row){
                TArray<FVector2f> Line;
                for(int I=0;I<=80;++I){const float X=53+I*10.65f,T=I/80.f;
                    const float Ridge=FMath::Abs(FMath::Sin(T*7+Phase+Row*.14f))*(42-Row*5)+FMath::Sin(T*23+Row)*7;
                    Line.Add(O+FVector2f(X,270+Row*13-Ridge)*U);}
                FSlateDrawElement::MakeLines(Out,Layer,G.ToPaintGeometry(),Line,ESlateDrawEffect::None,Row<3?Dim:Rust,true,1.45f*U);
            }
            if(!Banks.IsEmpty())for(int Side=0;Side<2;++Side){
                TArray<FVector2f> Shore;
                for(int K=0;K<Banks.Num();++K)Shore.Add(O+FVector2f(55+845.f*K/(Banks.Num()-1),315+Banks[K][Side]*.00105)*U);
                FSlateDrawElement::MakeLines(Out,Layer,G.ToPaintGeometry(),Shore,ESlateDrawEffect::None,Side?Teal:Dim,true,1.35f*U);
            }
            if(Scene==1){Rect(355,275,420,3,Teal);for(int K=0;K<7;++K)Rect(370+K*63,278,4,25,Dim);}
            if(Scene==2){for(int K=0;K<12;++K){const float H=11+(K*37%58);Rect(525+K*21,272-H,15,H,Dim);}}
            if(Scene==3){for(int K=0;K<4;++K){Rect(535+K*36,271-K*2,4,28+K*2,Teal);Rect(532+K*36,271-K*2,33,3,Rust);}}
            const uint32 Value=Work.Load();const int I=FMath::Min(7,int(Value>>24)),Count=Value&4095,At=(Value>>12)&4095;
            Painted.fetch_add(1,std::memory_order_relaxed);PaintedStages.fetch_or(1u<<I,std::memory_order_relaxed);
            FString Caption=Stages[I];if(Count)Caption+=FString::Printf(TEXT("    %d / %d"),At,Count);
            Words(52,357,Caption,19,Ink);Rect(53,405,854,4,Dim);
            if(Count)Rect(53,404,854*FMath::Clamp(float(At)/Count,0.f,1.f),6,Teal);
            else Rect(53+(1.+FMath::Sin(FPlatformTime::Seconds()*2.3))*372.,404,108,6,Teal);
            Words(52,447,NewSurvey?TEXT("The county road follows the old high-water line to Cinder Quay."):TEXT("A street lift at every station brings you level with the train."),14,Ink);
            return Layer;
        }
    private:FString DestinationName;bool NewSurvey=false,HasLogo=false;FSlateBrush LogoBrush;TArray<FVector2D> Banks;int Scene=0;
    };
    static void ReleaseWordmark()
    {
        if(Wordmark){Wordmark->RemoveFromRoot();Wordmark=nullptr;}
    }
    void Install(){
        BeforeExit=FCoreDelegates::OnEnginePreExit.AddStatic(&ReleaseWordmark);
        Before=FCoreUObjectDelegates::PreLoadMap.AddLambda([](const FString&){
            Painted=0;PaintedStages=0;Stage(Open);if(IsRunningDedicatedServer()||!IsMoviePlayerEnabled()||!GetMoviePlayer())return;
            if(!Wordmark){Wordmark=LoadObject<UTexture2D>(nullptr,TEXT("/Game/EARTHtotaled/Title/T_TitleWordmark"));if(Wordmark)Wordmark->AddToRoot();}
            FLoadingScreenAttributes A;A.bAutoCompleteWhenLoadingCompletes=true;A.bAllowEngineTick=false;A.MinimumLoadingScreenDisplayTime=.25f;
            const FString Title=NextDestination.IsEmpty()?TEXT("World Archive / Shelter 09"):NextDestination;
            A.WidgetLoadingScreen=SNew(SPostcard,Title,Creating,Wordmark);
            GetMoviePlayer()->SetupLoadingScreen(A);const bool Playing=GetMoviePlayer()->IsMovieCurrentlyPlaying()||GetMoviePlayer()->PlayMovie();
            Trace((Playing?TEXT("Native postcard playing / "):TEXT("Native postcard unavailable / "))+Title);NextDestination.Reset();
        });
        After=FCoreUObjectDelegates::PostLoadMapWithWorld.AddLambda([](UWorld*){Stage(Ready);Trace(FString::Printf(TEXT("Native postcard paint calls %u / stage mask %u"),Painted.load(),PaintedStages.load()));});
    }
    void Remove(){
        FCoreUObjectDelegates::PreLoadMap.Remove(Before);
        FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(After);
        FCoreDelegates::OnEnginePreExit.Remove(BeforeExit);
        if(!IsEngineExitRequested())ReleaseWordmark();
    }
}
