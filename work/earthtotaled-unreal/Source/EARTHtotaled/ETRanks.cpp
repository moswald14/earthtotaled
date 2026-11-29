#include "ETField.h"

namespace {
    struct FSkill {const TCHAR* Id; int Cap,Step; const TCHAR* Effect;};
    const FSkill Skills[]={
        {TEXT("parkour"),5,4,TEXT("+%d%% movement speed")},
        {TEXT("climber2"),3,15,TEXT("+%d%% climbing speed")},
        {TEXT("marksman"),5,6,TEXT("+%d%% gun and claw damage")},
        {TEXT("reload"),5,6,TEXT("+%d%% weapon reload speed")},
        {TEXT("vitality"),5,10,TEXT("+%d maximum health")},
        {TEXT("hydration"),5,6,TEXT("%d%% slower hydration drain")},
        {TEXT("momentum"),5,1,TEXT("Up to %d stacks, each +2%% speed and damage")},
        {TEXT("shieldharvest"),3,2,TEXT("+%d shield per hostile kill")},
        {TEXT("hunterscut"),5,5,TEXT("+%d%% scrap from hostile kills")}
    };
    const FSkill* Find(const FString& Id){for(const auto& S:Skills) if(Id==S.Id)return &S;return nullptr;}
}
int32 ETField::Cap(const FString& Id){const auto* S=Find(Id);return S?S->Cap:1;}
int32 ETField::Cost(const FETPerk& P,int Owned){return P.Cost+Owned/2;}
FString ETField::Effect(const FString& Id,int Rank){
    const auto* S=Find(Id);if(!S)return {};
    FString Result=FString(S->Effect).Replace(TEXT("%d"),*FString::FromInt(Rank*S->Step)).Replace(TEXT("%%"),TEXT("%"));
    if(Id==TEXT("parkour"))Result+=FString::Printf(TEXT(". Gathering adds a 25%% burst for %d seconds"),3+Rank);
    if(Id==TEXT("marksman"))Result+=FString::Printf(TEXT(". First hit on a fresh hostile hits %d%% harder"),15+5*Rank);
    return Result;
}
int32 UETSave::Rank(const FString& Id) const {
    return FMath::Clamp(FMath::Max(Skills.Contains(Id)?1:0,SkillRanks.FindRef(Id)),0,ETField::Cap(Id));
}
void UETSave::MigrateRanks(){
    for(const FString& Id:Skills){int& R=SkillRanks.FindOrAdd(Id);R=FMath::Clamp(R,1,ETField::Cap(Id));}
}
namespace {
    int Momentum(const UETSave& S){return S.Elapsed>=S.LastHostileKill&&S.Elapsed-S.LastHostileKill<=8.f?FMath::Min(S.Streak,S.Rank(TEXT("momentum"))):0;}
}
float AETCharacter::DamageSkill() const {
    const auto& S=*World->State;return (1.f+.06f*S.Rank(TEXT("marksman")))*(1.f+.02f*Momentum(S));
}
float AETCharacter::MoveSkill() const {
    const auto& S=*World->State;return (1.f+.04f*S.Rank(TEXT("parkour")))*(1.f+.02f*Momentum(S))*(S.Elapsed<StrideUntil?1.25f:1.f);
}

void AETCharacter::FieldExperience(int32 Amount,bool Gathered)
{
    auto& S=*World->State;
    AddXP(Amount);
    if(Gathered&&S.Rank(TEXT("parkour"))){
        const int Seconds=3+S.Rank(TEXT("parkour"));
        StrideUntil=S.Elapsed+Seconds;
        FieldFeedback=FString::Printf(TEXT("Light Footed   +25%% speed   %ds"),Seconds);
        FieldFeedbackTime=2.4f;
    }
    if(S.FieldPractice>=5)return;
    ++S.FieldPractice;
    if(S.FieldPractice==2||S.FieldPractice==5){
        S.Points=FMath::Min<int64>(MAX_int32,int64(S.Points)+1);
        FieldFeedback=TEXT("Field practice   +1 skill point   K to spend");
        FieldFeedbackTime=5.f;
        World->Sound(TEXT("OreChime"),.48f);
        if(!World->HasSubtitle())World->Speak(TEXT("wakefieldpoint"));
        else World->SpeechQueue.Emplace(FString(),TEXT("wakefieldpoint"));
    }else if(FieldFeedbackTime<=0){
        FieldFeedback=FString::Printf(TEXT("Field practice   %d / %d toward a skill point"),S.FieldPractice,S.FieldPractice<2?2:5);
        FieldFeedbackTime=3.f;
    }
}
