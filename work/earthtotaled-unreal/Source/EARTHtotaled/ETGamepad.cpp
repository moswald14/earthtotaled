#include "ETGamepad.h"
#include "ETGame.h"
#include "ETPlayerController.h"
#include "ETWake.h"
#include "ETWakeVehicle.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"

namespace
{
    const FLinearColor Ink(.025f,.04f,.045f,.98f),Bone(.91f,.93f,.87f),Mint(.64f,.87f,.68f),Amber(.97f,.73f,.38f);
    FVector2D SizeOf(const AETPlayerController& PC)
    {
        int32 X=1280,Y=720;PC.GetViewportSize(X,Y);return {double(FMath::Max(1,X)),double(FMath::Max(1,Y))};
    }
}

bool ETGamepad::UsingGamepad(const AETCharacter& P)
{
    const auto* PC=Cast<AETPlayerController>(P.GetController());return PC&&PC->IsUsingGamepad();
}

FString ETGamepad::Hint(const AETCharacter& P,const TCHAR* Keyboard,const TCHAR* Pad)
{
    const auto* PC=Cast<AETPlayerController>(P.GetController());
    if(!PC||!PC->IsUsingGamepad())return Keyboard;
    return P.Panel.IsEmpty()?PC->GameplayHint(Pad):FString(Pad);
}

