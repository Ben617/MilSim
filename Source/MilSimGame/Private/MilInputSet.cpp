#include "MilInputSet.h"
#include "InputAction.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"

namespace
{
	UInputAction* MakeAction(UObject* Outer, const TCHAR* Name, EInputActionValueType Type)
	{
		UInputAction* Action = NewObject<UInputAction>(Outer, FName(Name));
		Action->ValueType = Type;
		return Action;
	}

	void Map(UInputMappingContext* Context, const UInputAction* Action, const FKey& Key, bool bNegate = false, bool bSwizzle = false)
	{
		FEnhancedActionKeyMapping& Mapping = Context->MapKey(Action, Key);
		if (bSwizzle)
		{
			UInputModifierSwizzleAxis* Swizzle = NewObject<UInputModifierSwizzleAxis>(Context);
			Swizzle->Order = EInputAxisSwizzle::YXZ;
			Mapping.Modifiers.Add(Swizzle);
		}
		if (bNegate)
		{
			Mapping.Modifiers.Add(NewObject<UInputModifierNegate>(Context));
		}
	}
}

UMilInputSet* UMilInputSet::CreateDefault(UObject* Outer)
{
	UMilInputSet* Set = NewObject<UMilInputSet>(Outer);

	Set->CameraPan = MakeAction(Set, TEXT("IA_CameraPan"), EInputActionValueType::Axis2D);
	Set->CameraZoom = MakeAction(Set, TEXT("IA_CameraZoom"), EInputActionValueType::Axis1D);
	Set->CameraRotate = MakeAction(Set, TEXT("IA_CameraRotate"), EInputActionValueType::Axis1D);
	Set->CameraTilt = MakeAction(Set, TEXT("IA_CameraTilt"), EInputActionValueType::Axis1D);
	Set->CameraDrag = MakeAction(Set, TEXT("IA_CameraDrag"), EInputActionValueType::Boolean);
	Set->MouseDelta = MakeAction(Set, TEXT("IA_MouseDelta"), EInputActionValueType::Axis2D);
	Set->CameraReset = MakeAction(Set, TEXT("IA_CameraReset"), EInputActionValueType::Boolean);
	Set->Select = MakeAction(Set, TEXT("IA_Select"), EInputActionValueType::Boolean);
	Set->Cancel = MakeAction(Set, TEXT("IA_Cancel"), EInputActionValueType::Boolean);
	Set->PauseMenu = MakeAction(Set, TEXT("IA_PauseMenu"), EInputActionValueType::Boolean);
	Set->EndPlacement = MakeAction(Set, TEXT("IA_EndPlacement"), EInputActionValueType::Boolean);
	Set->PauseMenu->bTriggerWhenPaused = true; // schliesst das Menue auch im pausierten Spiel
	Set->FocusSelection = MakeAction(Set, TEXT("IA_FocusSelection"), EInputActionValueType::Boolean);
	Set->SelectParentLevel = MakeAction(Set, TEXT("IA_SelectParentLevel"), EInputActionValueType::Boolean);
	Set->SelectChildLevel = MakeAction(Set, TEXT("IA_SelectChildLevel"), EInputActionValueType::Boolean);
	Set->Command = MakeAction(Set, TEXT("IA_Command"), EInputActionValueType::Boolean);
	Set->Stop = MakeAction(Set, TEXT("IA_Stop"), EInputActionValueType::Boolean);
	Set->ToggleDebugUI = MakeAction(Set, TEXT("IA_ToggleDebugUI"), EInputActionValueType::Boolean);
	Set->FormTeam = MakeAction(Set, TEXT("IA_FormTeam"), EInputActionValueType::Boolean);
	Set->Reload = MakeAction(Set, TEXT("IA_Reload"), EInputActionValueType::Boolean);
	Set->PostureStand = MakeAction(Set, TEXT("IA_PostureStand"), EInputActionValueType::Boolean);
	Set->PostureKneel = MakeAction(Set, TEXT("IA_PostureKneel"), EInputActionValueType::Boolean);
	Set->PostureProne = MakeAction(Set, TEXT("IA_PostureProne"), EInputActionValueType::Boolean);
	Set->ToggleROE = MakeAction(Set, TEXT("IA_ToggleROE"), EInputActionValueType::Boolean);
	Set->HoldPosition = MakeAction(Set, TEXT("IA_HoldPosition"), EInputActionValueType::Boolean);
	Set->Observe = MakeAction(Set, TEXT("IA_Observe"), EInputActionValueType::Boolean);
	Set->Withdraw = MakeAction(Set, TEXT("IA_Withdraw"), EInputActionValueType::Boolean);
	Set->SpeedUp = MakeAction(Set, TEXT("IA_SpeedUp"), EInputActionValueType::Boolean);
	Set->SpeedDown = MakeAction(Set, TEXT("IA_SpeedDown"), EInputActionValueType::Boolean);
	Set->TogglePause = MakeAction(Set, TEXT("IA_TogglePause"), EInputActionValueType::Boolean);
	Set->SituationMap = MakeAction(Set, TEXT("IA_SituationMap"), EInputActionValueType::Boolean);
	Set->Mount = MakeAction(Set, TEXT("IA_Mount"), EInputActionValueType::Boolean);
	Set->Dismount = MakeAction(Set, TEXT("IA_Dismount"), EInputActionValueType::Boolean);
	Set->FireSupport = MakeAction(Set, TEXT("IA_FireSupport"), EInputActionValueType::Boolean);
	Set->NightView = MakeAction(Set, TEXT("IA_NightView"), EInputActionValueType::Boolean);

	UInputMappingContext* Context = NewObject<UInputMappingContext>(Set, TEXT("IMC_MilSimDefault"));
	Set->MappingContext = Context;

	// Schwenken: X = rechts, Y = vorwaerts
	Map(Context, Set->CameraPan, EKeys::W, false, true);
	Map(Context, Set->CameraPan, EKeys::S, true, true);
	Map(Context, Set->CameraPan, EKeys::A, true);
	Map(Context, Set->CameraPan, EKeys::D);
	Map(Context, Set->CameraPan, EKeys::Up, false, true);
	Map(Context, Set->CameraPan, EKeys::Down, true, true);
	Map(Context, Set->CameraPan, EKeys::Left, true);
	Map(Context, Set->CameraPan, EKeys::Right);

	Map(Context, Set->CameraZoom, EKeys::MouseWheelAxis);

	Map(Context, Set->CameraRotate, EKeys::E);
	Map(Context, Set->CameraRotate, EKeys::Q, true);

	Map(Context, Set->CameraTilt, EKeys::R);
	Map(Context, Set->CameraTilt, EKeys::F, true);

	Map(Context, Set->CameraDrag, EKeys::MiddleMouseButton);
	Map(Context, Set->MouseDelta, EKeys::Mouse2D);
	Map(Context, Set->CameraReset, EKeys::Home);

	Map(Context, Set->Select, EKeys::LeftMouseButton);
	Map(Context, Set->Cancel, EKeys::Escape);
	// Zweite Taste (Spieltest-Befund S4-5): Esc beendet im Editor das Spiel (PIE), bevor der Befehl ankommt.
	// Dieselbe Doppelbelegung wie bei den F-Tasten weiter unten.
	Map(Context, Set->Cancel, EKeys::BackSpace);
	Map(Context, Set->PauseMenu, EKeys::F10);
	Map(Context, Set->EndPlacement, EKeys::Enter);
	Map(Context, Set->FocusSelection, EKeys::SpaceBar);
	Map(Context, Set->SelectParentLevel, EKeys::PageUp);
	Map(Context, Set->SelectChildLevel, EKeys::PageDown);
	Map(Context, Set->Command, EKeys::RightMouseButton);
	Map(Context, Set->Stop, EKeys::H);
	Map(Context, Set->ToggleDebugUI, EKeys::Tab);
	Map(Context, Set->FormTeam, EKeys::T);
	Map(Context, Set->Reload, EKeys::N);
	Map(Context, Set->PostureStand, EKeys::Y);
	Map(Context, Set->PostureKneel, EKeys::X);
	Map(Context, Set->PostureProne, EKeys::C);
	Map(Context, Set->ToggleROE, EKeys::B);
	Map(Context, Set->HoldPosition, EKeys::G);
	Map(Context, Set->Observe, EKeys::O);
	Map(Context, Set->Withdraw, EKeys::U);
	Map(Context, Set->SpeedUp, EKeys::Add);
	Map(Context, Set->SpeedDown, EKeys::Subtract);
	Map(Context, Set->TogglePause, EKeys::P);
	Map(Context, Set->SituationMap, EKeys::M);
	Map(Context, Set->Mount, EKeys::I);
	Map(Context, Set->Dismount, EKeys::K);
	Map(Context, Set->FireSupport, EKeys::J);
	Map(Context, Set->NightView, EKeys::L);

	// Ziffernblock statt F-Tasten: F1-F4 sind im Editor (PIE) Ansichtsmodi -> Doppelbelegung
	const FKey FormationKeys[] = { EKeys::NumPadOne, EKeys::NumPadTwo, EKeys::NumPadThree, EKeys::NumPadFour,
		EKeys::NumPadFive, EKeys::NumPadSix, EKeys::NumPadSeven, EKeys::NumPadEight };
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(FormationKeys); ++Index)
	{
		UInputAction* Action = MakeAction(Set, *FString::Printf(TEXT("IA_Formation%d"), Index + 1), EInputActionValueType::Boolean);
		Set->FormationHotkeys.Add(Action);
		Map(Context, Action, FormationKeys[Index]);
	}

	const FKey NumberKeys[] = { EKeys::Zero, EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four,
		EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine };
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(NumberKeys); ++Index)
	{
		UInputAction* Action = MakeAction(Set, *FString::Printf(TEXT("IA_ControlGroup%d"), Index), EInputActionValueType::Boolean);
		Set->ControlGroups.Add(Action);
		Map(Context, Action, NumberKeys[Index]);
	}

	return Set;
}
