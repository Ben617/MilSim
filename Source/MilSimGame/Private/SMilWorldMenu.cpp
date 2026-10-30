#include "SMilWorldMenu.h"
#include "SMilWorldMap.h"

void SMilWorldMenu::Construct(const FArguments& InArgs)
{
	OnBack = InArgs._OnBack;
	ChildSlot
	[
		SNew(SMilWorldMap)
		.OnBack(SMilWorldMap::FOnBack::CreateLambda([this]() { OnBack.ExecuteIfBound(); }))
	];
}
