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

	return Set;
}
