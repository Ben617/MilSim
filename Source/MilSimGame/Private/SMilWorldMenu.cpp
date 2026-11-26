#include "SMilWorldMenu.h"
#include "SMilWorldMap.h"
#include "MilScenarioSubsystem.h"

void SMilWorldMenu::Construct(const FArguments& InArgs)
{
	OnBack = InArgs._OnBack;
	GameInstance = InArgs._GameInstance;
	TOptional<FMilBattleRequest> ReturnedRequest;
	TOptional<FMilBattleResult> ReturnedResult;
	if (GameInstance.IsValid() && GameInstance->HasReturnedBattleResult())
	{
		ReturnedRequest = GameInstance->GetBattleRequest();
		ReturnedResult = GameInstance->GetBattleResult();
	}
	ChildSlot
	[
		SNew(SMilWorldMap)
		.ReturnedBattleRequest(ReturnedRequest)
		.ReturnedBattleResult(ReturnedResult)
		.OnStartBattle(SMilWorldMap::FOnStartBattle::CreateLambda([WeakGame = GameInstance](const FMilBattleRequest& Request, FString& Error)
		{
			return WeakGame.IsValid() && WeakGame->StartBattle(Request, &Error);
		}))
		.OnReturnedBattleConsumed(SMilWorldMap::FOnReturnedBattleConsumed::CreateLambda([WeakGame = GameInstance]()
		{
			if (WeakGame.IsValid()) { WeakGame->ConsumeReturnedBattleResult(); }
		}))
		.OnBack(SMilWorldMap::FOnBack::CreateLambda([this]() { OnBack.ExecuteIfBound(); }))
	];
}