bool ETGamepad::DrawUtilities(AETHUD& H,AETCharacter& P)
{
    const bool Settings=P.Panel==TEXT("gamepad-settings");
    const bool Help=P.Panel==TEXT("gamepad-help");
    const bool Favorites=P.Panel==TEXT("gamepad-favorites");
    if(!Favorites&&!Settings&&!Help&&P.Panel!=TEXT("gamepad"))return false;
    auto* PC=Cast<AETPlayerController>(P.GetController());if(!PC)return false;
    const auto Size=SizeOf(*PC);const float Scale=FMath::Clamp(float(Size.Y/800),.68f,1.25f);
    const float Width=FMath::Min(float(Size.X)*.88f,920.f*Scale),X=(Size.X-Width)*.5f;
    const float Y=FMath::Max(26.f,float(Size.Y)*.1f),Gap=14*Scale,Column=(Width-Gap)*.5f;
    H.DrawRect(Ink,X-20*Scale,Y-18*Scale,Width+40*Scale,FMath::Min(float(Size.Y)-Y-24,600*Scale));
    H.DrawRect(Mint,X-20*Scale,Y-18*Scale,4*Scale,FMath::Min(float(Size.Y)-Y-24,600*Scale));
    H.Text(Favorites?TEXT("FAVORITE KIT"):Help?TEXT("XBOX CONTROLS"):Settings?TEXT("XBOX CONTROLLER"):TEXT("FIELD TOOLS"),X,Y,Bone,1.75f*Scale);
    H.Text(Favorites?TEXT("Press X on an inventory item to add or remove a favorite."):Help?TEXT("Every action is available from your controller."):Settings?TEXT("Settings are saved on this PC."):TEXT("Choose the tool or action you need."),X,Y+38*Scale,Mint,Scale);
    if(Help){
        const TArray<TPair<FString,FString>> Lines={
            {TEXT("LS / click"),TEXT("Move / toggle sprint")},{TEXT("RS / click"),TEXT("Look / flashlight")},
            {TEXT("RT / LT"),TEXT("Fire or tool / aim or survey")},{TEXT("A"),TEXT("Jump / air jump / hold for jet")},
            {TEXT("B"),TEXT("Hold: crouch and loot sweep")},{TEXT("X / Y"),TEXT("Interact / next weapon or piece")},
            {TEXT("RB / LB"),TEXT("Reload or rotate / field tools")},{TEXT("View / Menu"),TEXT("Inventory / pause")},
            {TEXT("D-pad"),TEXT("Up: map   Down: journal   Left: heal   Right: drink")},
            {TEXT("Menus"),TEXT("D-pad or LS choose / A select / B back / Y read")},
            {TEXT("Globe"),TEXT("RS rotates / LB-RB pins / X selects center")},
            {TEXT("Map"),TEXT("LS pans / LB-RB zoom / A pin / R3 Rail command")},
            {TEXT("Roadster"),TEXT("LS drives / RB engine / A brake / B + LS back reverses")},
            {TEXT("Aircraft"),TEXT("LS throttle-steer / RB engine / A climb / B descend")}
        };
        float Row=Y+80*Scale;
        for(const auto& Line:Lines){
            const bool Vehicle=Line.Key==TEXT("Roadster")||Line.Key==TEXT("Aircraft");
            const bool Fixed=Vehicle||Line.Key==TEXT("Globe")||Line.Key==TEXT("Map")||Line.Key==TEXT("Menus");
            H.Text(Fixed?Line.Key:PC->GameplayHint(Line.Key),X,Row,Mint,Scale);
            H.Text(Vehicle?PC->GameplayHint(Line.Value):Line.Value,X+158*Scale,Row,Bone,.92f*Scale);
            Row+=28*Scale;
        }
        H.Button(TEXT("pad-back"),TEXT("Back"),X,Row+10*Scale,Column);
        return true;
    }

    TArray<TPair<FString,FString>> Options;
    if(Favorites){
        const auto& S=*P.World->State;
        for(const FString& Action:S.FavoriteKit){
            FString Name;
            if(Action.StartsWith(TEXT("equip:"))){
                const int32 Gun=FCString::Atoi(*Action.Mid(6));
                if(S.Unlocked.Contains(Gun)&&P.World->Weapons.IsValidIndex(Gun))Name=P.World->Weapons[Gun].Name;
            }else if(Action.StartsWith(TEXT("use:"))){
                for(const auto& Item:P.World->Supplies)if(Item.Usable&&Action==TEXT("use:")+Item.Id)
                    Name=FString::Printf(TEXT("%s  /  %d"),*Item.Name,S.Inventory.FindRef(Item.Id));
            }
            if(!Name.IsEmpty())Options.Emplace(TEXT("kit-")+Action,Name);
        }
        Options.Emplace(TEXT("pad-back"),TEXT("Back"));
    }else if(Settings&&PC->EditingLayout){
        if(PC->AwaitingBinding!=INDEX_NONE)
            H.Text(TEXT("Press the new button. Its previous action swaps places."),X,Y+72*Scale,Amber,Scale);
        else H.Text(TEXT("Choose an action to change its button."),X,Y+72*Scale,Bone,Scale);
        for(int32 I=0;I<PC->GameplayLayout.Num();++I)
            Options.Emplace(FString::Printf(TEXT("pad-bind-%d"),I),PC->BindingLabel(I));
        Options.Emplace(TEXT("pad-back"),TEXT("Done"));
    }else if(Settings){
        Options={
            {TEXT("pad-look-down"),TEXT("Slower look")},{TEXT("pad-look-up"),TEXT("Faster look")},
            {TEXT("pad-dead-down"),TEXT("Smaller dead zone")},{TEXT("pad-dead-up"),TEXT("Larger dead zone")},
            {TEXT("pad-invert"),PC->bInvertGamepadY?TEXT("Vertical look: inverted"):TEXT("Vertical look: standard")},
            {TEXT("pad-aim"),PC->bToggleGamepadAim?TEXT("LT aiming: toggle"):TEXT("LT aiming: hold")},
            {TEXT("pad-remap"),TEXT("Remap gameplay buttons")},{TEXT("pad-guide"),TEXT("Xbox controls")},{TEXT("pad-reset"),TEXT("Restore controller defaults")},
            {TEXT("pad-back"),TEXT("Back")}
        };
        H.Text(FString::Printf(TEXT("Look speed %.0f degrees/s    /    Stick dead zone %.0f%%"),PC->GamepadLookSpeed,PC->GamepadDeadZone*100),X,Y+72*Scale,Bone,Scale);
    }else Options={
        {TEXT("pad-pack"),TEXT("Inventory")},{TEXT("pad-favorites"),TEXT("Favorite kit")},
        {TEXT("pad-map"),TEXT("World map")},
        {TEXT("pad-journal"),TEXT("Journal / next objective")},{TEXT("pad-skills"),TEXT("Skills")},
        {TEXT("pad-heal"),TEXT("Use medkit")},{TEXT("pad-drink"),TEXT("Drink water")},
        {TEXT("pad-light"),TEXT("Toggle flashlight")},{TEXT("pad-borer"),TEXT("Equip / put away boring tool")},
        {TEXT("pad-build"),TEXT("Open / close builder")},{TEXT("pad-winch"),TEXT("Winch to the surface")},
        {TEXT("pad-material"),TEXT("Change building material")},{TEXT("pad-upgrade"),TEXT("Upgrade aimed building")},
        {TEXT("pad-controls"),TEXT("Field guide")},{TEXT("pad-hear"),TEXT("Read what to do next")},
        {TEXT("pad-settings"),TEXT("Controller settings")},{TEXT("pad-back"),TEXT("Return to game")}
    };

    const float Top=Y+(Settings?112:78)*Scale,Height=40*Scale;
    for(int I=0;I<Options.Num();++I){
        const float BX=X+(I%2)*(Column+Gap),BY=Top+(I/2)*(Height+8*Scale);
        const auto& O=Options[I];
        H.DrawRect(FLinearColor(.08f,.13f,.14f,.97f),BX,BY,Column,Height);
        H.Text(O.Value,BX+11*Scale,BY+11*Scale,Bone,.96f*Scale);
        H.Choice({BX,BY},{Column,Height},FName(*O.Key),O.Value);
    }
    const float Footer=Top+((Options.Num()+1)/2)*(Height+8*Scale)+9*Scale;
    H.Text(PC->IsUsingGamepad()?TEXT("D-pad / LS  Choose     A  Select     B  Back     Y  Read"):TEXT("Arrows  Choose     Enter  Select     Esc  Back"),X,Footer,Mint,.94f*Scale);
    return true;
}

