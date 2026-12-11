#include "ETGame.h"
#include "ETLandfall.h"

bool AETCharacter::Scoped() const
{
    if(!World||!World->State||Borer||Building||Ride())return false;
    const auto& S=*World->State;
    const int Frame=S.Relics.IsValidIndex(S.EquippedRelic)?ETLandfall::FRoll(S.Relics[S.EquippedRelic].Seed).Frame:S.Weapon;
    return Frame==4||Frame==9;
}

int AETWorld::FindDroppedGun(FRandomStream& R,const AETAgent& A) const
{
    if(A.Kind==TEXT("deer")||A.Kind==TEXT("rabbit")||A.WakeHerd>=0)return 0;
    const bool Elite=A.Kind==TEXT("hive")||A.Kind==TEXT("bulwark");
    if(R.FRand()>(Elite?.20f:A.IsMachine()?.14f:A.Kind==TEXT("walker")?.085f:.045f))return 0;
    TArray<float,TInlineAllocator<16>> Weights;
    float Sum=0;for(int I=0;I<Weapons.Num();++I){
        const bool Exotic=I==2||I==5||I==9;
        const float Bias=Exotic?(Elite?3.f:A.IsMachine()?1.8f:.65f):1.f;
        const float W=GunDropWeights.IsValidIndex(I)?GunDropWeights[I]*Bias:0;Weights.Add(W);Sum+=W;
    }
    if(Sum<=0)return 0;
    float Pick=R.FRand()*Sum;int Frame=INDEX_NONE;
    for(int I=0;I<Weights.Num();++I){Pick-=Weights[I];if(Pick<0){Frame=I;break;}}
    if(Frame==INDEX_NONE)return 0;
    // The original seed alone reconstructs all old and new unique guns on reload.
    for(int I=0;I<256;++I){const int Seed=R.RandRange(1,MAX_int32-1);if(ETLandfall::FRoll(Seed).Frame==Frame)return Seed;}
    return 0;
}
