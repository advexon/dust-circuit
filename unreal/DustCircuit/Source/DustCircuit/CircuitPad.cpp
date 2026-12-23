#include "CircuitOnline.h"
#include "CircuitPractice.h"
#include "Engine/World.h"
#include "GameFramework/PlayerInput.h"

bool ACircuitOnlineDriver::HandleControllerKey(const FInputKeyParams& P)
{
    if(P.Event==IE_Pressed && HandleSettingsNavigation(P.Key))return true;
    if(!P.Key.IsGamepadKey() || P.Key.IsAxis1D())return false;
    const auto Key=P.Key;
    if(P.Event==IE_Released){
        FKey Alias;
        if(!HeldPadKeys.RemoveAndCopyValue(Key,Alias))return false;
        Super::InputKey(FInputKeyParams(Alias,IE_Released,0.,false,P.InputDevice));
        return true;
    }
    if(P.Event!=IE_Pressed)return HeldPadKeys.Contains(Key);
    if(Key==EKeys::Gamepad_Special_Right){
        TogglePauseMenu();
        return true;
    }
    if(MenuOpen())return true;
    auto* Match=GetWorld()->GetAuthGameMode<ACircuitRoyale>();
    auto* Net=GetWorld()->GetGameState<ACircuitOnlineState>();
    const auto Stage=Match?Match->Stage:Net?ECircuitStage(Net->Stage):ECircuitStage::Racing;
    FKey Alias;
    auto* Course=Cast<ACircuitPractice>(Match);
    if(Course && Key==EKeys::Gamepad_FaceButton_Right)Alias=EKeys::M;
    else if(Course && Course->Lesson==EDrivingLesson::Finished && Key==EKeys::Gamepad_FaceButton_Bottom)Alias=EKeys::Enter;
    else if(Stage==ECircuitStage::Selection){
        if(Key==EKeys::Gamepad_DPad_Left || Key==EKeys::Gamepad_DPad_Up)Alias=EKeys::Left;
        else if(Key==EKeys::Gamepad_DPad_Right || Key==EKeys::Gamepad_DPad_Down)Alias=EKeys::Right;
        else if(Key==EKeys::Gamepad_FaceButton_Top)Alias=EKeys::T;
        else if(Key==EKeys::Gamepad_FaceButton_Left)Alias=EKeys::C;
        else if(Key==EKeys::Gamepad_RightShoulder && Match && Match->Format==ECircuitFormat::Solo)Alias=EKeys::F;
        else if(Key==EKeys::Gamepad_LeftShoulder)Alias=EKeys::K;
        else if(Key==EKeys::Gamepad_Special_Left)Alias=EKeys::R;
        else if(Key==EKeys::Gamepad_FaceButton_Bottom)Alias=EKeys::Enter;
    } else if(Stage==ECircuitStage::Results){
        if(Key==EKeys::Gamepad_FaceButton_Bottom && Match)Alias=EKeys::Enter;
        else if(Key==EKeys::Gamepad_FaceButton_Right)Alias=EKeys::M;
    } else if(Stage==ECircuitStage::PreparingGrid || (!Match && Net && Net->Lobby)){
        if(Key==EKeys::Gamepad_FaceButton_Bottom && Match) Alias=EKeys::Enter;
        else if(Key==EKeys::Gamepad_FaceButton_Right) Alias=EKeys::M;
    } else {
        const bool Atlas=Match?Match->ShowAtlas:Chart;
        if(Key==EKeys::Gamepad_Special_Left)Alias=EKeys::V;
        else if(Atlas){
            if(Key==EKeys::Gamepad_FaceButton_Right)Alias=EKeys::V;
            else if(Key==EKeys::Gamepad_DPad_Right || Key==EKeys::Gamepad_FaceButton_Bottom)Alias=EKeys::P;
            else if(Key==EKeys::Gamepad_FaceButton_Left)Alias=EKeys::X;
        } else if(Key==EKeys::Gamepad_RightShoulder)Alias=EKeys::LeftMouseButton;
        else if(Key==EKeys::Gamepad_LeftShoulder)Alias=EKeys::RightMouseButton;
        else if(Key==EKeys::Gamepad_FaceButton_Bottom)Alias=EKeys::SpaceBar;
        else if(Key==EKeys::Gamepad_FaceButton_Right)Alias=EKeys::BackSpace;
        else if(Key==EKeys::Gamepad_FaceButton_Left || Key==EKeys::Gamepad_DPad_Right)Alias=EKeys::R;
        else if(Key==EKeys::Gamepad_FaceButton_Top)Alias=EKeys::Z;
        else if(Key==EKeys::Gamepad_DPad_Up)Alias=EKeys::E;
        else if(Key==EKeys::Gamepad_DPad_Left){
            if(GetNetMode()==NM_Client && Net && Net->Drivers.IsValidIndex(Seat) && Net->Drivers[Seat].Hull>0)
                ServerSlot(5);
            else if(Match && !Match->Rigs.IsEmpty() && Match->Rigs[0].Alive())
                Match->Rigs[0].NextItem(-1);
            else Alias=EKeys::MouseScrollUp;
            if(!Alias.IsValid())return true;
        }
    }
    if(!Alias.IsValid())return false;
    HeldPadKeys.Add(Key,Alias);
    Super::InputKey(FInputKeyParams(Alias,IE_Pressed,1.,false,P.InputDevice));
    return true;
}