void ETGamepad::DrawHints(AETHUD& H,AETCharacter& P)
{
    auto* PC=Cast<AETPlayerController>(P.GetController());if(!PC)return;
    const auto Size=SizeOf(*PC);
    if(PC->IsControllerDisconnected()){
        const float Width=FMath::Min(float(Size.X)-32,760.f),X=(Size.X-Width)*.5f;
        H.DrawRect(Ink,X,16,Width,58);
        H.Text(TEXT("CONTROLLER DISCONNECTED"),X+12,23,Amber,1.04f);
        H.Text(TEXT("Reconnect, then resume, or use keyboard and mouse."),X+12,46,Bone,.9f);
    }
    if(!PC->IsUsingGamepad())return;
    // The globe has its own designed footer. Legacy pages opened from that
    // title also retain the title lifecycle and never need a gameplay footer.
    if(P.IsTitleContext()||P.Panel.StartsWith(TEXT("gamepad")))return;
    FString Hint;
    if(P.Panel==TEXT("map")){
        const auto Chart=ETNav::Atlas(Size,P.MapCenter,P.MapSpan);
        const auto Center=Chart.Position+Chart.Size*.5;
        H.DrawRect(Amber,Center.X-10,Center.Y-1,20,2);H.DrawRect(Amber,Center.X-1,Center.Y-10,2,20);
        Hint=TEXT("LS Pan  /  LB/RB Zoom  /  A Pin  /  X Remove pin  /  Y Center  /  B Back");
    }else if(P.Panel==TEXT("inventory"))Hint=TEXT("D-pad Select   /   A Use or equip   /   X Add or remove favorite   /   B Back");
    else if(!P.Panel.IsEmpty())Hint=TEXT("D-pad / LS Choose  / A Select  /  B Back  /  Y Read");
    else if(auto* Vehicle=P.Ride())Hint=Vehicle->Type==ETWake::Car?
        TEXT("LS Drive / steer  /  RB Engine  /  A Brake  /  B + LS back Reverse  /  X Exit  /  RS Look"):
        TEXT("LS Throttle / steer  /  RB Engine  /  A Climb  /  B Descend  /  X Exit on ground  /  RS Look");
    else if(P.Building)Hint=TEXT("RT Place  /  LT Salvage  /  RB Rotate  /  Y Next piece  /  B Cancel  /  LB Tools");
    else if(P.Borer)Hint=TEXT("RT Bore  /  LT Survey  /  RB Cutter  /  LB Tools  /  View Pack  /  Menu Pause");
    else Hint=TEXT("A Jump  /  X Interact  /  B Crouch  /  Y Weapon  /  RB Reload  /  LB Tools  /  View Pack");
    if(P.Panel.IsEmpty())Hint=PC->GameplayHint(Hint);
    const float Scale=FMath::Clamp(float(Size.X/1500),.65f,1.05f);
    float Width=0,Height=0;H.GetTextSize(Hint,Width,Height,GEngine->GetSmallFont(),Scale);
    // Keep gameplay hints above the existing XP, survival and resource bars.
    const float X=FMath::Max(14.f,float(Size.X-Width)*.5f),Y=P.Panel.IsEmpty()?float(Size.Y)-224:float(Size.Y)-32;
    H.DrawRect(Ink,X-8,Y-5,Width+16,Height+10);H.Text(Hint,X,Y,Mint,Scale);
}
